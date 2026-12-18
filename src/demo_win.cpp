#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

// 不經 cmd.exe 啟動 Python，避免啟動期間閃現主控台。
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768) return 1;
    std::wstring base(path,n);
    base.resize(base.find_last_of(L"\\/"));
    std::wstring cmd=L"python.exe \""+base+L"\\simulator\\demo.py\"";
    STARTUPINFOW si{};
    si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    DWORD result=1;
    if(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                      nullptr,base.c_str(),&si,&pi)){
        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess,INFINITE);
        GetExitCodeProcess(pi.hProcess,&result);
        CloseHandle(pi.hProcess);
    }
    if(result)
        MessageBoxW(nullptr,L"Cannot run the demo. Check Python 3, the extracted files and loopback ports.",
                    L"BMC Manager",MB_OK|MB_ICONERROR);
    return int(result);
}
