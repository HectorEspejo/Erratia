#ifndef TERMINAL_H
#define TERMINAL_H

#include "erratia.h"
#include <vte/vte.h>

// Terminal creation and management
GtkWidget* terminal_create(ErratiaWindow *window);
void terminal_init(ErratiaWindow *window);
void terminal_toggle(ErratiaWindow *window);
void terminal_show(ErratiaWindow *window);
void terminal_hide(ErratiaWindow *window);
void terminal_clear(ErratiaWindow *window);
void terminal_reset(ErratiaWindow *window);

// Terminal operations
void terminal_run_command(ErratiaWindow *window, const gchar *command);
void terminal_set_working_directory(ErratiaWindow *window, const gchar *path);
void terminal_copy(ErratiaWindow *window);
void terminal_paste(ErratiaWindow *window);

// Terminal tabs
void terminal_new_tab(ErratiaWindow *window);
void terminal_close_tab(ErratiaWindow *window);
void terminal_switch_tab(ErratiaWindow *window, gint tab_index);

// Terminal settings
void terminal_set_font(ErratiaWindow *window, const gchar *font_name);
void terminal_set_colors(ErratiaWindow *window);

#endif // TERMINAL_H