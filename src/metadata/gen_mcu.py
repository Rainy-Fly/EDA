#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""由引脚表 CSV 生成 MCU 的元件定义（mcu.json）与符号外形（SVG）。

用法（在仓库根目录）：
    python src/metadata/gen_mcu.py

为什么用脚本而不是手写 JSON：
  LQFP-48 有 48 个引脚，每个都要 x/y/焊盘号，手抄极容易错位；
  改成「一张 CSV + 一段几何计算」，引脚表可以对着数据手册逐行核对，
  符号外形（框的大小、引脚位置）永远和 CSV 一致。

生成的引脚布局：
  左列 = CSV 里 side=L 的引脚，从上到下按出现顺序
  右列 = CSV 里 side=R 的引脚，从上到下按出现顺序
  引脚 y 步长 10（= 画布 GridStep），保证导线能吸附；
  引脚 x = ±(符号宽/2 + 10)，即符号框边缘再往外一格，画布会画一段 10 单位的引线接上。
"""

from pathlib import Path
import csv
import json

HERE = Path(__file__).resolve().parent
OUT_JSON = HERE / "mcu.json"
OUT_SVG_DIR = HERE.parent / "assets" / "custom-symbols" / "SVG"

# 符号几何（逻辑单位；scale=1 时即像素）
SYMBOL_W = 200
SYMBOL_H = 250
PIN_PITCH = 10       # 与 Canvas::GridStep 一致
PIN_LEAD = 20        # 引线长度（2 个网格）：画布要把"引脚号"画在这段引线上方，
                     # 10 单位放不下 9px 的字，会压到符号边框上

# 每个型号的固定属性；引脚表在 pin_tables/<TYPE>.csv
DEVICES = {
    "STM32F103C8T6": {
        "id": 12001,
        "name": "STM32F103C8T6",
        "description": "ARM Cortex-M3 72MHz，64KB Flash / 20KB RAM，LQFP-48 封装",
        "footprint": "Package_QFP:LQFP-48_7x7mm_P0.5mm",
        "reference_prefix": "U",
    },
}


def read_pins(csv_path: Path):
    pins = []
    with open(csv_path, encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            number = (row.get("number") or "").strip()
            name = (row.get("name") or "").strip()
            side = (row.get("side") or "L").strip().upper()
            electrical = (row.get("electrical") or "passive").strip() or "passive"
            if not number or not name:
                continue
            if side not in ("L", "R"):
                raise ValueError(f"{csv_path.name}: 引脚 {number} 的 side 只能是 L/R，实际 {side!r}")
            pins.append({"number": number, "name": name, "side": side, "electrical": electrical})
    if not pins:
        raise ValueError(f"{csv_path.name}: 没有解析到任何引脚")
    return pins


def layout(pins):
    """给每个引脚算出 x/y：按 side 分组，组内按 CSV 顺序从上到下均匀分布。

    间距固定为 PIN_PITCH，且 y 必须是它的整数倍——画布网格吸附（GridStep=10）
    要求引脚落在网格上，否则导线吸不上。所以不能用"居中到 ±(n-1)*pitch/2"的算法：
    引脚数为偶数时会得到 ±5 这样的半格点。这里用 i - n//2 起始，保证整数倍、
    整体仍然接近居中（偶数个时上面多一格）。
    """
    for side, sign in (("L", -1), ("R", 1)):
        column = [p for p in pins if p["side"] == side]
        n = len(column)
        for i, pin in enumerate(column):
            pin["y"] = (i - n // 2) * PIN_PITCH
            pin["x"] = sign * (SYMBOL_W // 2 + PIN_LEAD)
    return pins


def build_component(device_type, pins):
    meta = DEVICES[device_type]
    return {
        "id": meta["id"],
        "name": meta["name"],
        "name_en": device_type,
        "type": device_type,
        "category": "IC",
        "description": meta["description"],
        "definition_version": "1",
        "reference_prefix": meta["reference_prefix"],
        "footprint": meta["footprint"],
        "symbol_width": SYMBOL_W,
        "symbol_height": SYMBOL_H,
        "show_pin_text": True,   # 48 个脚必须显示编号/名称，否则画布上分不清
        "pins": [
            {
                # id 用稳定的 "P<焊盘号>"：项目 XML 里导线端点存的是这个 id，
                # 以后改引脚显示名（name）不会让老项目断线。
                "id": "P" + pin["number"],
                "name": pin["name"],
                "number": pin["number"],
                "direction": "power" if pin["electrical"] == "power_in" else pin["electrical"],
                "electrical_type": pin["electrical"],
                "x": pin["x"],
                "y": pin["y"],
                "width": 1,
            }
            for pin in pins
        ],
    }


def write_svg(device_type):
    """符号外形：只有一个矩形（引脚名/编号由画布绘制，SVG 里不画文字）。"""
    OUT_SVG_DIR.mkdir(parents=True, exist_ok=True)
    svg = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}">\n'
        '  <!-- {t} 的元件框：引脚由画布按元数据绘制，这里只画外形 -->\n'
        '  <rect x="1" y="1" width="{iw}" height="{ih}" rx="4" ry="4"\n'
        '        fill="#FFFFC2" stroke="#840000" stroke-width="2"/>\n'
        "</svg>\n"
    ).format(w=SYMBOL_W, h=SYMBOL_H, iw=SYMBOL_W - 2, ih=SYMBOL_H - 2, t=device_type)
    path = OUT_SVG_DIR / f"{device_type}.svg"
    path.write_text(svg, encoding="utf-8")
    return path


def main():
    components = []
    for device_type in DEVICES:
        csv_path = HERE / "pin_tables" / f"{device_type}.csv"
        pins = layout(read_pins(csv_path))
        components.append(build_component(device_type, pins))
        print(f"wrote {write_svg(device_type)}")

    doc = {
        "file": "mcu.json",
        "schema_version": "2.1",
        "description": "单片机/大引脚数 IC。本文件由 src/metadata/gen_mcu.py 从 pin_tables/*.csv 生成，请改 CSV 后重新生成，不要手改。",
        "library": {"id": "builtin", "version": "1.0"},
        "components": components,
    }
    OUT_JSON.write_text(json.dumps(doc, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"wrote {OUT_JSON} ({len(components[0]['pins'])} pins)")


if __name__ == "__main__":
    main()
