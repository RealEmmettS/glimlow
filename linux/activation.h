#pragma once
#include <gtk/gtk.h>
bool watchIdle(unsigned seconds,void (*changed)(bool));
void showSettings(GtkWindow* parent);
bool saverInstalled();
