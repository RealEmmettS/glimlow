#include "activation.h"
#include "preferred_style.h"
#include "gallery.h"
#include "gallery_controls.h"
#include "system_audio.h"
#include <algorithm>
#include <bit>
#include <filesystem>
#include <string>

namespace {
GtkWidget *label(const char *text,const char *style=nullptr) {
    auto w=gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(w),0);
    if(style) gtk_widget_add_css_class(w,style);
    return w;
}
GtkWidget *box(GtkOrientation orientation,int spacing) {
    return gtk_box_new(orientation,spacing);
}
void append(GtkWidget *parent,GtkWidget *child) {gtk_box_append(GTK_BOX(parent),child);}
void margins(GtkWidget *w,int x,int y) {
    gtk_widget_set_margin_start(w,x);gtk_widget_set_margin_end(w,x);
    gtk_widget_set_margin_top(w,y);gtk_widget_set_margin_bottom(w,y);
}

// Draw the small tiles even on minimal desktops with no symbolic icon theme.
enum Tile { Display,Timer,Undo,Check };
GtkWidget *tile(Tile kind) {
    auto icon=gtk_drawing_area_new();
    int size=kind==Check?15:32;
    gtk_widget_set_size_request(icon,size,size);
    gtk_widget_set_valign(icon,GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(icon),[](GtkDrawingArea*,cairo_t *c,int w,int h,gpointer data){
        auto kind=Tile(GPOINTER_TO_INT(data));
        cairo_scale(c,w/32.,h/32.);
        constexpr double colors[][3]={{.23,.52,.97},{.37,.33,.94},{.95,.54,.22},{.23,.69,.32}};
        auto rgb=colors[kind];
        cairo_set_source_rgb(c,rgb[0],rgb[1],rgb[2]);
        cairo_set_line_join(c,CAIRO_LINE_JOIN_ROUND);
        cairo_set_line_cap(c,CAIRO_LINE_CAP_ROUND);
        if(kind==Check) cairo_arc(c,16,16,16,0,2*G_PI);
        else {cairo_rectangle(c,7,7,18,18);cairo_set_line_width(c,14);cairo_stroke_preserve(c);}
        cairo_fill(c);
        cairo_set_source_rgb(c,1,1,1);cairo_set_line_width(c,kind==Check?3.0:1.9);
        switch(kind){
        case Display:
            cairo_rectangle(c,6.5,8,19,13);
            cairo_move_to(c,16,21);cairo_line_to(c,16,24);
            cairo_move_to(c,13,24);cairo_line_to(c,19,24);break;
        case Timer:
            cairo_arc(c,16,16,9,1.5*G_PI,3.24*G_PI);
            cairo_move_to(c,16,11);cairo_line_to(c,16,16);cairo_line_to(c,19,18);break;
        case Undo:
            cairo_move_to(c,12,8);cairo_line_to(c,7,13);cairo_line_to(c,12,18);
            cairo_move_to(c,7,13);cairo_line_to(c,20,13);
            cairo_arc(c,20,18,5,-G_PI/2,G_PI/2);cairo_line_to(c,16,23);break;
        case Check:
            cairo_move_to(c,9,16);cairo_line_to(c,14,21);cairo_line_to(c,23,10);break;
        }
        cairo_stroke(c);
    },GINT_TO_POINTER(kind),nullptr);
    return icon;
}

GtkWidget *row(GtkWidget *icon,const char *title,GtkWidget *detail,GtkWidget *action,bool header=false){
    auto line=box(GTK_ORIENTATION_HORIZONTAL,12);
    auto copy=box(GTK_ORIENTATION_VERTICAL,2);
    gtk_widget_set_hexpand(copy,TRUE);
    for(auto w:{icon,copy,action})gtk_widget_set_valign(w,GTK_ALIGN_CENTER);
    append(copy,label(title,header?"title-1":"heading"));
    append(copy,detail);
    append(line,icon);append(line,copy);append(line,action);
    if(!header) {margins(line,16,6);gtk_widget_set_size_request(line,-1,44);}
    return line;
}

