#include "display.h"
#include "../windows/playback.h"
#include <windowsx.h>
#include <shellapi.h>
#include <chrono>
#include "../windows/settings.h"
#include <memory>
#include <vector>

namespace sf {
using Clock=std::chrono::steady_clock;
using Seconds=std::chrono::duration<double>;
constexpr wchar_t windowClass[]=L"GlimlowWindow";
constexpr wchar_t title[]=L"Glimlow";
constexpr UINT reconfigure=WM_APP+1;
constexpr UINT toggle=WM_APP+2;
constexpr UINT endPreview=WM_APP+3;

static BOOL CALLBACK monitorRect(HMONITOR,HDC,LPRECT rect,LPARAM ptr) {
    auto& list=*reinterpret_cast<std::vector<RECT>*>(ptr);
    if(rect->left==0 && rect->top==0) list.insert(list.begin(),*rect);
    else list.push_back(*rect);
    return TRUE;
}
static RECT windowBounds(HMONITOR m) {
    MONITORINFO monitor{sizeof monitor};
    GetMonitorInfo(m,&monitor);
    RECT a=monitor.rcWork;
    int w=std::min(1120,int((a.right-a.left)*.78));
    int h=std::min(w*9/16,int((a.bottom-a.top)*.8));
    int x=(a.right+a.left-w)/2, y=(a.bottom+a.top-h)/2;
    return {x,y,x+w,y+h};
}
static void position(HWND w,RECT b) {
    SetWindowPos(w,nullptr,b.left,b.top,b.right-b.left,b.bottom-b.top,SWP_NOZORDER|SWP_NOACTIVATE);
}
class App {
    Options options;
    HINSTANCE instance;
    HWND mainWindow=nullptr;
    std::vector<Display> displays;
    std::unique_ptr<Renderer> gpu;
    std::unique_ptr<Timing> timing;
    HWND dialog=nullptr;
    SettingsPreview settingsPreview;
    settings::Playback playback{Art::Evolve,[this](Preferences prefs,Setting setting){
        if(setting==Setting::Audio) {
            if(options.mode==Mode::App && active()) systemAudio.select(prefs.audio);
            return;
        }
        for(size_t i=0;i<displays.size();i++) displays[i].journey.apply(elapsed,int(i),prefs,setting);
    },[this](HWND settings,Preferences prefs){
        if(settingsPreview.active() || full || !active()) return;
        settingsPreview.begin(displays.front().journey,elapsed,prefs);
        ShowWindow(settings,SW_HIDE);
        EnableWindow(mainWindow,TRUE);
        exchange();
        SetForegroundWindow(mainWindow);
    }};
    void returnToSettings() {
        if(options.mode==Mode::Settings) {quit();return;}
        if(!settingsPreview.active()) return;
        settingsPreview.end(displays.front().journey,elapsed);
        exchange();
        EnableWindow(mainWindow,FALSE);
        ShowWindow(dialog,SW_SHOW);
        SetForegroundWindow(dialog);
        SetFocus(GetDlgItem(dialog,189));
    }
    void showSettings() {
        if(IsWindow(dialog)) {SetForegroundWindow(dialog);return;}
        initSettings();
        playback.playing=displays.front().journey.target;
        dialog=CreateDialogParamW(instance,MAKEINTRESOURCEW(201),mainWindow,configure,reinterpret_cast<LPARAM>(&playback));
        if(!dialog) {
            MessageBoxW(mainWindow,L"Could not open Settings.",L"Glimlow",MB_ICONERROR);return;
        }
        // Keep pumping frames behind the dialog while it handles keyboard focus.
        EnableWindow(mainWindow,FALSE);
        ShowWindow(dialog,SW_SHOW);
    }

