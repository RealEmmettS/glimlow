#include "activation.h"
#include "update_progress.h"
#include "preferred_style.h"
#include "system_audio.h"
#include <filesystem>
#include <cassert>
#include <cstring>

// Drive the real window with an in-memory autostart entry. No system changes.
static int saved=0,writes=0,updates=0,changes=0;
static sf::Setting last=sf::Setting::Style;
static std::shared_ptr<sf::AudioFeed> feed;
std::unique_ptr<sf::AudioStream> sf::captureOutput(std::shared_ptr<sf::AudioFeed> source){
    feed=source;
    return std::make_unique<sf::AudioStream>();
}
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
static GtkWidget *control(GtkWidget *w,GType type,const char *name=nullptr) {
    if(g_type_is_a(G_OBJECT_TYPE(w),type) && (!name || !g_strcmp0(name,gtk_widget_get_name(w)))) return w;
    for(auto c=gtk_widget_get_first_child(w);c;c=gtk_widget_get_next_sibling(c))
        if(auto found=control(c,type,name)) return found;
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
    g_printerr("%s settings preview %d x %d\n",file,w,h);
    assert(w>350 && w<=560 && h>=280 && h<=810);
    gdk_paintable_snapshot(paintable,GDK_SNAPSHOT(snapshot),w,h);
    auto node=gtk_snapshot_free_to_node(snapshot);
    assert(node);
    auto renderer=gtk_native_get_renderer(GTK_NATIVE(window));
    auto texture=gsk_renderer_render_texture(renderer,node,nullptr);
    assert(texture && gdk_texture_save_to_png(texture,file));
    g_object_unref(texture);gsk_render_node_unref(node);g_object_unref(paintable);
}
int main(){
    char *test=g_dir_make_tmp("glimlow-test-XXXXXX",nullptr);
    assert(test && g_setenv("XDG_CONFIG_HOME",test,TRUE));
    gtk_init();
    assert(glimlow::styleFolder()==std::string(test)+"/glimlow");
    static sf::Art playing=sf::Art::Evolve;
    auto owner=GTK_WINDOW(gtk_window_new());
    // Production opens Settings from an existing window on the target display.
    gtk_window_present(owner);
    settle();
    GdkRectangle screen{};
    auto monitor=gdk_display_get_monitor_at_surface(gtk_widget_get_display(GTK_WIDGET(owner)),
        gtk_native_get_surface(GTK_NATIVE(owner)));
    assert(monitor);
    gdk_monitor_get_geometry(monitor,&screen);
    auto apply=+[](sf::Preferences p,sf::Setting setting){
        ++changes; last=setting;
        if(setting==sf::Setting::Style) playing=p.style;
        if(setting==sf::Setting::Audio) sf::systemAudio.select(p.audio);
        else assert(p.audio==sf::AudioMode::Off);
    };
    static sf::Preferences previewed;
    static int previews=0;
    auto window=showSettings(owner,playing,apply,[](GtkWindow*,sf::Preferences choice){
        ++previews;
        previewed=choice;
    });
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
    assert(bounds("Preview")==bounds("Check for Updates…"));
    assert(bounds("Activate Glimlow")<bounds("Configure Timer…"));
    UpdateProgress progress;
    auto updateButton=find(body,"Check for Updates…");
    auto scroller=GTK_SCROLLED_WINDOW(control(body,GTK_TYPE_SCROLLED_WINDOW));
    assert(scroller);
    auto scroll=gtk_scrolled_window_get_vadjustment(scroller);
    int fullHeight=gtk_widget_get_height(body);
    progress.show(updateButton);
    progress.transfer.received=1250000;
    settle();
    auto bar=GTK_PROGRESS_BAR(progress.bar);
    assert(!g_strcmp0(gtk_label_get_text(GTK_LABEL(progress.status)),"1.25 MB downloaded"));
    progress.transfer.total=5000000;
    settle();
    assert(gtk_progress_bar_get_fraction(bar)==.25);
    progress.transfer.received=3250000;
    settle();
    assert(gtk_progress_bar_get_fraction(bar)==.65);
    assert(!g_strcmp0(gtk_label_get_text(GTK_LABEL(progress.status)),"65%   3.25 MB of 5.00 MB"));
    assert(!gtk_widget_get_visible(updateButton) && !find(body,"Preview"));
    assert(gtk_widget_get_height(body)==fullHeight);
    g_printerr("Screen %d, window %d, settings content %.0f, viewport %.0f\n",screen.height,
        fullHeight,gtk_adjustment_get_upper(scroll),gtk_adjustment_get_page_size(scroll));
    if(screen.height>=920) {
        assert(gtk_adjustment_get_upper(scroll)<=gtk_adjustment_get_page_size(scroll)+1);
    } else {
        assert(fullHeight<=screen.height-80);
        assert(gtk_adjustment_get_upper(scroll)>gtk_adjustment_get_page_size(scroll));
    }
    assert(bounds("Color Preferences")-bounds("Bloom")>=36);
    assert(bounds("Screen Saver")-bounds("System audio")>=54);
    capture(window,"linux-download.png");
    // On shorter desktops the body scrolls independently of the update controls.
    float cancelTop=bounds("Cancel");
    gtk_window_set_default_size(window,548,480);
    settle();
    assert(gtk_adjustment_get_upper(scroll)>gtk_adjustment_get_page_size(scroll));
    gtk_adjustment_set_value(scroll,gtk_adjustment_get_upper(scroll));
    settle();
    assert(gtk_adjustment_get_value(scroll)>0 && bounds("Cancel")==cancelTop);
    assert(bounds("Autostart")<gtk_widget_get_height(body)-24);
    capture(window,"linux-short.png");
    click("Cancel");
    assert(progress.transfer.cancelled);
    progress.close();
    gtk_adjustment_set_value(scroll,0);
    gtk_window_set_default_size(window,548,fullHeight);
    gtk_widget_set_sensitive(updateButton,TRUE);
    gtk_button_set_label(GTK_BUTTON(updateButton),"Check for Updates…");
    settle();
    assert(!control(body,GTK_TYPE_PROGRESS_BAR) && gtk_widget_get_visible(updateButton));
    auto order=GTK_DROP_DOWN(control(body,GTK_TYPE_DROP_DOWN,"order"));
    auto audio=GTK_DROP_DOWN(control(body,GTK_TYPE_DROP_DOWN,"audio"));
    auto gallery=control(body,GTK_TYPE_BOX,"presets");
    assert(gallery);
    auto controllers=gtk_widget_observe_controllers(gallery);
    bool tested=false;
    for(guint i=0;i<g_list_model_get_n_items(controllers);++i) {
        auto controller=g_list_model_get_item(controllers,i);
        if(GTK_IS_EVENT_CONTROLLER_SCROLL(controller)) {
            auto swipe=[&](double dx,double dy) {
                gboolean handled=FALSE;
                g_signal_emit_by_name(controller,"scroll",dx,dy,&handled);
                return handled;
            };
            g_signal_emit_by_name(controller,"scroll-begin");
            assert(!swipe(1,50) && find(body,"Silk"));
            g_signal_emit_by_name(controller,"scroll-end");
            g_signal_emit_by_name(controller,"scroll-begin");
            assert(swipe(50,0) && swipe(50,0) && find(body,"Aurora") && !find(body,"Silk"));
            g_signal_emit_by_name(controller,"scroll-end");
            g_signal_emit_by_name(controller,"scroll-begin");
            assert(swipe(-50,0) && find(body,"Silk"));
            g_signal_emit_by_name(controller,"scroll-end");
            tested=true;
        }
        g_object_unref(controller);
    }
    g_object_unref(controllers);
    assert(tested);
    assert(!changes && !feed && !std::filesystem::exists(glimlow::styleFolder()+"/playback"));
    assert(gtk_drop_down_get_selected(order)==0 && gtk_drop_down_get_selected(audio)==0);
    auto pick=[&](sf::Art style){
        auto child=find(body,sf::styleName(style).data());
        assert(child);
        auto button=gtk_widget_get_ancestor(child,GTK_TYPE_TOGGLE_BUTTON);
        assert(button);
        g_signal_emit_by_name(button,"clicked");
        assert(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)));
        assert(glimlow::favorite().style==style && playing==style && !writes);
    };
    for(int i=1;i<=sf::count;i++) {
        if(i>1 && (i-1)%6==0) click("›");
        pick(sf::styleAt(i));
    }
    assert(find(body,"Chime") && !find(body,"Silk"));
    gtk_drop_down_set_selected(order,1);
    assert(last==sf::Setting::Rotation && glimlow::favorite().shuffle && playing==sf::Art::Chime);
    click("Edit rotation");
    for(int i=0;i<sf::count-1;i++) {
        if(i%6==0) click("›");
        auto label=find(body,sf::names[i].data());
        auto tile=gtk_widget_get_ancestor(label,GTK_TYPE_TOGGLE_BUTTON);
        assert(tile && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tile)));
        g_signal_emit_by_name(tile,"clicked");
        assert(last==sf::Setting::Rotation && glimlow::favorite().enabled==(sf::allStyles<<(i+1)&sf::allStyles));
    }
    assert(!gtk_widget_get_sensitive(gtk_widget_get_ancestor(find(body,"Chime"),GTK_TYPE_TOGGLE_BUTTON)));
    click("Preview");
    assert(previews==1 && previewed.style==sf::Art::Evolve && previewed.shuffle && previewed.enabled==(1u<<14));
    assert(playing==sf::Art::Chime && glimlow::favorite().style==playing && find(body,"Done"));
    click("Include all");
    assert(glimlow::favorite().enabled==sf::allStyles && glimlow::favorite().shuffle);
    g_signal_emit_by_name(gtk_widget_get_ancestor(find(body,"Chime"),GTK_TYPE_TOGGLE_BUTTON),"clicked");
    click("‹");
    click("Done");
    assert(find(body,"Chime") && playing==sf::Art::Chime && glimlow::favorite().style==playing);
    auto before=glimlow::favorite();
    gtk_drop_down_set_selected(order,0);
    assert(!glimlow::favorite().shuffle && glimlow::favorite().enabled==before.enabled);
    gtk_drop_down_set_selected(order,1);
    assert(glimlow::favorite()==before);
    assert(before.enabled==(sf::allStyles^(1u<<int(sf::Art::Chime))));
    gtk_drop_down_set_selected(audio,1);
    assert(last==sf::Setting::Audio && sf::systemAudio.starting() && glimlow::favorite()==before);
    feed->state=sf::AudioState::Unavailable;
    settle();settle();settle();
    assert(find(body,"Denied or unavailable"));
    gtk_drop_down_set_selected(audio,2);
    assert(sf::systemAudio.selected()==sf::AudioMode::Visualizer && glimlow::favorite()==before);
    auto other=showSettings(owner,playing,apply);
    assert(find(GTK_WIDGET(other),"Chime") && !find(GTK_WIDGET(other),"Silk"));
    assert(gtk_drop_down_get_selected(GTK_DROP_DOWN(control(GTK_WIDGET(other),GTK_TYPE_DROP_DOWN,"audio")))==2);
    gtk_window_destroy(other);
    auto standalone=showSettings(owner,playing,nullptr);
    assert(!gtk_widget_get_sensitive(control(GTK_WIDGET(standalone),GTK_TYPE_DROP_DOWN,"audio")));
    gtk_window_destroy(standalone);
    gtk_drop_down_set_selected(audio,0);
    assert(sf::systemAudio.selected()==sf::AudioMode::Off && glimlow::favorite()==before);
    click("›");
    pick(sf::Art::Evolve);pick(sf::Art::Prism);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(control(body,GTK_TYPE_DROP_DOWN,"palette")),5);
    auto slider=GTK_RANGE(control(body,GTK_TYPE_SCALE));
    assert(gtk_adjustment_get_step_increment(gtk_range_get_adjustment(slider))==5);
    gtk_range_set_value(slider,72);
    assert(gtk_range_get_value(slider)==70 && glimlow::favorite().chaos==70);
    gtk_range_set_value(slider,73);
    assert(gtk_range_get_value(slider)==75);
    auto prefs=glimlow::favorite();
    assert(prefs.shuffle && prefs.enabled==before.enabled);
    assert(prefs.color==5 && prefs.chaos==75 && prefs.style==sf::Art::Prism && !writes);
    click("Preview");
    assert(previews==2 && previewed==prefs && !writes && !updates);
    settle();
    assert(bounds("Silk")<bounds("Bloom") && bounds("Bloom")<bounds("Activate Glimlow"));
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
    // The monitor outlives its windows. The next session starts at the
    // first included style and reloads preferences changed between sessions.
    assert(glimlow::saveFavorite({}));
    double elapsed=0;
    auto first=glimlow::startSession(elapsed);
    elapsed=600;
    assert(first.weights(elapsed,0)[1]==1);
    assert(glimlow::saveFavorite({sf::Art::Evolve,5,75,false,12u}));
    auto second=glimlow::startSession(elapsed);
    assert(elapsed==0 && second.weights(elapsed,0)[2]==1);
    assert(second.appearance.level(elapsed)==.5 && second.appearance.palette(elapsed).y==1);
    std::filesystem::remove_all(test);g_free(test);
    g_print("PASS: Settings, timer, activation, updates and autostart removal\n");
}
