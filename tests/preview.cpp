// Minimal equivalent of the preview host in Screen Saver Settings. The parent
// belongs to the test, never an existing user window or a real control panel.
#include <windows.h>
#include <string>
#include <cstdio>

// Run the full-screen checks only on the CI desktop. Target the test child's
// windows by process ID, without injecting global input or changing preferences.
static bool settingsPreview(std::wstring file,bool standalone) {
    std::wstring cmd=L"\""+file+L"\""+(standalone?L" /c":L"");
    STARTUPINFOW startup{sizeof startup};
    PROCESS_INFORMATION proc{};
    if(!CreateProcessW(file.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&proc)) return false;
    auto waitFor=[&](const wchar_t *name) -> HWND {
        for(int attempt=0;attempt<200;attempt++) {
            HWND w=nullptr;
            while((w=FindWindowExW(nullptr,w,nullptr,name))) {
                DWORD pid=0;
                GetWindowThreadProcessId(w,&pid);
                if(pid==proc.dwProcessId && IsWindowVisible(w)) return w;
            }
            if(WaitForSingleObject(proc.hProcess,50)==WAIT_OBJECT_0) break;
        }
        return nullptr;
    };
    auto exercise=[&] {
        if(!standalone) {
            HWND main=waitFor(L"Glimlow");
            if(!main || !PostMessageW(main,WM_KEYDOWN,'C',1)) return false;
        }
        HWND settings=waitFor(L"Glimlow Settings");
        if(!settings || !IsWindowEnabled(GetDlgItem(settings,189))) return false;
        for(UINT event:{WM_KEYDOWN,WM_LBUTTONDOWN}) {
            if(!PostMessageW(settings,WM_COMMAND,MAKEWPARAM(189,BN_CLICKED),0)) return false;
            HWND screen=nullptr;
            for(int i=0;i<100 && IsWindowVisible(settings);++i) Sleep(20);
            if(IsWindowVisible(settings) || !(screen=waitFor(L"Glimlow"))) return false;
            PostMessageW(screen,WM_MOUSEMOVE,0,MAKELPARAM(60,80));
            Sleep(350);
            RECT r{};
            MONITORINFO monitor{sizeof monitor};
            if(IsWindowVisible(settings) || !GetWindowRect(screen,&r) ||
               !GetMonitorInfoW(MonitorFromWindow(screen,MONITOR_DEFAULTTOPRIMARY),&monitor) ||
               !EqualRect(&r,&monitor.rcMonitor)) return false;
            if(!PostMessageW(screen,event,event==WM_KEYDOWN?VK_ESCAPE:0,1) ||
               waitFor(L"Glimlow Settings")!=settings) return false;
        }
        PostMessageW(settings,WM_CLOSE,0,0);
        if(!standalone) {
            auto main=waitFor(L"Glimlow");
            if(!main || !PostMessageW(main,WM_CLOSE,0,0)) return false;
        }
        DWORD code=1;
        return WaitForSingleObject(proc.hProcess,5000)==WAIT_OBJECT_0 && GetExitCodeProcess(proc.hProcess,&code) && !code;
    };
    bool ok=exercise();
    if(!ok) TerminateProcess(proc.hProcess,1);
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    printf("Full-screen Settings preview (%s), Escape and click: %s\n",standalone?"Control Panel":"app",ok?"PASS":"FAIL");
    return ok;
}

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
        HWND child=FindWindowExW(host,nullptr,L"GlimlowWindow",nullptr);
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
    if(!ok || code) return 4;
    if(GetEnvironmentVariableW(L"GITHUB_ACTIONS",nullptr,0)) {
        std::wstring app=argv[1];
        app.replace(app.size()-4,4,L".exe");
        if(!settingsPreview(app,false) || !settingsPreview(argv[1],true)) return 5;
    }
    return 0;
}