    RECT restored{};
    HPOWERNOTIFY supply=nullptr, panel=nullptr;
    PlaybackPower state;
    bool full=false,hover=false,pressed=false,holding=false,running=true,layoutPending=false;
    POINT lastMouse{};
    Clock::time_point idleStart=Clock::now();
    Quality quality;
    double elapsed=0;
    bool preview() const {return options.mode==Mode::Preview;}
    bool saver() const {return options.mode==Mode::Saver;}
    bool active() const {return running && state.active();}
    void power() {
        bool request=stayAwake(full && options.mode==Mode::App && !settingsPreview.active(),active(),state.ac);
        if (request!=holding) {
            EXECUTION_STATE flags=ES_CONTINUOUS;
            if(request) flags|=ES_SYSTEM_REQUIRED|ES_DISPLAY_REQUIRED;
            if(SetThreadExecutionState(flags)) holding=request;
        }
    }
    void quit() {
        systemAudio.stop();
        running=false;
        power();
    }
    HWND createWindow(RECT rect, bool first) {
        DWORD style=preview()?WS_CHILD:WS_POPUP;
        DWORD ex=first?(preview()?0:WS_EX_APPWINDOW):WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
        HWND owner=preview()?options.parent:mainWindow;
        HWND hwnd=CreateWindowEx(ex,windowClass,first?title:L"Glimlow Display",style,
            rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,owner,nullptr,instance,this);
        if(!hwnd) throw std::runtime_error("Cannot open display window");
        return hwnd;
    }
    void removeSecondaries() {
        while(displays.size()>1) {
            HWND hwnd=displays.back().hwnd;
            displays.pop_back();
            DestroyWindow(hwnd);
        }
    }
    void layout() {
        layoutPending=false;
        if (preview()) {
            RECT bounds{};
            if(!GetClientRect(options.parent,&bounds)) {quit();return;}
            RECT child{};
            GetClientRect(mainWindow,&child);
            if(!EqualRect(&child,&bounds)) position(mainWindow,bounds);
            return;
        }
        removeSecondaries();
        if(full) {
            std::vector<RECT> rects;
            EnumDisplayMonitors(nullptr,nullptr,monitorRect,reinterpret_cast<LPARAM>(&rects));
            if(!rects.empty()) position(mainWindow,rects.front());
            for(size_t n=1;n<rects.size();n++) {
                auto hwnd=createWindow(rects[n],false);
                displays.emplace_back(hwnd);
                displays.back().journey=displays.front().journey;
                displays.back().journey.started=-duration;
                ShowWindow(hwnd,SW_SHOWNOACTIVATE);
            }
        } else {
            if(!MonitorFromRect(&restored,MONITOR_DEFAULTTONULL))
                restored=windowBounds(MonitorFromPoint({},MONITOR_DEFAULTTOPRIMARY));
            position(mainWindow,restored);
        }
        quality={};
        power();
    }
    void exchange() {
        if(options.mode!=Mode::App) return;
        if(!full) GetWindowRect(mainWindow,&restored);
        full=!full;
        hover=pressed=false;
        idleStart=Clock::now();
        GetCursorPos(&lastMouse);
        layout();
        SetCursor(full?nullptr:LoadCursor(nullptr,IDC_ARROW));
    }
    static float dpiScale(HWND hwnd) { return GetDpiForWindow(hwnd)/96.f; }
    bool button(HWND hwnd,int x,int y) const {
        if(full || preview()) return false;
        RECT b{};GetClientRect(hwnd,&b);
        float s=dpiScale(hwnd);
        return std::abs((b.right-x)/s-34)<=21 && std::abs(y/s-34)<=21;
    }
    void requestLayout() {
        if(!layoutPending && mainWindow && (full||preview())) {
            layoutPending=true;
            PostMessage(mainWindow,reconfigure,0,0);
        }
    }
    void input() {
        if(saver()) quit();
        else if(full) idleStart=Clock::now();
    }
    LRESULT message(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        const bool primary=hwnd==mainWindow;
        if(settingsPreview.active() || options.mode==Mode::Settings) {
            if(msg==WM_CLOSE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN ||
               msg==WM_MBUTTONDOWN || msg==WM_XBUTTONDOWN || msg==WM_POINTERDOWN ||
               (msg==WM_KEYDOWN && w==VK_ESCAPE)) {
                PostMessageW(mainWindow,endPreview,0,0);
                return 0;
            }
            if(msg==WM_KEYDOWN) return 0;
        }
        switch(msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_CLOSE: quit();return 0;
        case WM_DESTROY:
            if(primary) quit();
            return 0;
        case WM_SIZE:
            if(primary && !preview()) {state.notify(msg,w,l);power();}
            break;
        case WM_DISPLAYCHANGE:
            if (primary) requestLayout();
            break;
        case WM_DPICHANGED:
            if(!full && !preview()) position(hwnd,*reinterpret_cast<RECT*>(l));
            return 0;
        case WM_POWERBROADCAST:
            state.notify(msg,w,l);
            if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND) requestLayout();
            power();return TRUE;
        case WM_WTSSESSION_CHANGE:
            state.notify(msg,w,l);
            power();return 0;
        case WM_SYSCOMMAND:
            if(full && !settingsPreview.active() && options.mode!=Mode::Settings &&
               (w&0xfff0)==SC_SCREENSAVE && !(w&SCF_ISSECURE)) return 0;
            if((w&0xfff0)==SC_MAXIMIZE) return 0;
            break;
        case WM_ACTIVATEAPP:
            if(!w && saver() && primary) quit();
            break;
        case WM_SETCURSOR:
            if(full) {SetCursor(nullptr);return TRUE;}
            if(LOWORD(l)==HTCLIENT && !preview()) {
                SetCursor(LoadCursor(nullptr,hover?IDC_HAND:IDC_ARROW));return TRUE;
            }
            break;
        case WM_NCHITTEST: {
            if(full || preview()) return HTCLIENT;
            POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(hwnd,&p);
            RECT b{};GetClientRect(hwnd,&b);
            int grip=int(6*dpiScale(hwnd));
            bool left=p.x<grip,right=p.x>=b.right-grip;
            if(p.y<grip) return left?HTTOPLEFT:(right?HTTOPRIGHT:HTTOP);
            if(p.y>=b.bottom-grip) return left?HTBOTTOMLEFT:(right?HTBOTTOMRIGHT:HTBOTTOM);
            if(left||right) return left?HTLEFT:HTRIGHT;
            return HTCLIENT;
        }
        case WM_GETMINMAXINFO:
            if(!full && !preview()) reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={320,200};
            return 0;
        case WM_MOUSEMOVE:
            if(full) {
                POINT p{};GetCursorPos(&p);
                if(std::abs(p.x-lastMouse.x)>4 || std::abs(p.y-lastMouse.y)>4) {
                    lastMouse=p;input();
                }
            } else if(!preview()) {
                hover=button(hwnd,GET_X_LPARAM(l),GET_Y_LPARAM(l));
                if(hover) {
                    TRACKMOUSEEVENT track{sizeof track,TME_LEAVE,hwnd,0};
                    TrackMouseEvent(&track);
                }
            }
            return 0;
        case WM_MOUSELEAVE: hover=false;return 0;
        case WM_LBUTTONDOWN:
            if(full) input();
            else if(button(hwnd,GET_X_LPARAM(l),GET_Y_LPARAM(l))) {pressed=true;SetCapture(hwnd);}
            else if(!preview()) {
                POINT p{};GetCursorPos(&p);
                SendMessage(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(p.x,p.y));
            }
            return 0;
        case WM_LBUTTONUP:
            if(pressed) {
                pressed=false;ReleaseCapture();
                if(button(hwnd,GET_X_LPARAM(l),GET_Y_LPARAM(l))) PostMessage(mainWindow,toggle,0,0);
            }
            return 0;
        case WM_CAPTURECHANGED: pressed=false;return 0;
        case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:case WM_XBUTTONDOWN:case WM_MOUSEWHEEL:
        case WM_POINTERDOWN: input();break;
        case WM_SYSKEYDOWN:
            input();break;
        case WM_KEYDOWN:
            input();
            if(options.mode!=Mode::App || (l&(1L<<30))) return 0;
            if(w==VK_F11 || (w==VK_ESCAPE && full) || (w==VK_RETURN && !full))
                PostMessage(mainWindow,toggle,0,0);
            if(w=='C') {
                if(full) exchange();
                showSettings();
            } else if(w=='F' || presetKey(int(w))) {
                auto art=w=='F'?displays.front().journey.next(elapsed):choiceForKey(int(w));
                int screen=0;
                for(auto& d:displays) d.journey.select(elapsed,screen++,art);
            }
            return 0;
        }
        return DefWindowProc(hwnd,msg,w,l);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_NCCREATE) SetWindowLongPtr(hwnd,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCT*>(l)->lpCreateParams));
        auto self=reinterpret_cast<App*>(GetWindowLongPtr(hwnd,GWLP_USERDATA));
        return self?self->message(hwnd,msg,w,l):DefWindowProc(hwnd,msg,w,l);
    }
    void render(Clock::time_point now) {
        if(!gpu) {
            gpu=std::make_unique<Renderer>();
            timing=std::make_unique<Timing>(*gpu);
        }
        if(preview()) layout();
        if(!running) return;
        for(auto& d:displays) {
            RECT b{}; GetClientRect(d.hwnd,&b);
            if(b.right<=0 || b.bottom<=0) return;
            d.prepare(*gpu,resolution(b.right,b.bottom,quality.scale));
        }
        float light=brightness(full,Seconds(now-idleStart).count());
        timing->begin(*gpu);
        int n=0;
        for(auto& d:displays) {
            RECT b{}; GetClientRect(d.hwnd,&b);
            auto [data,style]=playbackFrame(d.journey,options.mode,elapsed,n,float(b.right)/std::max(1L,b.bottom),light);
            ++n;
            if(!full && !preview()) {
                float dpi=dpiScale(d.hwnd);
                data.ui={b.right/dpi,b.bottom/dpi,hover?1.f:0.f,1.f};
            }
            d.draw(*gpu,data,style);
        }
        timing->end(*gpu);
        for(auto& d:displays) d.present();
        quality.sample(timing->result(*gpu));
    }
