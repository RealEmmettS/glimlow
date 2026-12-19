#include "activation.h"
#include "preferred_style.h"
#include "gallery.h"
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
    if(!header) {margins(line,14,3);gtk_widget_set_size_request(line,-1,50);}
    return line;
}

struct Settings {
    GtkWindow *window;
    GtkWidget *activate,*active,*playback,*delay,*editor,*spin,*timer,*disable,*startup,*off;
    void (*play)(sf::Preferences,sf::Setting);
    GtkWidget *styles[sf::count+1],*checks[sf::count+1],*playing;
    int saved=0;
    void markChoice(sf::Art choice) {
        for(int i=0;i<=sf::count;i++) {
            bool selected=sf::styleAt(i)==choice;
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(styles[i]),selected);
            if(selected) gtk_widget_add_css_class(styles[i],"suggested-action");
            else gtk_widget_remove_css_class(styles[i],"suggested-action");
            gtk_widget_set_opacity(checks[i],selected?1:0);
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
        markChoice(p.style);
        gtk_drop_down_set_selected(GTK_DROP_DOWN(color),p.color);
        gtk_range_set_value(GTK_RANGE(chaos),p.chaos);
        gtk_label_set_text(GTK_LABEL(amount),std::to_string(p.chaos).c_str());
        updating=false;
    }
    void choose(GtkWidget *button) {
        if(updating) return;
        auto choice=glimlow::favorite();
        auto setting=sf::Setting::Style;
        if(button==color) {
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
            choice.style=sf::styleAt(int(std::find(styles,styles+sf::count+1,button)-styles));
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
        play(choice,setting);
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
        margins(palette,0,7);
        append(root,palette);
        auto motion=box(GTK_ORIENTATION_HORIZONTAL,8);
        amount=label("50","dim-label");
        gtk_label_set_width_chars(GTK_LABEL(amount),3);
        chaos=gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,0,100,sf::chaosStep);
        gtk_range_set_increments(GTK_RANGE(chaos),sf::chaosStep,10);
        gtk_widget_set_hexpand(chaos,TRUE);
        gtk_accessible_update_property(GTK_ACCESSIBLE(chaos),GTK_ACCESSIBLE_PROPERTY_LABEL,"Chaos",-1);
        gtk_widget_set_tooltip_text(chaos,"Change the speed and intensity of motion. 50 is the original motion.");
        append(motion,label("Chaos","heading"));append(motion,amount);
        append(motion,label("Calm","dim-label"));append(motion,chaos);append(motion,label("Wild","dim-label"));
        append(root,motion);
        refreshAppearance(glimlow::favorite());
        g_signal_connect(color,"notify::selected",G_CALLBACK(+[](GtkWidget *button,GParamSpec*,gpointer data){
            static_cast<Settings*>(data)->choose(button);
        }),this);
        g_signal_connect(chaos,"value-changed",G_CALLBACK(+[](GtkWidget *button,gpointer data){
            static_cast<Settings*>(data)->choose(button);
        }),this);
    }
    void gallery(GtkWidget *root,sf::Art initial) {
        auto heading=box(GTK_ORIENTATION_HORIZONTAL,8);
        auto title=label("Preferred style","heading");
        gtk_widget_set_hexpand(title,TRUE);
        playing=label("","dim-label");
        displayPlaying(initial);
        append(heading,title);append(heading,playing);
        margins(heading,0,9);
        append(root,heading);
        auto grid=gtk_grid_new();
        gtk_grid_set_column_homogeneous(GTK_GRID(grid),TRUE);
        gtk_grid_set_column_spacing(GTK_GRID(grid),8);
        gtk_grid_set_row_spacing(GTK_GRID(grid),6);
        append(root,grid);
        for(int i=0;i<=sf::count;i++){
            auto name=sf::styleName(sf::styleAt(i)).data();
            auto button=styles[i]=gtk_toggle_button_new();
            if(i) gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(button),GTK_TOGGLE_BUTTON(styles[0]));
            gtk_accessible_update_property(GTK_ACCESSIBLE(button),GTK_ACCESSIBLE_PROPERTY_LABEL,name,-1);
            auto content=box(GTK_ORIENTATION_VERTICAL,3);
            auto caption=box(GTK_ORIENTATION_HORIZONTAL,5);
            checks[i]=label("✓");
            append(caption,checks[i]);append(caption,label(name));
            if(i){
                using namespace sf::gallery;
                auto picture=gtk_drawing_area_new();
                gtk_widget_set_size_request(picture,106,48);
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
                gtk_grid_attach(GTK_GRID(grid),button,(i-1)%3,1+(i-1)/3,1,1);
            }else{
                auto hint=label("Cycle through all styles", "dim-label");
                gtk_widget_set_hexpand(hint,TRUE);
                gtk_label_set_xalign(GTK_LABEL(hint),1);
                append(caption,hint);
                gtk_grid_attach(GTK_GRID(grid),button,0,0,3,1);
            }
            append(content,caption);
            gtk_button_set_child(GTK_BUTTON(button),content);
            gtk_widget_set_tooltip_text(button,name);
            g_signal_connect(button,"clicked",G_CALLBACK(+[](GtkWidget *button,gpointer data){
                static_cast<Settings*>(data)->choose(button);
            }),this);
        }
        appearanceControls(root);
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

GtkWindow *showSettings(GtkWindow *parent,sf::Art initial,void (*play)(sf::Preferences,sf::Setting)){
    auto window=GTK_WINDOW(gtk_window_new());
    gtk_window_set_title(window,"Glimlow Settings");
    gtk_window_set_transient_for(window,parent);
    gtk_window_set_destroy_with_parent(window,TRUE);
    gtk_window_set_modal(window,TRUE);
    gtk_window_set_resizable(window,FALSE);
    gtk_window_set_default_size(window,478,-1);
    auto keys=gtk_event_controller_key_new();
    g_signal_connect(keys,"key-pressed",G_CALLBACK(+[](GtkEventControllerKey*,guint key,guint,GdkModifierType mods,gpointer w)->gboolean{
        if(key!=GDK_KEY_Escape && !(key==GDK_KEY_w && (mods&GDK_CONTROL_MASK)))return FALSE;
        gtk_window_close(GTK_WINDOW(w));return TRUE;
    }),window);
    gtk_widget_add_controller(GTK_WIDGET(window),keys);
    auto s=new Settings{window};
    s->play=play;
    g_object_set_data_full(G_OBJECT(window),"settings",s,[](gpointer data){delete static_cast<Settings*>(data);});
    auto root=box(GTK_ORIENTATION_VERTICAL,0);
    gtk_window_set_child(window,root);
    margins(root,22,14);
    // The same relative path works for native packages and mounted AppImages.
    auto file=std::filesystem::read_symlink("/proc/self/exe").parent_path().parent_path()
        / "share/icons/hicolor/256x256/apps/glimlow.png";
    auto icon=std::filesystem::exists(file)?gtk_image_new_from_file(file.c_str()):gtk_image_new_from_icon_name("glimlow");
    gtk_image_set_pixel_size(GTK_IMAGE(icon),50);
    auto update=gtk_button_new_with_label("Check for Updates…");
    g_signal_connect(update,"clicked",G_CALLBACK(checkUpdates),window);
    auto version=label("Version " GLIMLOW_VERSION,"dim-label");
    append(root,row(icon,"Glimlow",version,update,true));
    s->gallery(root,initial);
    auto heading=label("Screen Saver","heading");
    gtk_widget_set_margin_top(heading,12);gtk_widget_set_margin_bottom(heading,9);
    append(root,heading);
    auto group=gtk_frame_new(nullptr);
    gtk_widget_add_css_class(group,"view");
    append(root,group);
    auto list=box(GTK_ORIENTATION_VERTICAL,0);
    gtk_frame_set_child(GTK_FRAME(group),list);
    auto separator=[list]{
        auto rule=gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
        gtk_widget_set_margin_start(rule,58);gtk_widget_set_margin_end(rule,14);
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
