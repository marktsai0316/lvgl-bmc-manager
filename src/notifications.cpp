#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "events.h"
#ifdef _WIN32
#include <SDL_syswm.h>
#include <shellapi.h>
namespace {
NOTIFYICONDATAW tray{};
}
#endif
static unsigned windowId=0;
void bindNotificationWindow(unsigned id){windowId=id;}
void desktopNotice(const std::string& text,bool sound){
    auto window=SDL_GetWindowFromID(windowId);
    if(!window)return;
#if SDL_VERSION_ATLEAST(2,0,16)
    SDL_FlashWindow(window,SDL_FLASH_BRIEFLY);
#endif
#ifdef _WIN32
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if(!SDL_GetWindowWMInfo(window,&info))return;
    if(!tray.hWnd){
        tray.cbSize=sizeof(tray);
        tray.hWnd=info.info.win.window;tray.uID=5;
        tray.uFlags=NIF_ICON|NIF_TIP;
        tray.hIcon=LoadIconW(nullptr,MAKEINTRESOURCEW(32516));
        wcscpy_s(tray.szTip,L"BMC Manager");
        if(!Shell_NotifyIconW(NIM_ADD,&tray)){tray.hWnd=nullptr;return;}
    }
    tray.uFlags=NIF_INFO;
    tray.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
    wcscpy_s(tray.szInfoTitle,L"BMC Manager");
    MultiByteToWideChar(CP_UTF8,0,text.substr(0,240).c_str(),-1,tray.szInfo,256);
    Shell_NotifyIconW(NIM_MODIFY,&tray);
    if(sound)MessageBeep(MB_ICONASTERISK);
#endif
}
void closeNotifications(){
#ifdef _WIN32
    if(tray.hWnd)Shell_NotifyIconW(NIM_DELETE,&tray);
#endif
}
