#include "./ErcPanel.hpp"

#include "./ErcChecker.hpp"
#include "../Theme/Theme.hpp"
#include "../Theme/ThemedButton.hpp"

#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace ErcPanelUI{

ErcPanel::ErcPanel(wxWindow* parent)
    : CardPanel(parent, wxID_ANY, wxString::FromUTF8("ERC 校验结果"), true,
                parent->FromDIP(UiTheme::SpaceXs)),
      summary_(nullptr),
      log_(nullptr),
      rerun_button_(nullptr){
    wxBoxSizer* sizer = Content();

    //总结行：通过=绿 / 有警告=橙 / 有错误=红（粗体）
    summary_ = new wxStaticText(this, wxID_ANY, wxString::FromUTF8("尚未运行 ERC 校验"));
    wxFont summary_font = summary_->GetFont();
    summary_font.SetWeight(wxFONTWEIGHT_BOLD);
    summary_->SetFont(summary_font);
    summary_->SetForegroundColour(UiTheme::TextSecondary);
    sizer->Add(summary_, 0, wxEXPAND | wxBOTTOM, FromDIP(UiTheme::SpaceSm));

    //诊断列表：只读多行文本，逐条按严重级别着色
    log_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
                          wxDefaultPosition, wxDefaultSize,
                          wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
    log_->SetBackgroundColour(UiTheme::Surface);
    log_->SetForegroundColour(UiTheme::Text);
    wxFont mono = log_->GetFont();
    mono.SetFaceName(wxT("Consolas"));   //找不到时 wx 自动回退，不影响显示
    log_->SetFont(mono);
    sizer->Add(log_, 1, wxEXPAND);

    rerun_button_ = new ThemedButton(this, wxID_ANY, wxString::FromUTF8("重新检查"));
    rerun_button_->SetClickHandler([this]{
        if(rerun_callback_) rerun_callback_();
    });
    sizer->Add(rerun_button_, 0, wxALIGN_RIGHT | wxTOP, FromDIP(UiTheme::SpaceSm));
}

void ErcPanel::set_result(const Erc::ErcResult& result){
    const int errors = result.errorCount();
    const int warnings = result.warningCount();

    if(errors == 0 && warnings == 0){
        summary_base_ = wxString::FromUTF8("检查通过：未发现错误与警告");
        summary_->SetForegroundColour(UiTheme::Success);
    }else if(errors == 0){
        summary_base_ = wxString::Format(wxT("检查通过：%d 条警告"), warnings);
        summary_->SetForegroundColour(UiTheme::Warning);
    }else{
        summary_base_ = wxString::Format(wxT("发现 %d 个错误、%d 条警告"), errors, warnings);
        summary_->SetForegroundColour(UiTheme::Danger);
    }
    has_result_ = true;
    stale_ = false;
    summary_->SetLabel(summary_base_);

    log_->Clear();
    log_->SetDefaultStyle(wxTextAttr(UiTheme::Text));
    if(result.diagnostics.empty()){
        log_->AppendText(wxString::FromUTF8("（未发现问题）"));
        return;
    }
    for(const Erc::ErcDiagnostic& diagnostic : result.diagnostics){
        const bool is_error = diagnostic.severity == "error";
        log_->SetDefaultStyle(wxTextAttr(is_error ? UiTheme::Danger : UiTheme::Warning));
        log_->AppendText(is_error ? wxString::FromUTF8("【错误】")
                                  : wxString::FromUTF8("【警告】"));
        log_->SetDefaultStyle(wxTextAttr(UiTheme::Text));
        log_->AppendText(wxString::FromUTF8(
            ("[" + diagnostic.code + "] " + diagnostic.message).c_str()));
        log_->AppendText(wxT("\n"));
    }
}

//电路改动后：总结行补一句"已过期"，提醒用户重新检查（画布上的红色标注已同时清除）
void ErcPanel::set_stale(){
    if(!has_result_ || stale_) return;
    stale_ = true;
    summary_->SetLabel(summary_base_ + wxString::FromUTF8("（电路已修改，请重新检查）"));
    summary_->SetForegroundColour(UiTheme::TextTertiary);
}

} // namespace ErcPanelUI