struct Settings {
    GtkWindow *window;
    GtkWidget *activate,*active,*playback,*delay,*editor,*spin,*timer,*disable,*startup,*off;
    void (*play)(sf::Preferences,sf::Setting);
    PreviewAction preview=nullptr;
    sf::GalleryScroll swipe;
    bool phased=false;
    GtkWidget *styles[sf::count+1],*checks[sf::count+1],*playing;
    GtkWidget *galleryTitle,*pageNumber,*hint,*back,*next,*edit,*all,*order,*audio,*audioStatus;
    static constexpr int pages=(sf::count+5)/6;
    GtkWidget *grids[pages]{};
    int saved=0,page=0;
    bool editing=false;
    guint audioTimer=0;
    ~Settings(){if(audioTimer) g_source_remove(audioTimer);}
    void displayAudio() {
        auto mode=play?sf::systemAudio.selected():sf::AudioMode::Off;
        updating=true;
        gtk_drop_down_set_selected(GTK_DROP_DOWN(audio),guint(mode));
        updating=false;
        gtk_label_set_text(GTK_LABEL(audioStatus),!play?"Desktop app only":
            sf::systemAudio.failed()?"Denied or unavailable":
            sf::systemAudio.starting()?"Starting…":"");
        if(mode!=sf::AudioMode::Off && !audioTimer) {
            audioTimer=g_timeout_add(500,[](gpointer data)->gboolean{
                auto s=static_cast<Settings*>(data);
                s->displayAudio();
                if(sf::systemAudio.selected()!=sf::AudioMode::Off) return G_SOURCE_CONTINUE;
                s->audioTimer=0;
                return G_SOURCE_REMOVE;
            },this);
        }
    }
    void displayGallery(sf::Preferences p) {
        auto title=editing?"Included · "+std::to_string(std::popcount(p.enabled))+" of "+std::to_string(sf::count)
            :p.style==sf::Art::Evolve?std::string("Preferred style"):"Preferred style · "+std::string(sf::styleName(p.style));
        gtk_label_set_text(GTK_LABEL(galleryTitle),title.c_str());
        auto number=std::to_string(page+1)+" / "+std::to_string(pages);
        gtk_label_set_text(GTK_LABEL(pageNumber),number.c_str());
        gtk_button_set_label(GTK_BUTTON(edit),editing?"Done":"Edit rotation");
        for(int i=0;i<pages;++i) gtk_widget_set_visible(grids[i],i==page);
        gtk_label_set_text(GTK_LABEL(hint),editing?"Sequential and Shuffle share this list. Keep at least one style."
            :"A favorite pauses rotation. Choose Automatic to resume.");
        gtk_widget_set_visible(all,editing);
        gtk_drop_down_set_selected(GTK_DROP_DOWN(order),p.shuffle?1:0);
        for(int i=0;i<=sf::count;i++) {
            unsigned bit=i?1u<<(i-1):0;
            bool selected=editing?(p.enabled&bit)!=0:sf::styleAt(i)==p.style;
            auto name=std::string(sf::styleName(sf::styleAt(i)));
            if(editing && i) name="Include "+name+" in Automatic";
            gtk_accessible_update_property(GTK_ACCESSIBLE(styles[i]),GTK_ACCESSIBLE_PROPERTY_LABEL,name.c_str(),-1);
            if(!i) gtk_widget_set_visible(styles[0],!editing);
            gtk_widget_set_sensitive(styles[i],!editing || p.enabled!=bit);
            gtk_widget_set_tooltip_text(styles[i],editing && p.enabled==bit?"Keep at least one style in Automatic.":name.c_str());
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(styles[i]),selected);
            if(selected) gtk_widget_add_css_class(styles[i],"suggested-action");
            else gtk_widget_remove_css_class(styles[i],"suggested-action");
            gtk_label_set_text(GTK_LABEL(checks[i]),selected?"✓":"□");
            gtk_widget_set_opacity(checks[i],selected||editing?1:0);
        }
    }
    void displayPlaying(sf::Art style) {
        auto text=std::string("Playing now · ")+sf::styleName(style).data();
        gtk_label_set_text(GTK_LABEL(playing),text.c_str());
    }
    GtkWidget *color,*chaos,*amount;
    bool updating=false;
    void refreshAppearance(sf::Preferences p) {
        updating=true;
        displayGallery(p);
        gtk_drop_down_set_selected(GTK_DROP_DOWN(color),p.color);
        gtk_range_set_value(GTK_RANGE(chaos),p.chaos);
        gtk_label_set_text(GTK_LABEL(amount),std::to_string(p.chaos).c_str());
        updating=false;
    }
    void choose(GtkWidget *button) {
        if(updating) return;
        auto choice=glimlow::favorite();
        auto setting=sf::Setting::Style;
        if(button==next || button==back || button==edit) {
            if(button==edit) {
                editing=!editing;
                if(!editing && choice.style!=sf::Art::Evolve) page=int(choice.style)/6;
            } else page=(page+(button==next?1:-1)+pages)%pages;
            refreshAppearance(choice);
            return;
        }
        if(button==audio) {
            auto index=gtk_drop_down_get_selected(GTK_DROP_DOWN(audio));
            if(play && index<=guint(sf::AudioMode::Visualizer)) {
                choice.audio=sf::AudioMode(index);
                play(choice,sf::Setting::Audio);
            }
            displayAudio();
            return;
        }
        if(button==order) {
            setting=sf::Setting::Rotation;
            choice.shuffle=gtk_drop_down_get_selected(GTK_DROP_DOWN(order))==1;
        } else if(button==all) {
            setting=sf::Setting::Rotation;
            if(choice.enabled==sf::allStyles) return;
            choice.enabled=sf::allStyles;
        } else if(button==color) {
            setting=sf::Setting::Color;
            auto index=gtk_drop_down_get_selected(GTK_DROP_DOWN(color));
            if(index>=sf::paletteCount) return;
            choice.color=int(index);
        } else if(button==chaos) {
            setting=sf::Setting::Chaos;
            int level=sf::snapChaos(gtk_range_get_value(GTK_RANGE(chaos)));
            updating=true;
            gtk_range_set_value(GTK_RANGE(chaos),level);
            updating=false;
            if(level==choice.chaos) return;
            choice.chaos=level;
        } else {
            int slot=int(std::find(styles,styles+sf::count+1,button)-styles);
            if(editing && slot>0) {
                setting=sf::Setting::Rotation;
                choice.enabled^=1u<<(slot-1);
                if(!choice.enabled) {refreshAppearance(glimlow::favorite());return;}
            } else choice.style=sf::styleAt(slot);
        }
        if(!glimlow::saveFavorite(choice)){
            refreshAppearance(glimlow::favorite());
            auto dialog=gtk_message_dialog_new(window,GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,GTK_BUTTONS_CLOSE,
                "Couldn’t save your preferences. Check access to the Glimlow configuration folder.");
            g_signal_connect_swapped(dialog,"response",G_CALLBACK(gtk_window_destroy),dialog);
            gtk_window_present(GTK_WINDOW(dialog));
            return;
        }
        if(setting==sf::Setting::Style) displayPlaying(choice.style);
        refreshAppearance(choice);
        if(play) play(choice,setting);
    }
    void appearanceControls(GtkWidget *root) {
        auto palette=box(GTK_ORIENTATION_HORIZONTAL,8);
        auto heading=label("Color Preferences","heading");
        gtk_widget_set_hexpand(heading,TRUE);
        const char *names[sf::paletteCount+1]{};
        for(int i=0;i<sf::paletteCount;i++) names[i]=sf::palettes[i].name;
        color=gtk_drop_down_new_from_strings(names);
        gtk_widget_set_size_request(color,168,-1);
        gtk_accessible_update_property(GTK_ACCESSIBLE(color),GTK_ACCESSIBLE_PROPERTY_LABEL,"Color Preferences",-1);
        append(palette,heading);append(palette,color);
        gtk_widget_set_margin_top(palette,20);
        append(root,palette);
        auto motion=box(GTK_ORIENTATION_HORIZONTAL,8);
        margins(motion,0,8);
        amount=label("50","dim-label");
        gtk_label_set_width_chars(GTK_LABEL(amount),3);
        chaos=gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,0,100,sf::chaosStep);
        gtk_range_set_increments(GTK_RANGE(chaos),sf::chaosStep,10);
        gtk_widget_set_hexpand(chaos,TRUE);
        gtk_accessible_update_property(GTK_ACCESSIBLE(chaos),GTK_ACCESSIBLE_PROPERTY_LABEL,"Chaos",-1);
        gtk_widget_set_tooltip_text(chaos,"Change motion and pattern complexity. 50 is the original motion.");
        append(motion,label("Chaos","heading"));append(motion,amount);
        append(motion,label("Calm","dim-label"));append(motion,chaos);append(motion,label("Wild","dim-label"));
        append(root,motion);
        auto sound=box(GTK_ORIENTATION_HORIZONTAL,8);
        const char *modes[]={"Off","Ambient","Visualizer",nullptr};
        audio=gtk_drop_down_new_from_strings(modes);
        gtk_widget_set_sensitive(audio,play!=nullptr);
        gtk_widget_set_size_request(audio,168,-1);
        gtk_accessible_update_property(GTK_ACCESSIBLE(audio),GTK_ACCESSIBLE_PROPERTY_LABEL,"System audio",-1);
        audioStatus=label("","dim-label");
        gtk_widget_set_hexpand(audioStatus,TRUE);
        append(sound,label("System audio","heading"));append(sound,audioStatus);append(sound,audio);
        append(root,sound);
        auto note=label("Local this session. Includes calls and alerts. No microphone.","dim-label");
        gtk_label_set_wrap(GTK_LABEL(note),TRUE);
        gtk_widget_set_margin_top(note,6);
        append(root,note);
        gtk_widget_set_name(color,"palette");
        gtk_widget_set_name(order,"order");
        gtk_widget_set_name(audio,"audio");
        displayAudio();
        refreshAppearance(glimlow::favorite());
        for(auto control:{color,order,audio}) g_signal_connect(control,"notify::selected",G_CALLBACK(+[](GtkWidget *button,GParamSpec*,gpointer data){
            static_cast<Settings*>(data)->choose(button);
        }),this);
        g_signal_connect(chaos,"value-changed",G_CALLBACK(+[](GtkWidget *button,gpointer data){
            static_cast<Settings*>(data)->choose(button);
        }),this);
    }
    void gallery(GtkWidget *root,sf::Art initial) {
        auto scroll=gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
        gtk_event_controller_set_name(scroll,"Preset pages");
        gtk_event_controller_set_propagation_phase(scroll,GTK_PHASE_CAPTURE);
        g_signal_connect(scroll,"scroll-begin",G_CALLBACK(+[](GtkEventControllerScroll*,gpointer data){
            auto s=static_cast<Settings*>(data);
            s->swipe.reset();
            s->phased=true;
        }),this);
        g_signal_connect(scroll,"scroll-end",G_CALLBACK(+[](GtkEventControllerScroll*,gpointer data){
            auto s=static_cast<Settings*>(data);
            s->swipe.reset();
            s->phased=false;
        }),this);
        g_signal_connect(scroll,"scroll",G_CALLBACK(+[](GtkEventControllerScroll *controller,double dx,double dy,gpointer data)->gboolean{
            auto s=static_cast<Settings*>(data);
            double unit=gtk_event_controller_scroll_get_unit(controller)==GDK_SCROLL_UNIT_SURFACE ?
                1 : sf::GalleryScroll::threshold;
            int step=s->swipe.move(dx*unit,dy*unit,g_get_monotonic_time()/1.e6,s->phased);
            if(step) s->choose(step>0?s->next:s->back);
            return s->swipe.horizontal();
        }),this);
        gtk_widget_add_controller(root,scroll);
        auto heading=box(GTK_ORIENTATION_HORIZONTAL,8);
        auto action=[this](const char *title) {
            auto button=gtk_button_new_with_label(title);
            g_signal_connect(button,"clicked",G_CALLBACK(+[](GtkWidget *button,gpointer data){
                static_cast<Settings*>(data)->choose(button);
            }),this);
            return button;
        };
        auto preferred=glimlow::favorite().style;
        page=preferred==sf::Art::Evolve?0:int(preferred)/6;
        galleryTitle=label("Preferred style","heading");
        gtk_widget_set_hexpand(galleryTitle,TRUE);
        pageNumber=label("","dim-label");
        back=action("‹");next=action("›");
        for(auto arrow:{back,next}) {
            auto name=arrow==back?"Previous styles":"Next styles";
            gtk_widget_set_tooltip_text(arrow,name);
            gtk_accessible_update_property(GTK_ACCESSIBLE(arrow),GTK_ACCESSIBLE_PROPERTY_LABEL,name,-1);
        }
        playing=label("","dim-label");
        gtk_widget_set_margin_start(playing,6);
        displayPlaying(initial);
        for(auto child:{galleryTitle,back,pageNumber,next,playing}) append(heading,child);
        gtk_widget_set_margin_bottom(heading,10);
        append(root,heading);
        auto rotation=box(GTK_ORIENTATION_HORIZONTAL,10);
        const char *orders[]={"Sequential","Shuffle",nullptr};
        order=gtk_drop_down_new_from_strings(orders);
        gtk_accessible_update_property(GTK_ACCESSIBLE(order),GTK_ACCESSIBLE_PROPERTY_LABEL,"Automatic order",-1);
        edit=action("Edit rotation");
        all=action("Include all");
        gtk_widget_set_hexpand(all,TRUE);
        gtk_widget_set_margin_bottom(rotation,10);
        append(root,rotation);
        // A single homogeneous grid can reserve space for hidden rows.
        // Give each page its own two rows so the window stays compact.
        for(auto &grid:grids) {
            grid=gtk_grid_new();
            gtk_grid_set_column_homogeneous(GTK_GRID(grid),TRUE);
            gtk_grid_set_column_spacing(GTK_GRID(grid),10);
            gtk_grid_set_row_spacing(GTK_GRID(grid),10);
            gtk_widget_set_size_request(grid,-1,174);
            gtk_grid_set_row_homogeneous(GTK_GRID(grid),TRUE);
            append(root,grid);
        }
        hint=label("","dim-label");
        gtk_label_set_xalign(GTK_LABEL(hint),.5);
        gtk_label_set_wrap(GTK_LABEL(hint),TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(hint),52);
        gtk_grid_attach(GTK_GRID(grids[pages-1]),hint,0,1,3,1);
        for(int i=0;i<=sf::count;i++){
            auto name=sf::styleName(sf::styleAt(i)).data();
            auto button=styles[i]=gtk_toggle_button_new();
            gtk_accessible_update_property(GTK_ACCESSIBLE(button),GTK_ACCESSIBLE_PROPERTY_LABEL,name,-1);
            auto content=box(GTK_ORIENTATION_VERTICAL,5);
            auto caption=box(GTK_ORIENTATION_HORIZONTAL,5);
            checks[i]=label("✓");
            append(caption,checks[i]);append(caption,label(name));
            if(i){
                using namespace sf::gallery;
                auto picture=gtk_drawing_area_new();
                gtk_widget_set_size_request(picture,106,50);
                auto pixels=gdk_pixbuf_new_from_data(rgb[i-1],GDK_COLORSPACE_RGB,FALSE,8,
                    width,height,width*3,nullptr,nullptr);
                gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(picture),
                    [](GtkDrawingArea*,cairo_t *context,int w,int h,gpointer data){
                        double scale=std::max(double(w)/width,double(h)/height);
                        cairo_translate(context,(w-scale*width)/2,(h-scale*height)/2);
                        cairo_scale(context,scale,scale);
                        gdk_cairo_set_source_pixbuf(context,GDK_PIXBUF(data),0,0);
                        cairo_paint(context);
                    },pixels,g_object_unref);
                append(content,picture);
                gtk_widget_set_halign(caption,GTK_ALIGN_CENTER);
                gtk_grid_attach(GTK_GRID(grids[(i-1)/6]),button,(i-1)%3,((i-1)/3)%2,1,1);
            }else{
                gtk_widget_set_hexpand(button,TRUE);
                gtk_widget_set_halign(caption,GTK_ALIGN_CENTER);
                for(auto child:{button,all,order,edit}) append(rotation,child);
            }
            append(content,caption);
            gtk_button_set_child(GTK_BUTTON(button),content);
            gtk_widget_set_tooltip_text(button,name);
            g_signal_connect(button,"clicked",G_CALLBACK(+[](GtkWidget *button,gpointer data){
                static_cast<Settings*>(data)->choose(button);
            }),this);
        }
    }

    void refresh(int minutes) {
        bool on=saved>0;
        gtk_widget_set_visible(activate,!on);
        gtk_widget_set_visible(active,on);
        gtk_label_set_text(GTK_LABEL(playback),on?"Glimlow":"Off");
        gtk_widget_set_visible(disable,on);
        gtk_widget_set_visible(off,!on);
        gtk_label_set_text(GTK_LABEL(startup),on?"Starts at sign-in":"Enabled on activation");
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin),minutes);
        auto text=std::to_string(minutes)+(minutes==1?" minute":" minutes");
        gtk_label_set_text(GTK_LABEL(delay),text.c_str());
        gtk_widget_set_visible(delay,TRUE);
        gtk_widget_set_visible(editor,FALSE);
        gtk_button_set_label(GTK_BUTTON(timer),"Configure Timer…");
    }
    void click(GtkWidget *button) {
        if(button==timer && !gtk_widget_get_visible(editor)){
            gtk_widget_set_visible(delay,FALSE);
            gtk_widget_set_visible(editor,TRUE);
            gtk_button_set_label(GTK_BUTTON(timer),saved?"Save Timer":"Done");
            gtk_widget_grab_focus(spin);
            return;
        }
        gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
        int minutes=gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin));
        if(button==disable || button==activate || (saved && minutes!=saved)){
            int desired=button==disable?0:minutes;
            if(!changeSaver(window,desired))return;
            saved=saverDelay();
        }
        refresh(minutes);
    }
};
}

