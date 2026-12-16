#pragma once
#include <gtk/gtk.h>
bool watchIdle(unsigned seconds,void (*changed)(bool));
GtkWindow *showSettings(GtkWindow* parent);
int saverDelay(); // Zero when no Glimlow autostart entry is configured.
bool changeSaver(GtkWindow*,int minutes);
void checkUpdates(GtkWidget*,gpointer);
