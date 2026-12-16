#include "activation.h"
#include "idle.h"
#include <gdk/wayland/gdkwayland.h>
#include <gdk/x11/gdkx.h>
#include <X11/extensions/scrnsaver.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
namespace fs=std::filesystem;
namespace {
wl_seat *seat;
ext_idle_notifier_v1 *notifier;
void (*activity)(bool);
void global(void*,wl_registry *r,uint32_t id,const char *type,uint32_t) {
    if(!strcmp(type,"wl_seat") && !seat) seat=(wl_seat*)wl_registry_bind(r,id,&wl_seat_interface,1);
    if(!strcmp(type,"ext_idle_notifier_v1")) notifier=(ext_idle_notifier_v1*)wl_registry_bind(r,id,&ext_idle_notifier_v1_interface,1);
}
const wl_registry_listener registryEvents={global,[](void*,wl_registry*,uint32_t){}};
const ext_idle_notification_v1_listener events={
    [](void*,ext_idle_notification_v1*){activity(true);},
    [](void*,ext_idle_notification_v1*){activity(false);}
};
fs::path entry(){return fs::path(g_get_user_config_dir())/"autostart/glimlow-idle.desktop";}
std::string exe(){
    if(const char *image=getenv("APPIMAGE")) return image;
    return fs::read_symlink("/proc/self/exe").string();
}
guint64 idleMs(){
    auto display=gdk_display_get_default();
    if(GDK_IS_X11_DISPLAY(display)){
        auto d=gdk_x11_display_get_xdisplay(display);
        XScreenSaverInfo info{};
        return XScreenSaverQueryInfo(d,DefaultRootWindow(d),&info)?info.idle:G_MAXUINT64;
    }
    auto bus=g_bus_get_sync(G_BUS_TYPE_SESSION,nullptr,nullptr);
    if(!bus) return G_MAXUINT64;
    auto reply=g_dbus_connection_call_sync(bus,"org.gnome.Mutter.IdleMonitor","/org/gnome/Mutter/IdleMonitor/Core",
        "org.gnome.Mutter.IdleMonitor","GetIdletime",nullptr,G_VARIANT_TYPE("(t)"),G_DBUS_CALL_FLAGS_NONE,500,nullptr,nullptr);
    g_object_unref(bus);
    if(!reply)return G_MAXUINT64;
    guint64 value=0;g_variant_get(reply,"(t)",&value);g_variant_unref(reply);return value;
}
bool hasWayland(){
    GdkDisplay *d=gdk_display_get_default();
    if(!GDK_IS_WAYLAND_DISPLAY(d)) return false;
    if(!seat || !notifier){
        auto native=gdk_wayland_display_get_wl_display(d);
        auto registry=wl_display_get_registry(native);
        wl_registry_add_listener(registry,&registryEvents,nullptr);
        wl_display_roundtrip(native);wl_registry_destroy(registry);
    }
    return seat && notifier;
}
std::string desktop(int minutes) {
    std::string path=exe(),escaped;
    for(char c:path){
        if(c=='%' ) escaped+='%';
        if(c=='"' || c=='$' || c=='`' || c=='\\') escaped+="\\\\";
        escaped+=c;
    }
    return "[Desktop Entry]\nType=Application\nName=Glimlow automatic screen saver\nExec=\""+escaped+
        "\" --idle-watch "+std::to_string(minutes)+"\nX-Glimlow-Idle=true\n";
}
std::string readEntry(){
    std::ifstream f(entry());
    return std::string(std::istreambuf_iterator<char>(f),{});
}
void change(GtkDialog *d,int response,gpointer data){
    if(response!=1 && response!=2){gtk_window_destroy(GTK_WINDOW(d));return;}
    auto minutes=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data));
    std::string error;
    std::error_code ec;
    if(fs::exists(entry()) && !saverInstalled()) error="An unrelated autostart file exists. No change made.";
    else if(response==2) fs::remove(entry(),ec);
    else if(!hasWayland() && idleMs()==G_MAXUINT64) error="This desktop does not expose idle events. Use its screen saver preferences with glimlow --saver.";
    else {
        fs::create_directories(entry().parent_path(),ec);
        auto contents=desktop(minutes);
        if(!ec && !g_file_set_contents(entry().c_str(),contents.c_str(),contents.size(),nullptr)) error="Cannot save autostart settings.";
        if(error.empty() && !ec){
            auto path=exe(),delay=std::to_string(minutes);
            const char *args[]={path.c_str(),"--idle-watch",delay.c_str(),nullptr};
            if(!g_spawn_async(nullptr,(gchar**)args,nullptr,G_SPAWN_DEFAULT,nullptr,nullptr,nullptr,nullptr))
                error="Saved for your next sign-in. Could not start the idle monitor.";
        }
    }
    if(ec)error=ec.message();
    if(!error.empty()) {
        auto msg=gtk_message_dialog_new(GTK_WINDOW(d),GTK_DIALOG_MODAL,GTK_MESSAGE_WARNING,GTK_BUTTONS_CLOSE,"%s",error.c_str());
        g_signal_connect_swapped(msg,"response",G_CALLBACK(gtk_window_destroy),msg);
        gtk_window_present(GTK_WINDOW(msg));return;
    }
    gtk_window_destroy(GTK_WINDOW(d));
}
}
bool saverInstalled(){return readEntry().find("\nX-Glimlow-Idle=true\n")!=std::string::npos;}
bool watchIdle(unsigned seconds,void (*changed)(bool)){
    activity=changed;
    static unsigned delay=seconds*1000;
    if(desktop(seconds/60)!=readEntry()){
        g_printerr("Glimlow idle monitor: missing or changed autostart entry.\n");
        return false;
    }
    g_timeout_add_seconds(1,[](gpointer)->gboolean{
        if(readEntry()!=desktop(delay/60000)) exit(0);
        return G_SOURCE_CONTINUE;
    },nullptr);
    if(hasWayland()){
        auto n=ext_idle_notifier_v1_get_idle_notification(notifier,delay,seat);
        ext_idle_notification_v1_add_listener(n,&events,nullptr);
        return true;
    }
    if(idleMs()==G_MAXUINT64){
        g_printerr("Glimlow idle monitor: this session does not provide idle events.\n");
        return false;
    }
    g_timeout_add(500,[](gpointer)->gboolean{
        static bool active=false;
        auto ms=idleMs();
        bool now=ms!=G_MAXUINT64 && ms>=delay;
        if(active!=now){active=now;activity(now);}
        return G_SOURCE_CONTINUE;
    },nullptr);
    return true;
}
void checkUpdates(GtkWidget*,gpointer);
void showSettings(GtkWindow *parent){
    bool enabled=saverInstalled();
    GtkWidget *dlg=gtk_dialog_new_with_buttons("Glimlow " GLIMLOW_VERSION " Settings",parent,GTK_DIALOG_MODAL,
        "Cancel",GTK_RESPONSE_CANCEL,"Disable Autostart",2,enabled?"Save Timer":"Activate Glimlow",1,nullptr);
    gtk_dialog_set_response_sensitive(GTK_DIALOG(dlg),2,enabled);
    auto box=GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg)));
    for(auto f:{gtk_widget_set_margin_top,gtk_widget_set_margin_bottom,gtk_widget_set_margin_start,gtk_widget_set_margin_end})f(GTK_WIDGET(box),20);
    gtk_box_set_spacing(box,12);
    auto label=gtk_label_new(enabled?"Glimlow starts automatically when you’re idle.":"Activate Glimlow to start it automatically when you’re idle.");
    gtk_box_append(box,label);
    gtk_box_append(box,gtk_label_new("Minutes of inactivity before Glimlow starts"));
    auto spin=gtk_spin_button_new_with_range(1,180,1);
    auto config=readEntry();auto split=config.find("--idle-watch ");
    int delay=split==std::string::npos?10:atoi(config.c_str()+split+13);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin),delay);gtk_box_append(box,spin);
    gtk_box_append(box,gtk_label_new("Your desktop still controls locking and display sleep.\nDisabling autostart keeps Glimlow installed."));
    auto update=gtk_button_new_with_label("Check for Updates");
    g_signal_connect(update,"clicked",G_CALLBACK(checkUpdates),dlg);
    gtk_box_append(box,update);
    g_signal_connect(dlg,"response",G_CALLBACK(change),spin);
    gtk_window_present(GTK_WINDOW(dlg));
}