GtkWindow *showSettings(GtkWindow *parent,sf::Art initial,void (*play)(sf::Preferences,sf::Setting),PreviewAction preview){
    auto window=GTK_WINDOW(gtk_window_new());
    gtk_window_set_title(window,"Glimlow Settings");
    gtk_window_set_transient_for(window,parent);
    gtk_window_set_destroy_with_parent(window,TRUE);
    gtk_window_set_modal(window,TRUE);
    gtk_window_set_default_size(window,548,-1);
    auto keys=gtk_event_controller_key_new();
    g_signal_connect(keys,"key-pressed",G_CALLBACK(+[](GtkEventControllerKey*,guint key,guint,GdkModifierType mods,gpointer w)->gboolean{
        if(key!=GDK_KEY_Escape && !(key==GDK_KEY_w && (mods&GDK_CONTROL_MASK)))return FALSE;
        gtk_window_close(GTK_WINDOW(w));return TRUE;
    }),window);
    gtk_widget_add_controller(GTK_WIDGET(window),keys);
    auto s=new Settings{window};
    s->play=play;
    s->preview=preview;
    g_object_set_data_full(G_OBJECT(window),"settings",s,[](gpointer data){delete static_cast<Settings*>(data);});
    auto shell=box(GTK_ORIENTATION_VERTICAL,0);
    gtk_window_set_child(window,shell);
    // The same relative path works for native packages and mounted AppImages.
    auto file=std::filesystem::read_symlink("/proc/self/exe").parent_path().parent_path()
        / "share/icons/hicolor/256x256/apps/glimlow.png";
    auto icon=std::filesystem::exists(file)?gtk_image_new_from_file(file.c_str()):gtk_image_new_from_icon_name("glimlow");
    gtk_image_set_pixel_size(GTK_IMAGE(icon),44);
    auto update=gtk_button_new_with_label("Check for Updates…");
    g_signal_connect(update,"clicked",G_CALLBACK(checkUpdates),window);
    auto actions=box(GTK_ORIENTATION_HORIZONTAL,10);
    auto tryIt=gtk_button_new_with_label("Preview");
    gtk_widget_set_tooltip_text(tryIt,"Preview full screen. Click or press Escape to return.");
    gtk_widget_set_sensitive(tryIt,preview!=nullptr);
    g_signal_connect(tryIt,"clicked",G_CALLBACK(+[](GtkButton*,gpointer data){
        auto s=static_cast<Settings*>(data);
        if(s->preview) s->preview(s->window,sf::previewChoice(glimlow::favorite(),s->editing));
    }),s);
    g_object_bind_property(update,"visible",tryIt,"visible",G_BINDING_SYNC_CREATE);
    if(preview) g_object_bind_property(update,"sensitive",tryIt,"sensitive",G_BINDING_SYNC_CREATE);
    append(actions,tryIt);append(actions,update);
    auto version=label("Version " GLIMLOW_VERSION,"dim-label");
    auto header=row(icon,"Glimlow",version,actions,true);
    margins(header,22,16);
    append(shell,header);
    append(shell,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    // Keep progress and Cancel reachable while scrolling on a short display.
    auto scroll=GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_policy(scroll,GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(scroll,200);
    gtk_scrolled_window_set_propagate_natural_height(scroll,TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(scroll),TRUE);
    int height=1080;
    if(auto surface=gtk_native_get_surface(GTK_NATIVE(parent))) {
        if(auto monitor=gdk_display_get_monitor_at_surface(gtk_widget_get_display(shell),surface)) {
            GdkRectangle bounds;
            gdk_monitor_get_geometry(monitor,&bounds);
            height=bounds.height;
        }
    }
    gtk_scrolled_window_set_max_content_height(scroll,std::clamp(height-196,200,720));
    append(shell,GTK_WIDGET(scroll));
    auto root=box(GTK_ORIENTATION_VERTICAL,0);
    margins(root,22,18);
    gtk_scrolled_window_set_child(scroll,root);
    auto gallery=box(GTK_ORIENTATION_VERTICAL,0);
    gtk_widget_set_name(gallery,"presets");
    append(root,gallery);
    s->gallery(gallery,initial);
    s->appearanceControls(root);
    auto heading=label("Screen Saver","heading");
    gtk_widget_set_margin_top(heading,20);gtk_widget_set_margin_bottom(heading,10);
    append(root,heading);
    auto group=gtk_frame_new(nullptr);
    gtk_widget_add_css_class(group,"view");
    append(root,group);
    auto list=box(GTK_ORIENTATION_VERTICAL,0);
    gtk_frame_set_child(GTK_FRAME(group),list);
    auto separator=[list]{
        auto rule=gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
        gtk_widget_set_margin_start(rule,60);gtk_widget_set_margin_end(rule,16);
        append(list,rule);
    };
    auto action=[s](const char *title){
        auto button=gtk_button_new_with_label(title);
        gtk_widget_set_size_request(button,168,-1);
        g_signal_connect(button,"clicked",G_CALLBACK(+[](GtkWidget *button,gpointer data){
            static_cast<Settings*>(data)->click(button);
        }),s);
        return button;
    };

    auto choice=box(GTK_ORIENTATION_HORIZONTAL,0);
    s->activate=action("Activate Glimlow");
    gtk_widget_add_css_class(s->activate,"suggested-action");
    append(choice,s->activate);
    s->active=box(GTK_ORIENTATION_HORIZONTAL,6);
    append(s->active,tile(Check));append(s->active,label("Active","heading"));
    append(choice,s->active);
    s->playback=label("","dim-label");
    append(list,row(tile(Display),"Automatic playback",s->playback,choice));
    separator();

    auto timing=box(GTK_ORIENTATION_VERTICAL,0);
    s->delay=label("","dim-label");append(timing,s->delay);
    s->editor=box(GTK_ORIENTATION_HORIZONTAL,6);
    s->spin=gtk_spin_button_new_with_range(1,180,1);
    gtk_editable_set_width_chars(GTK_EDITABLE(s->spin),3);
    gtk_accessible_update_property(GTK_ACCESSIBLE(s->spin),GTK_ACCESSIBLE_PROPERTY_LABEL,"Minutes of inactivity",-1);
    append(s->editor,s->spin);append(s->editor,label("min","dim-label"));
    append(timing,s->editor);
    s->timer=action("Configure Timer…");
    append(list,row(tile(Timer),"Start after",timing,s->timer));
    separator();

    auto login=box(GTK_ORIENTATION_HORIZONTAL,0);
    s->disable=action("Disable Autostart");
    s->off=label("Off","dim-label");append(login,s->off);append(login,s->disable);
    s->startup=label("","dim-label");
    gtk_widget_set_tooltip_text(s->disable,"Stop automatic playback and keep Glimlow installed.");
    append(list,row(tile(Undo),"Autostart",s->startup,login));
    s->saved=saverDelay();
    s->refresh(s->saved?s->saved:10);
    gtk_window_present(window);
    return window;
}
