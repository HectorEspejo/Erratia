#ifndef TAGS_H
#define TAGS_H

#include "erratia.h"

void tags_init_db(ErratiaWindow *window);
void tags_add_tag(ErratiaWindow *window, const gchar *filename, const gchar *tag);
void tags_remove_tag(ErratiaWindow *window, const gchar *filename, const gchar *tag);
GList* tags_get_file_tags(ErratiaWindow *window, const gchar *filename);
GList* tags_get_all_tags(ErratiaWindow *window);
GList* tags_find_files_by_tag(ErratiaWindow *window, const gchar *tag);
void tags_update_view(ErratiaWindow *window);

#endif