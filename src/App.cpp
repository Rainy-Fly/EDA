#include"./App.hpp"
#include"./MainFrame.hpp"

bool App::OnInit(){
    //注册PNG等图片格式处理器（wxWidgets默认不注册，否则LoadFile会静默失败）
    wxInitAllImageHandlers();
    MainFrame* frame = new MainFrame();
    frame->Show(true);
    //命令行：TinyEDA.exe [项目.xml] —— 直接打开指定项目（便于脚本/文件关联/自动化验证）
    if(argc > 1) frame->open_project_file(wxString(argv[1]));
    return true;
}

wxIMPLEMENT_APP(App);
