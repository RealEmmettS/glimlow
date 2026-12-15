// Minimal equivalent of the preview host in Screen Saver Settings. The parent
// belongs to the test, never an existing user window or a real control panel.
#include <windows.h>
#include <string>
#include <cstdio>

int wmain(int argc,wchar_t** argv) {
    if(argc!=2) return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND host=CreateWindowW(L"STATIC",L"Preview host",WS_POPUP,0,0,240,135,
                            nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    if(!host) return 2;
    std::wstring cmd=L"\""+std::wstring(argv[1])+L"\" /p "+std::to_wstring(UINT_PTR(host));
    STARTUPINFOW startup{sizeof startup};
    PROCESS_INFORMATION proc{};
    if(!CreateProcessW(argv[1],cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&proc))
        return 3;
    auto pump=[&](DWORD ms) {
        ULONGLONG end=GetTickCount64()+ms;
        do {
            MSG m{};
            while(PeekMessage(&m,nullptr,0,0,PM_REMOVE)) DispatchMessage(&m);
            if(WaitForSingleObject(proc.hProcess,10)==WAIT_OBJECT_0) break;
        } while(GetTickCount64()<end);
    };
    auto fits=[&]() {
        HWND child=FindWindowExW(host,nullptr,L"ScreenFractalWindow",nullptr);
        DWORD pid=0;
        RECT a{},b{};
        if(!child) return false;
        GetWindowThreadProcessId(child,&pid);
        return pid==proc.dwProcessId && GetClientRect(host,&a) &&
               GetClientRect(child,&b) && EqualRect(&a,&b);
    };
    pump(2000);
    bool ok=fits();
    SetWindowPos(host,nullptr,0,0,320,200,SWP_NOACTIVATE|SWP_NOZORDER);
    pump(700);
    ok=ok && fits();
    DestroyWindow(host);
    pump(3000);
    DWORD code=1;
    GetExitCodeProcess(proc.hProcess,&code);
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    printf("Preview child and resize: %s, exit after parent closed: %lu\n",ok?"PASS":"FAIL",code);
    return ok && !code ? 0 : 4;
}
