#pragma once
#include <gtk/gtk.h>
#include "preference.h"
bool watchIdle(unsigned seconds,void (*changed)(bool));
using PreviewAction=void (*)(GtkWindow*,sf::Preferences);
GtkWindow *showSettings(GtkWindow* parent,sf::Art playing,void (*play)(sf::Preferences,sf::Setting),
                        PreviewAction preview=nullptr);
int saverDelay(); // Zero when no Glimlow autostart entry is configured.
bool changeSaver(GtkWindow*,int minutes);
void checkUpdates(GtkWidget*,gpointer);
