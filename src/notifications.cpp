#define SDL_MAIN_HANDLED
#ifdef _WIN32
// 避免 SDL 將 Windows API 版本降到不含新式檔案視窗的舊版。
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <SDL.h>
#include "events.h"
#ifdef _WIN32
#include <SDL_syswm.h>
#include <shellapi.h>
#include <commctrl.h>
#include <imm.h>
#include <shobjidl.h>
#include <thread>
namespace {
NOTIFYICONDATAW tray{};
constexpr UINT trayEvent=WM_APP+113;
LRESULT CALLBACK trayProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==trayEvent&&(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK||l==WM_RBUTTONUP)){
        ShowWindow(hwnd,SW_RESTORE);SetForegroundWindow(hwnd);return 0;
    }
    static const UINT recreated=RegisterWindowMessageW(L"TaskbarCreated");
    if(msg==recreated&&tray.hWnd){
        tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        if(!Shell_NotifyIconW(NIM_ADD,&tray))ShowWindow(hwnd,SW_RESTORE);
    }
    return DefSubclassProc(hwnd,msg,w,l);
}
const wchar_t* runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// 登入啟動僅限模擬模式，需明確帶入 --lab，避免在背景掃描預設的實體網段。
std::wstring startupCommand(){
    wchar_t path[32768];
    auto len=GetModuleFileNameW(nullptr,path,32768);
    return len&&len<32768?L"\""+std::wstring(path,len)+L"\" --lab":L"";
}
}
#endif
static unsigned windowId=0;
void bindNotificationWindow(unsigned id){windowId=id;}
bool startup113(bool write,bool enable){
#ifdef _WIN32
    auto cmd=startupCommand();
    if(cmd.empty())return false;
    wchar_t value[32768];DWORD size=sizeof(value);
    auto rc=RegGetValueW(HKEY_CURRENT_USER,runKey,L"LVGLBMCManager",RRF_RT_REG_SZ,nullptr,value,&size);
    if(!write)return rc==ERROR_SUCCESS&&cmd==value;
    if(rc!=ERROR_FILE_NOT_FOUND&&(rc!=ERROR_SUCCESS||cmd!=value))return false;
    if(!enable&&rc==ERROR_FILE_NOT_FOUND)return true;
    HKEY key{};
    if(RegOpenKeyExW(HKEY_CURRENT_USER,runKey,0,KEY_SET_VALUE,&key)!=ERROR_SUCCESS)return false;
    auto result=enable?RegSetValueExW(key,L"LVGLBMCManager",0,REG_SZ,
        reinterpret_cast<const BYTE*>(cmd.c_str()),DWORD((cmd.size()+1)*sizeof(wchar_t))):
        RegDeleteValueW(key,L"LVGLBMCManager");
    RegCloseKey(key);return result==ERROR_SUCCESS;
#else
    return false;
#endif
}
static bool trayReady(){
#ifdef _WIN32
    if(tray.hWnd)return true;
    auto window=SDL_GetWindowFromID(windowId);
    SDL_SysWMinfo info{};SDL_VERSION(&info.version);
    if(!window||!SDL_GetWindowWMInfo(window,&info))return false;
    auto hwnd=info.info.win.window;
    if(!SetWindowSubclass(hwnd,trayProc,113,0))return false;
    tray.cbSize=sizeof(tray);tray.hWnd=hwnd;tray.uID=5;
    tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;tray.uCallbackMessage=trayEvent;
    tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));
    wcscpy_s(tray.szTip,L"BMC Manager");
    if(Shell_NotifyIconW(NIM_ADD,&tray))return true;
    RemoveWindowSubclass(hwnd,trayProc,113);tray.hWnd=nullptr;
