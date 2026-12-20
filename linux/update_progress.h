#pragma once
#include "update.h"
#include <gtk/gtk.h>

// An inline row leaves system audio controls accessible during a download.
struct UpdateProgress {
    sf::update::Transfer transfer;
    GtkWidget *row=nullptr,*bar=nullptr,*status=nullptr,*cancel=nullptr;
    guint timer=0;
    void refresh() {
        auto p=transfer.progress();
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(bar),p.fraction());
        auto text=p.label();
        gtk_label_set_text(GTK_LABEL(status),text.c_str());
        gtk_accessible_update_property(GTK_ACCESSIBLE(bar),GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT,text.c_str(),-1);
    }
    void show(GtkWindow *owner,GtkWidget *button) {
        gtk_widget_set_sensitive(button,FALSE);
        gtk_button_set_label(GTK_BUTTON(button),"Downloading…");
        auto root=GTK_BOX(gtk_window_get_child(owner));
        row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,12);
        g_object_ref_sink(row);
        gtk_widget_set_margin_top(row,6);
        gtk_widget_set_margin_bottom(row,6);
        auto details=gtk_box_new(GTK_ORIENTATION_VERTICAL,5);
        gtk_widget_set_valign(details,GTK_ALIGN_CENTER);
        status=gtk_label_new(nullptr);
        gtk_label_set_xalign(GTK_LABEL(status),0);
        bar=gtk_progress_bar_new();
        gtk_box_append(GTK_BOX(details),status);
        gtk_box_append(GTK_BOX(details),bar);
        gtk_accessible_update_property(GTK_ACCESSIBLE(bar),GTK_ACCESSIBLE_PROPERTY_LABEL,"Installer download",-1);
        gtk_widget_set_hexpand(bar,TRUE);
        cancel=gtk_button_new_with_label("Cancel");
        g_signal_connect(cancel,"clicked",G_CALLBACK(+[](GtkButton *button,gpointer data){
            auto p=static_cast<UpdateProgress*>(data);
            p->transfer.cancelled=true;
            gtk_widget_set_sensitive(GTK_WIDGET(button),FALSE);
            gtk_button_set_label(button,"Cancelling…");
        }),this);
        gtk_box_append(GTK_BOX(row),details);gtk_box_append(GTK_BOX(row),cancel);
        gtk_box_insert_child_after(root,row,gtk_widget_get_first_child(GTK_WIDGET(root)));
        refresh();
        timer=g_timeout_add(60,[](gpointer data)->gboolean{
            auto p=static_cast<UpdateProgress*>(data);
            auto owner=gtk_widget_get_root(p->row);
            if(!owner || !gtk_widget_get_visible(GTK_WIDGET(owner))) p->transfer.cancelled=true;
            if(!p->transfer.cancelled) p->refresh();
            return G_SOURCE_CONTINUE;
        },this);
    }
    void close() {
        if(!row) return;
        g_source_remove(timer);
        if(auto parent=gtk_widget_get_parent(row)) gtk_box_remove(GTK_BOX(parent),row);
        g_object_unref(row);
        row=nullptr;
    }
    ~UpdateProgress(){close();}
};