public:
    App(HINSTANCE h,Options o):options(o),instance(h),full(o.mode==Mode::Saver || o.mode==Mode::Settings) {}
    ~App() {
        quit();
        if(supply) UnregisterPowerSettingNotification(supply);
        if(panel) UnregisterPowerSettingNotification(panel);
        if(mainWindow) WTSUnRegisterSessionNotification(mainWindow);
        removeSecondaries();
        displays.clear();
        if(IsWindow(mainWindow)) DestroyWindow(mainWindow);
    }
    void run(Preferences initial);
};
void App::run(Preferences initial) {
    WNDCLASSEX wc{sizeof(WNDCLASSEX)};
    wc.lpfnWndProc=proc;wc.hInstance=instance;
    wc.lpszClassName=windowClass;
    wc.hIcon=LoadIcon(instance,MAKEINTRESOURCE(100));
    wc.hIconSm=static_cast<HICON>(LoadImage(instance,MAKEINTRESOURCE(100),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    wc.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    if(!RegisterClassEx(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Cannot register main window");
    restored=windowBounds(MonitorFromPoint({},MONITOR_DEFAULTTOPRIMARY));
    if(preview() && !IsWindow(options.parent)) return;
    mainWindow=createWindow(restored,true);
    displays.emplace_back(mainWindow);
    displays.front().journey=Journey(initial);
    GetCursorPos(&lastMouse);
    supply=RegisterPowerSettingNotification(mainWindow,&GUID_ACDC_POWER_SOURCE,DEVICE_NOTIFY_WINDOW_HANDLE);
    panel=RegisterPowerSettingNotification(mainWindow,&GUID_SESSION_DISPLAY_STATUS,DEVICE_NOTIFY_WINDOW_HANDLE);
    WTSRegisterSessionNotification(mainWindow,NOTIFY_FOR_THIS_SESSION);
    layout();
    ShowWindow(mainWindow,preview()?SW_SHOWNOACTIVATE:SW_SHOW);
    if(full) SetCursor(nullptr);
    auto last=Clock::now(),next=last;
    const auto step=std::chrono::duration_cast<Clock::duration>(Seconds(1./(preview()?15:30)));
    int retries=0;
    while(running) {
        MSG m{};
        while(running && PeekMessage(&m,nullptr,0,0,PM_REMOVE)) {
            if(m.message==WM_QUIT) quit();
            else if(m.hwnd==mainWindow && m.message==endPreview) returnToSettings();
            else if(IsWindowVisible(dialog) && IsDialogMessageW(dialog,&m)) continue;
            else if(m.hwnd==mainWindow && m.message==toggle) exchange();
            else if(m.hwnd==mainWindow && m.message==reconfigure) layout();
            else {TranslateMessage(&m);DispatchMessage(&m);}
        }
        if(!running) break;
        auto now=Clock::now();
        if(!active()) {
            MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            last=next=Clock::now();
            continue;
        }
        if(now<next) {
            auto delay=std::chrono::ceil<std::chrono::milliseconds>(next-now).count();
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(delay),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
        elapsed+=std::min(.1,Seconds(now-last).count());
        last=now;
        next+=step;
        if(next<=now) next=now+step;
        try {
            render(now);
            retries=0;
        } catch(const GraphicsError& e) {
            for(auto& d:displays) d.release();
            timing.reset();
            gpu.reset();
            if(++retries>5 || e.hr==E_FAIL) throw;
            next=now+std::chrono::milliseconds(500*retries);
        }
    }
}
} // namespace sf

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    using namespace sf;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv) return 1;
    wchar_t path[MAX_PATH]{};
    GetModuleFileName(nullptr,path,MAX_PATH);
    const wchar_t* ext=std::wcsrchr(path,L'.');
    auto args=parse(argc,argv,ext && !_wcsicmp(ext,L".scr"));
    LocalFree(argv);
    if(args.mode==Mode::Invalid) return 1;
    if(args.mode==Mode::Settings) {
        // The Control Panel's /c dialog has no desktop renderer to borrow.
        initSettings();
        settings::Playback controls{Art::Evolve,{},[&](HWND dlg,Preferences prefs){
            ShowWindow(dlg,SW_HIDE);
            try {App(instance,args).run(prefs);}
            catch(const std::exception& e) {MessageBoxA(dlg,e.what(),"Glimlow",MB_OK|MB_ICONERROR);}
            ShowWindow(dlg,SW_SHOW);
            SetFocus(GetDlgItem(dlg,189));
        }};
        DialogBoxParamW(instance,MAKEINTRESOURCEW(201),IsWindow(args.parent)?args.parent:nullptr,
                        configure,reinterpret_cast<LPARAM>(&controls));
        return 0;
    }
    try {App(instance,args).run(favorite());}
    catch(const std::exception& e) {
        if(args.mode==Mode::App) MessageBoxA(nullptr,e.what(),"Glimlow",MB_OK|MB_ICONERROR);
        return 1;
    }
    return 0;
}
