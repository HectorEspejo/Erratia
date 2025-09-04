#ifndef MARKDOWN_PREVIEW_H
#define MARKDOWN_PREVIEW_H

#include "erratia.h"

gchar* markdown_to_html(const gchar *markdown_text);
void markdown_update_preview(EditorTab *tab);
void markdown_toggle_preview(EditorTab *tab);
void markdown_export_html(EditorTab *tab, const gchar *filename);

#endif