// XScreenSaver supplies the parent window and handles locking and dismissal.
#include "render.h"
#include "preferred_style.h"
#include <epoxy/glx.h>
#include <unistd.h>
#include <chrono>
#include <cstdlib>

int xscreen(const char *parent) {
    if(!parent) return 2;
    Window id=strtoul(parent,nullptr,0);
    Display *d=XOpenDisplay(nullptr);
    XWindowAttributes b{};
    if(!d || !id || !XGetWindowAttributes(d,id,&b)) return 2;
    int props[]={GLX_RGBA,GLX_DOUBLEBUFFER,GLX_RED_SIZE,8,GLX_GREEN_SIZE,8,GLX_BLUE_SIZE,8,None};
    XVisualInfo *v=glXChooseVisual(d,XScreenNumberOfScreen(b.screen),props);
    if(!v) return 3;
    XSetWindowAttributes a{};
    a.colormap=XCreateColormap(d,id,v->visual,AllocNone);
    Window w=XCreateWindow(d,id,0,0,b.width,b.height,0,v->depth,InputOutput,v->visual,CWColormap|CWBorderPixel,&a);
    XSelectInput(d,id,StructureNotifyMask);XMapWindow(d,w);
    auto ctx=glXCreateContext(d,v,nullptr,True);
    if(!ctx || !glXMakeCurrent(d,w,ctx))return 4;
    sf::GL gpu;
    sf::Journey journey(glimlow::favorite());
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now(),next=start;
    while(true){
        while(XPending(d)){
            XEvent event;XNextEvent(d,&event);
            if(event.type==DestroyNotify) return 0;
            if(event.type==ConfigureNotify) {
                b.width=event.xconfigure.width;b.height=event.xconfigure.height;
                XResizeWindow(d,w,b.width,b.height);
            }
        }
        double t=std::chrono::duration<double>(Clock::now()-start).count();
        bool preview=b.width<640;
        int screen=std::max(0,atoi(getenv("XSCREENSAVER_SCREEN")?getenv("XSCREENSAVER_SCREEN"):"0"));
        auto frame=journey.appearance.render(t,screen,float(b.width)/b.height,sf::brightness(!preview,t));
        journey.prepare(frame,t,screen);
        gpu.draw(b.width,b.height,frame);glXSwapBuffers(d,w);
        next+=std::chrono::microseconds(preview?66667:33333);
        auto delay=std::chrono::duration_cast<std::chrono::microseconds>(next-Clock::now()).count();
        if(delay>0) usleep(delay);else next=Clock::now();
    }
}
