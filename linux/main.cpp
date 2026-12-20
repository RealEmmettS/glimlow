#include "activation.h"
#include "preferred_style.h"
#include "render.h"
#include "gallery_controls.h"
#include "system_audio.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>
#include <string>
#include <cstdlib>
int xscreen(const char*);
namespace {
struct Surface {
    GtkWindow *window;
    GtkGLArea *area;
    sf::GL gl;
    sf::Journey journey;
    int index;
    bool hover=false;
};
GtkApplication *app;
std::vector<std::unique_ptr<Surface>> panels;
bool capture=false, fHeld=false;
guint watchTimer=0;
bool full=false,saver=false,watch=false,smoke=false,failed=false,ac=false,locked=false;
sf::SettingsPreview preview;
GtkWindow *previewSettings=nullptr;
unsigned minutes=0,inhibit=0,draws=0;
double elapsed=0,prev=0,idle=0;
double now(){return g_get_monotonic_time()/1.e6;}
void toggle();
void dismiss();
void beginPreview(GtkWindow *settings,sf::Preferences choice);
void quit(){sf::systemAudio.stop();g_application_quit(G_APPLICATION(app));}
bool externalPower(){
    std::error_code ec;
    bool battery=false;
    for(auto &p:std::filesystem::directory_iterator("/sys/class/power_supply",ec)){
        std::string kind,status;
        std::ifstream(p.path()/"type")>>kind;
        if(kind=="Battery") battery=true;
        if(kind!="Battery" && (std::ifstream(p.path()/"online")>>status) && status=="1") return true;
    }
    return !ec && !battery;
}
void power(bool active){
    bool want=sf::stayAwake(full,active,ac) && !saver && !smoke && !preview.active();
    if(want && !inhibit) inhibit=gtk_application_inhibit(app,panels.front()->window,
        GtkApplicationInhibitFlags(GTK_APPLICATION_INHIBIT_IDLE|GTK_APPLICATION_INHIBIT_SUSPEND),"Glimlow fullscreen on external power");
    if(!want && inhibit) {gtk_application_uninhibit(app,inhibit);inhibit=0;}
}
void select(sf::Art art) {
    for(auto &p:panels) p->journey.select(elapsed,p->index,art);
}
gboolean draw(GtkGLArea *area,GdkGLContext*,gpointer data){
    auto &p=*(Surface*)data;
    int w=gtk_widget_get_width(GTK_WIDGET(area)),h=gtk_widget_get_height(GTK_WIDGET(area));
    if(w<1 || h<1) return TRUE;
    auto f=p.journey.appearance.render(elapsed,p.index,float(w)/h,sf::idleLight(full,now(),idle));
    p.journey.prepare(f,elapsed,p.index);
    f.sound=sf::systemAudio.sample();
    if(!full) f.ui={float(w),float(h),p.hover?1.f:0.f,1};
    int scale=gtk_widget_get_scale_factor(GTK_WIDGET(area));
    try {
        if(capture){
            for(int i=0;i<sf::count;i++){
                auto frame=sf::frame(40,0,16.f/9);
                sf::Weights weights{};weights[i]=1;sf::setWeights(frame,weights);
                p.gl.draw(192,108,frame);
                glBindFramebuffer(GL_READ_FRAMEBUFFER,p.gl.framebuffer);
                std::vector<char> rgba(192*108*4);
                glReadPixels(0,0,192,108,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
                std::ofstream out("style"+std::to_string(i+1)+".rgba",std::ios::binary);
                for(int row=107;row>=0;row--)out.write(rgba.data()+row*192*4,192*4);
                glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
            }
            quit();return TRUE;
        }
        p.gl.draw(w*scale,h*scale,f);draws++;
        if(smoke && glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL validation error");
    } catch(const std::exception& e) {
        g_printerr("Glimlow: %s\n",e.what()); failed=true;quit();
    }
    return TRUE;
}
gboolean key(GtkEventControllerKey*,guint code,guint,GdkModifierType mods,gpointer){
    idle=now();
    if(saver){dismiss();return TRUE;}
    if(preview.active()) {
        if(code==GDK_KEY_Escape) dismiss();
        return TRUE;
    }
    if(mods&(GDK_CONTROL_MASK|GDK_ALT_MASK|GDK_SUPER_MASK)) return FALSE;
    code=gdk_keyval_to_lower(code);
    if(code==GDK_KEY_F11 || (code==GDK_KEY_Escape && full) || (code==GDK_KEY_Return && !full)) toggle();
    else if(code==GDK_KEY_f) {
        if(!fHeld) select(panels.front()->journey.next(elapsed));
        fHeld=true;
    }
    else if(code==GDK_KEY_c){
        if(full)toggle();
        showSettings(panels.front()->window,panels.front()->journey.target,[](sf::Preferences prefs,sf::Setting setting){
            if(setting==sf::Setting::Audio) {
                if(!saver && !watch && !locked) sf::systemAudio.select(prefs.audio);
                return;
            }
            for(auto &p:panels) p->journey.apply(elapsed,p->index,prefs,setting);
        },beginPreview);
    }
    else if(sf::presetKey(code)) select(sf::choiceForKey(code));
    else return FALSE;
    return TRUE;
}
bool button(Surface *p,double x,double y){
    return !full && fabs(gtk_widget_get_width(GTK_WIDGET(p->area))-34-x)<=21 && fabs(34-y)<=21;
}
void pressed(GtkGestureClick *gesture,int,double x,double y,gpointer data){
    idle=now();
    if(saver || preview.active()){dismiss();return;}
    auto p=(Surface*)data;
    if(button(p,x,y)){toggle();return;}
    if(!full){
        auto controller=GTK_EVENT_CONTROLLER(gesture);
        auto event=gtk_event_controller_get_current_event(controller);
        double sx,sy;gdk_event_get_position(event,&sx,&sy);
        auto surface=gtk_native_get_surface(GTK_NATIVE(p->window));
        gdk_toplevel_begin_move(GDK_TOPLEVEL(surface),gdk_event_get_device(event),1,sx,sy,gdk_event_get_time(event));
    }
}
void motion(GtkEventControllerMotion*,double x,double y,gpointer data){
    auto p=(Surface*)data;p->hover=button(p,x,y);
    static double lastX=-1,lastY=-1;
    if(fabs(x-lastX)>4 || fabs(y-lastY)>4){
        if(saver && (full && now()-idle>.6)) {dismiss();return;}
        lastX=x;lastY=y;
        if(!saver)idle=now();
    }
}
void create(){
    auto &p=panels.emplace_back(std::make_unique<Surface>());
    p->index=panels.size()-1;
    p->window=GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(p->window,"Glimlow");gtk_window_set_default_size(p->window,960,540);
    p->area=GTK_GL_AREA(gtk_gl_area_new());
    gtk_gl_area_set_required_version(p->area,3,3);gtk_gl_area_set_use_es(p->area,FALSE);
    gtk_gl_area_set_auto_render(p->area,FALSE);
    gtk_widget_set_size_request(GTK_WIDGET(p->area),320,200);
    gtk_window_set_child(p->window,GTK_WIDGET(p->area));
    g_signal_connect(p->area,"render",G_CALLBACK(draw),p.get());
    g_signal_connect(p->area,"unrealize",G_CALLBACK(+[](GtkGLArea *area,gpointer data){
        gtk_gl_area_make_current(area);
        if(!gtk_gl_area_get_error(area)) ((Surface*)data)->gl.release();
    }),p.get());
    g_signal_connect(p->window,"close-request",G_CALLBACK(+[](GtkWindow*,gpointer)->gboolean{dismiss();return TRUE;}),nullptr);
    auto keys=gtk_event_controller_key_new();g_signal_connect(keys,"key-pressed",G_CALLBACK(key),p.get());
    g_signal_connect(keys,"key-released",G_CALLBACK(+[](GtkEventControllerKey*,guint code,guint,GdkModifierType,gpointer){
        if(gdk_keyval_to_lower(code)==GDK_KEY_f) fHeld=false;
    }),nullptr);
    g_signal_connect(p->window,"notify::is-active",G_CALLBACK(+[](GtkWindow*,GParamSpec*,gpointer){fHeld=false;}),nullptr);
    gtk_widget_add_controller(GTK_WIDGET(p->window),keys);
    auto click=gtk_gesture_click_new();gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click),0);
    g_signal_connect(click,"pressed",G_CALLBACK(pressed),p.get());
    gtk_widget_add_controller(GTK_WIDGET(p->area),GTK_EVENT_CONTROLLER(click));
    auto move=gtk_event_controller_motion_new();
    g_signal_connect(move,"motion",G_CALLBACK(motion),p.get());gtk_widget_add_controller(GTK_WIDGET(p->area),move);
}
void layout(){
    while(panels.size()>1){gtk_window_destroy(panels.back()->window);panels.pop_back();}
    // A running idle monitor must pick up a new preference on its next idle event.
    if(panels.empty()) {
        create();
        panels.front()->journey=glimlow::startSession(elapsed);
    }
    auto monitors=gdk_display_get_monitors(gdk_display_get_default());
    if(full) {
        for(guint i=0;i<g_list_model_get_n_items(monitors);i++) {
            if(i){
                create();
                panels.back()->journey=panels.front()->journey;
                panels.back()->journey.started=-sf::duration;
            }
            auto monitor=GDK_MONITOR(g_list_model_get_item(monitors,i));
            auto &p=panels[i];
            gtk_window_fullscreen_on_monitor(p->window,monitor);g_object_unref(monitor);
            gtk_widget_set_cursor_from_name(GTK_WIDGET(p->area),"none");
            gtk_window_present(p->window);
        }
    }else{
        gtk_widget_set_cursor(GTK_WIDGET(panels.front()->area),nullptr);
        gtk_window_unfullscreen(panels.front()->window);gtk_window_present(panels.front()->window);
    }
}
void toggle(){full=!full;idle=now();layout();}
void beginPreview(GtkWindow *settings,sf::Preferences choice){
    if(preview.active() || full || locked) return;
    preview.begin(panels.front()->journey,elapsed,choice);
    previewSettings=settings;
    gtk_widget_set_visible(GTK_WIDGET(settings),FALSE);
    toggle();
}
void dismiss(){
    power(false);
    if(preview.active()){
        preview.end(panels.front()->journey,elapsed);
        toggle();
        gtk_window_present(previewSettings);
        previewSettings=nullptr;
        return;
    }
    if(!watch){quit();return;}
    if(watchTimer){g_source_remove(watchTimer);watchTimer=0;}
    while(!panels.empty()){gtk_window_destroy(panels.back()->window);panels.pop_back();}
    full=false;
}
gboolean tick(gpointer){
    double t=now(),dt=std::clamp(t-prev,0.,.1); prev=t;
    if(panels.empty())return G_SOURCE_CONTINUE;
    bool active=false;
    for(auto& p:panels){
        auto native=gtk_native_get_surface(GTK_NATIVE(p->window));
        if(locked || !native || (gdk_toplevel_get_state(GDK_TOPLEVEL(native))&GDK_TOPLEVEL_STATE_MINIMIZED))continue;
        if(auto error=gtk_gl_area_get_error(p->area)){g_printerr("%s\n",error->message);failed=true;quit();return G_SOURCE_REMOVE;}
        active=true;gtk_gl_area_queue_render(p->area);
    }
    if(active)elapsed+=dt;
    else sf::systemAudio.stop();
    power(active);
    return G_SOURCE_CONTINUE;
}
void activate(GtkApplication*,gpointer){
    if(!panels.empty()){gtk_window_present(panels.front()->window);return;}
    ac=externalPower();prev=idle=now();
    auto bus=g_application_get_dbus_connection(G_APPLICATION(app));
    if(bus) g_dbus_connection_signal_subscribe(bus,nullptr,"org.freedesktop.ScreenSaver","ActiveChanged",nullptr,nullptr,G_DBUS_SIGNAL_FLAGS_NONE,
        [](GDBusConnection*,const gchar*,const gchar*,const gchar*,const gchar*,GVariant *params,gpointer){
            if(!g_variant_is_of_type(params,G_VARIANT_TYPE("(b)")))return;
            gboolean on;g_variant_get(params,"(b)",&on);locked=on;
            if(locked){sf::systemAudio.stop();power(false);if(watch)dismiss();}
        },nullptr,nullptr);
    if(watch){
        g_application_hold(G_APPLICATION(app));
        if(!watchIdle(minutes*60,[](bool inactive){
            if(watchTimer){g_source_remove(watchTimer);watchTimer=0;}
            if(inactive && !locked){full=true;prev=idle=now();layout();watchTimer=g_timeout_add(33,tick,nullptr);}
            else dismiss();
        })){failed=true;quit();return;}
    } else {full=saver;layout();}
    g_signal_connect(gdk_display_get_monitors(gdk_display_get_default()),"items-changed",
        G_CALLBACK(+[](GListModel*,guint,guint,guint,gpointer){if(full)layout();}),nullptr);
    g_timeout_add_seconds(2,[](gpointer)->gboolean{ac=externalPower();return G_SOURCE_CONTINUE;},nullptr);
    if(!watch) g_timeout_add(33,tick,nullptr);
    if(smoke) g_timeout_add(300,[](gpointer)->gboolean{
        static int step=-3;
        static GtkWindow *settings=nullptr;
        if(step<0) {
            if(!settings) settings=showSettings(panels.front()->window,sf::Art::Evolve,nullptr,beginPreview);
            else {
                if(!full || !preview.active() || panels.front()->journey.target!=sf::Art::Tide) failed=true;
                if(step==-2) key(nullptr,GDK_KEY_Escape,0,GdkModifierType(0),nullptr);
                else pressed(nullptr,1,30,20,panels.front().get());
                if(full || preview.active() || !gtk_widget_get_visible(GTK_WIDGET(settings))) failed=true;
            }
            if(++step<0) beginPreview(settings,{sf::Art::Tide,5,75});
            else gtk_window_destroy(settings);
            return G_SOURCE_CONTINUE;
        }
        if(step==0 || step==sf::count)toggle();
        select(panels.front()->journey.next(elapsed));
        if(++step==sf::count+2){g_print("Glimlow smoke: %u frames\n",draws);failed=failed || draws<2;quit();return G_SOURCE_REMOVE;}
        return G_SOURCE_CONTINUE;
    },nullptr);
}
}
int main(int argc,char **argv){
    std::string arg=argc>1?argv[1]:"";
    if(arg=="--version"){puts(GLIMLOW_VERSION);return 0;}
    if(arg=="--root" || arg=="-root")return xscreen(getenv("XSCREENSAVER_WINDOW"));
    if(arg=="--window-id" && argc==3)return xscreen(argv[2]);
    capture=arg=="--check-art";
    smoke=arg=="--smoke-test";watch=arg=="--idle-watch" && argc==3;saver=arg=="--saver" || watch;
    if(watch){minutes=atoi(argv[2]);if(minutes<1 || minutes>180)return 2;}
    app=gtk_application_new(watch?"com.realemmetts.glimlow.Idle":"com.realemmetts.glimlow",
        watch?GApplicationFlags(G_APPLICATION_ALLOW_REPLACEMENT|G_APPLICATION_REPLACE):G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app,"activate",G_CALLBACK(activate),nullptr);
    int result=g_application_run(G_APPLICATION(app),1,argv);
    power(false);g_object_unref(app);
    return failed?1:result;
}
