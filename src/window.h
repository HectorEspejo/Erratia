#ifndef WINDOW_H
#define WINDOW_H

#include "erratia.h"

ErratiaWindow* window_create(GtkApplication *app);
void window_destroy(ErratiaWindow *window);
void window_toggle_distraction_free(ErratiaWindow *window);
void window_update_title(ErratiaWindow *window, const gchar *filename);
void window_update_statusbar(ErratiaWindow *window, gint line, gint column);
void window_show_message(ErratiaWindow *window, const gchar *message);

#endif