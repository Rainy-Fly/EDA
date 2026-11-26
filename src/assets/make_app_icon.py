#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""由 app_icon_source.png 生成 Windows 程序图标 TinyEDA.ico（多尺寸）。

用法（在仓库根目录）：
    python src/assets/make_app_icon.py

做的事：
  1. 裁掉原图四周的浅灰留白（那是截图底色，不是图标本身）；
  2. 裁出来的方块加轻微圆角（半径 = 边长 18%），其余透明；
  3. 逐个尺寸用 LANCZOS 缩放，写成 32 位 BGRA 的 BMP 条目（比 PNG 条目兼容性更好，
     Win7 之前的老外壳、老工具也能正确显示小尺寸）；
  4. 输出 src/assets/TinyEDA.ico 和预览图 build/_app_icon_preview.png。

图标被 src/TinyEDA.rc 以 "IDI_APP_ICON" 这个名字嵌进 exe：
exe 的图标 = 资源管理器/任务栏看到的图标；窗口图标由 MainFrame 里 SetIcons() 设置。
"""

from pathlib import Path
import struct

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
SRC = Path(__file__).resolve().parent / "app_icon_source.png"
OUT = Path(__file__).resolve().parent / "TinyEDA.ico"
PREVIEW = ROOT / "build" / "_app_icon_preview.png"

# 原图 153x154：左/右各 1~2px、底部 5px 是浅灰(245)底色，实际画面在 x=1..150, y=0..148
CROP = (1, 0, 151, 149)

SIZES = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
RADIUS_RATIO = 0.18   # 圆角半径 / 边长
SUPERSAMPLE = 4       # 圆角遮罩的超采样倍数，边缘才不锯齿


def load_master() -> Image.Image:
    """裁掉底色留白，得到一个正方形母图（150x149 差 1px，纵向拉伸 0.7% 补齐）。"""
    im = Image.open(SRC).convert("RGB").crop(CROP)
    im = im.resize((CROP[2] - CROP[0], CROP[2] - CROP[0]), Image.LANCZOS)
    return im.convert("RGBA")


def render(master: Image.Image, size: int) -> Image.Image:
    """渲染某个尺寸：超采样放大 -> 贴圆角遮罩 -> 缩小。"""
    big_size = size * SUPERSAMPLE
    big = master.resize((big_size, big_size), Image.LANCZOS)

    mask = Image.new("L", (big_size, big_size), 0)
    radius = max(1, round(RADIUS_RATIO * big_size))
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, big_size - 1, big_size - 1), radius=radius, fill=255
    )
    big.putalpha(mask)

    return big.resize((size, size), Image.LANCZOS)


def bmp_entry(img: Image.Image) -> bytes:
    """一张图 -> ICO 里的 32bpp BMP 条目（BITMAPINFOHEADER + XOR 位图 + AND 掩码）。"""
    w, h = img.size
    px = img.load()

    # XOR 位图：BGRA，自下而上
    xor = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytearray()
        for x in range(w):
            r, g, b, a = px[x, y]
            row += bytes((b, g, r, a))
        xor += row

    # AND 掩码：1bpp，每行按 4 字节对齐；32 位图标靠 alpha 通道，这里全 0 即可
    and_stride = ((w + 31) // 32) * 4
    and_mask = bytes(and_stride * h)

    header = struct.pack(
        "<IiiHHIIiiII",
        40,          # biSize
        w,           # biWidth
        h * 2,       # biHeight：XOR + AND 两张图叠起来的高度
        1,           # biPlanes
        32,          # biBitCount
        0,           # biCompression = BI_RGB
        len(xor) + len(and_mask),
        0, 0,        # biXPelsPerMeter / biYPelsPerMeter
        0, 0,        # biClrUsed / biClrImportant
    )
    return header + bytes(xor) + and_mask


def write_ico(images: dict) -> None:
    entries, payloads, offset = [], [], 6 + 16 * len(images)
    for size, img in images.items():
        data = bmp_entry(img)
        entries.append(
            struct.pack(
                "<BBBBHHII",
                size & 0xFF,        # 宽：256 记作 0
                size & 0xFF,        # 高
                0,                  # 调色板颜色数
                0,                  # 保留
                1,                  # 平面数
                32,                 # 位深
                len(data),
                offset,
            )
        )
        payloads.append(data)
        offset += len(data)

    with open(OUT, "wb") as f:
        f.write(struct.pack("<HHH", 0, 1, len(images)))
        for entry in entries:
            f.write(entry)
        for payload in payloads:
            f.write(payload)


def write_preview(images: dict) -> None:
    """把各尺寸按原大铺在深/浅两种底色上，肉眼检查小尺寸是否还认得出。"""
    gap, pad, band = 14, 20, 300
    width = pad * 2 + sum(size + gap for size in SIZES)
    height = band * 2
    canvas = Image.new("RGBA", (width, height), (255, 255, 255, 255))
    ImageDraw.Draw(canvas).rectangle((0, band, width, height), fill=(32, 32, 36, 255))
    for top in (0, band):
        x = pad
        for size in SIZES:
            y = top + (band - size) // 2
            canvas.alpha_composite(images[size], (x, y))
            x += size + gap
    PREVIEW.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(PREVIEW)


def main() -> None:
    master = load_master()
    images = {size: render(master, size) for size in SIZES}
    write_ico(images)
    write_preview(images)
    print(f"wrote {OUT} ({OUT.stat().st_size} bytes, sizes={list(SIZES)})")
    print(f"wrote {PREVIEW}")


if __name__ == "__main__":
    main()
