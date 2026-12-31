#include "open_external.h"
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
bool openExternal(const std::string& target){
    int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,target.c_str(),-1,nullptr,0);
    if(size<=1)return false;
    std::wstring wide(size_t(size),L'\0');
    MultiByteToWideChar(CP_UTF8,0,target.c_str(),-1,&wide[0],size);
    bool ready=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE));
    SHELLEXECUTEINFOW info{};
    info.cbSize=sizeof info;
    // 執行緒隨即結束，須等 Windows 完成交接。失敗時由程式顯示訊息，不跳出系統對話框。
    info.fMask=SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    info.lpVerb=L"open";
    info.lpFile=wide.c_str();
    info.nShow=SW_SHOWNORMAL;
    bool opened=ShellExecuteExW(&info);
    if(ready)CoUninitialize();
    return opened;
}
#endif