#endif
    return false;
}
void minimize113(){
#ifdef _WIN32
    if(trayReady()&&IsIconic(tray.hWnd))ShowWindow(tray.hWnd,SW_HIDE);
#endif
}
// 注音等輸入法會攔截英數按鍵，只有可輸入中文的欄位才啟用。SDL 可能重新啟用，因此每輪核對。
void allowIme(bool allow){
#ifdef _WIN32
    auto window=SDL_GetWindowFromID(windowId);
    SDL_SysWMinfo info{};SDL_VERSION(&info.version);
    if(!window||!SDL_GetWindowWMInfo(window,&info)||info.subsystem!=SDL_SYSWM_WINDOWS)return;
    auto hwnd=info.info.win.window;
    auto context=ImmGetContext(hwnd);
    // 離開欄位時放棄未完成的組字，避免留到下一個欄位。
    if(context&&!allow)ImmNotifyIME(context,NI_COMPOSITIONSTR,CPS_CANCEL,0);
    if(context)ImmReleaseContext(hwnd,context);
    if(allow!=(context!=nullptr))ImmAssociateContextEx(hwnd,nullptr,allow?IACE_DEFAULT:0);
#else
    (void)allow;
#endif
}
std::string imeComposition(){
    std::string out;
#ifdef _WIN32
    auto window=SDL_GetWindowFromID(windowId);
    SDL_SysWMinfo info{};SDL_VERSION(&info.version);
    if(!window||!SDL_GetWindowWMInfo(window,&info)||info.subsystem!=SDL_SYSWM_WINDOWS)return out;
    auto hwnd=info.info.win.window;
    auto context=ImmGetContext(hwnd);
    if(!context)return out;
    wchar_t text[256];
    auto bytes=ImmGetCompositionStringW(context,GCS_COMPSTR,text,sizeof text);
    ImmReleaseContext(hwnd,context);
    if(bytes>0){
        int n=int(bytes/sizeof(wchar_t));
        out.resize(size_t(n)*3);
        out.resize(size_t(WideCharToMultiByte(CP_UTF8,0,text,n,out.data(),int(out.size()),nullptr,nullptr)));
    }
#endif
    return out;
}
std::shared_ptr<FilePick> chooseFile(bool folder,const std::filesystem::path& start){
#ifdef _WIN32
    auto window=SDL_GetWindowFromID(windowId);
    SDL_SysWMinfo info{};SDL_VERSION(&info.version);
    if(!window||!SDL_GetWindowWMInfo(window,&info)||info.subsystem!=SDL_SYSWM_WINDOWS)return nullptr;
    auto pick=std::make_shared<FilePick>();
    std::thread([pick,folder,start,owner=info.info.win.window]{
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
        // GetOpenFileName 在瀏覽資料夾時會改變整個程式的工作目錄，使相對路徑的憑證檔無法讀取，因此不使用。
        IFileOpenDialog* ask=nullptr;
        if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ask)))){
            FILEOPENDIALOGOPTIONS options=0;
            IShellItem* item=nullptr;
            PWSTR path=nullptr;
            IShellItem* from=nullptr;
            if(!start.empty()&&SUCCEEDED(SHCreateItemFromParsingName(start.c_str(),nullptr,IID_PPV_ARGS(&from)))){
                ask->SetFolder(from);
                from->Release();
            }
            const auto kind=folder?FOS_PICKFOLDERS|FOS_PATHMUSTEXIST:FOS_FILEMUSTEXIST;
            if(SUCCEEDED(ask->GetOptions(&options))&&
               SUCCEEDED(ask->SetOptions(options|FOS_NOCHANGEDIR|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|kind))&&
               SUCCEEDED(ask->Show(owner))&&SUCCEEDED(ask->GetResult(&item))&&
               SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path)))pick->path=std::filesystem::path(path);
            CoTaskMemFree(path);
            if(item)item->Release();
            ask->Release();
        }
        CoUninitialize();
        pick->done=true;
    }).detach();
    return pick;
#else
    (void)folder;(void)start;
    return nullptr;
#endif
}
void desktopNotice(const std::string& text,bool sound){
    auto window=SDL_GetWindowFromID(windowId);
    if(!window)return;
#if SDL_VERSION_ATLEAST(2,0,16)
    SDL_FlashWindow(window,SDL_FLASH_BRIEFLY);
#endif
#ifdef _WIN32
    if(!trayReady())return;
    tray.uFlags=NIF_INFO;
    tray.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
    wcscpy_s(tray.szInfoTitle,L"BMC Manager");
    MultiByteToWideChar(CP_UTF8,0,text.substr(0,240).c_str(),-1,tray.szInfo,256);
    Shell_NotifyIconW(NIM_MODIFY,&tray);
    if(sound)MessageBeep(MB_ICONASTERISK);
#endif
}
bool quietNotices(){
#ifdef _WIN32
    // Windows 10 沒有公開的查詢方式，改讀系統狀態。無法讀取時視為關閉，不顯示提示。
    struct StateName {ULONG data[2];};
    using Query=LONG(NTAPI*)(const StateName*,const void*,const void*,ULONG*,void*,ULONG*);
    static const auto query=[]{
        auto found=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryWnfStateData");
        return reinterpret_cast<Query>(reinterpret_cast<void*>(found));
    }();
    if(!query)return false;
    const StateName focus={{0xA3BF1C75,0x0D83063E}};
    ULONG change=0,mode=0,size=sizeof mode;
    return query(&focus,nullptr,nullptr,&change,&mode,&size)==0&&size==sizeof mode&&(mode==1||mode==2);
#else
    return false;
#endif
}
void closeNotifications(){
#ifdef _WIN32
    if(tray.hWnd){Shell_NotifyIconW(NIM_DELETE,&tray);RemoveWindowSubclass(tray.hWnd,trayProc,113);tray.hWnd=nullptr;}
#endif
}
