#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include "erratia.h"

void file_manager_init(ErratiaWindow *window);
void file_new(ErratiaWindow *window);
void file_open(ErratiaWindow *window);
void file_save(ErratiaWindow *window);
void file_save_as(ErratiaWindow *window);
void file_close_tab(ErratiaWindow *window, gint tab_index);
EditorTab* file_get_current_tab(ErratiaWindow *window);
void file_add_to_recent(const gchar *filename);
void file_update_tab_label(EditorTab *tab);
gboolean file_has_unsaved_changes(ErratiaWindow *window);
gint file_save_all_modified(ErratiaWindow *window);

#endif