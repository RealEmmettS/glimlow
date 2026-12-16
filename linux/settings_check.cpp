#include "activation.h"
#include <cassert>
#include <cstring>

// Drive the real window with an in-memory autostart entry. No system changes.
static int saved=0,writes=0,updates=0;
int saverDelay(){return saved;}
bool changeSaver(GtkWindow *,int n){saved=n;++writes;return true;}
void checkUpdates(GtkWidget*,gpointer){++updates;}

static GtkWidget *find(GtkWidget *w,const char *text){
    if(!gtk_widget_get_visible(w))return nullptr;
    if(!text && GTK_IS_SPIN_BUTTON(w))return w;
    if(text && GTK_IS_BUTTON(w) && !g_strcmp0(text,gtk_button_get_label(GTK_BUTTON(w))))return w;
    if(text && GTK_IS_LABEL(w) && !g_strcmp0(text,gtk_label_get_text(GTK_LABEL(w))))return w;
    for(auto child=gtk_widget_get_first_child(w);child;child=gtk_widget_get_next_sibling(child))
        if(auto found=find(child,text))return found;
    return nullptr;
}
static void settle(){
    for(int n=0;n<25;++n){
        while(g_main_context_iteration(nullptr,FALSE)){}
        g_usleep(10000);
    }
}
static void capture(GtkWindow *window,const char *file){
    auto root=GTK_WIDGET(window);
    auto paintable=gtk_widget_paintable_new(root);
    auto snapshot=gtk_snapshot_new();
    int w=gtk_widget_get_width(root),h=gtk_widget_get_height(root);
    assert(w>350 && w<=560 && h>=240 && h<430);
    gdk_paintable_snapshot(paintable,GDK_SNAPSHOT(snapshot),w,h);
    auto node=gtk_snapshot_free_to_node(snapshot);
    assert(node);
    auto renderer=gtk_native_get_renderer(GTK_NATIVE(window));
    auto texture=gsk_renderer_render_texture(renderer,node,nullptr);
    assert(texture && gdk_texture_save_to_png(texture,file));
    g_object_unref(texture);gsk_render_node_unref(node);g_object_unref(paintable);
}
int main(){
    gtk_init();
    auto owner=GTK_WINDOW(gtk_window_new());
    auto window=showSettings(owner);
    auto body=GTK_WIDGET(window);
    auto click=[&](const char *text){
        auto button=find(body,text);
        assert(button && GTK_IS_BUTTON(button));
        g_signal_emit_by_name(button,"clicked");
    };
    auto bounds=[&](const char *text){
        auto child=find(body,text);
        graphene_rect_t r{};
        assert(child && gtk_widget_compute_bounds(child,body,&r));
        assert(r.origin.x>=0 && r.origin.x+r.size.width<=gtk_widget_get_width(body));
        return r.origin.y;
    };
    settle();
    assert(!saved && !writes && !find(body,"Disable Autostart") && find(body,"10 minutes"));
    assert(bounds("Check for Updates…")<bounds("Activate Glimlow"));
    assert(bounds("Activate Glimlow")<bounds("Configure Timer…"));
    capture(window,"linux-activate.png");
    click("Check for Updates…");assert(updates==1);
    click("Configure Timer…");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(find(body,nullptr)),5);
    click("Done");assert(writes==0 && find(body,"5 minutes"));
    click("Activate Glimlow");settle();
    assert(writes==1 && saved==5 && !find(body,"Activate Glimlow"));
    assert(bounds("Active")<bounds("Configure Timer…") && bounds("Configure Timer…")<bounds("Disable Autostart"));
    capture(window,"linux-active.png");
    click("Configure Timer…");settle();
    capture(window,"linux-timer.png");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(find(body,nullptr)),1);
    click("Save Timer");assert(writes==2 && saved==1 && find(body,"1 minute"));
    click("Disable Autostart");assert(writes==3 && !saved && find(body,"Activate Glimlow"));
    gtk_window_destroy(window);gtk_window_destroy(owner);
    g_print("PASS: Settings, timer, activation, updates and autostart removal\n");
}
