#ifndef SEARCH_REPLACE_H
#define SEARCH_REPLACE_H

#include "erratia.h"

void search_show_bar(ErratiaWindow *window);
void search_hide_bar(ErratiaWindow *window);
void search_find_next(ErratiaWindow *window);
void search_find_previous(ErratiaWindow *window);
void search_replace(ErratiaWindow *window);
void search_replace_all(ErratiaWindow *window);
void search_set_regex_mode(ErratiaWindow *window, gboolean regex);
void search_init_buffer_tags(GtkSourceBuffer *buffer);
void on_search_entry_changed(GtkSearchEntry *entry, gpointer user_data);

#endif