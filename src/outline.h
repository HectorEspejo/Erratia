#ifndef OUTLINE_H
#define OUTLINE_H

#include "erratia.h"

void outline_update(ErratiaWindow *window, const gchar *text);
void outline_clear(ErratiaWindow *window);
void outline_on_row_activated(GtkTreeView *tree_view, GtkTreePath *path, 
                              GtkTreeViewColumn *column, gpointer user_data);

#endif