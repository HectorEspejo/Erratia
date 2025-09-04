#ifndef EDITOR_H
#define EDITOR_H

#include "erratia.h"

EditorTab* editor_create_tab(ErratiaWindow *window);
void editor_destroy_tab(EditorTab *tab);
void editor_load_file(EditorTab *tab, const gchar *filename);
void editor_save_file(EditorTab *tab, const gchar *filename);
void editor_set_language(EditorTab *tab, const gchar *language_id);
void editor_toggle_preview(EditorTab *tab);
void editor_update_preview(EditorTab *tab);
GtkSourceView* editor_get_source_view(EditorTab *tab);
gboolean editor_is_modified(EditorTab *tab);

#endif