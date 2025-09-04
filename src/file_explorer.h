#ifndef FILE_EXPLORER_H
#define FILE_EXPLORER_H

#include "erratia.h"

// File explorer creation and management
GtkWidget* file_explorer_create(ErratiaWindow *window);
void file_explorer_open_folder(ErratiaWindow *window, const gchar *folder_path);
void file_explorer_close_folder(ErratiaWindow *window);
void file_explorer_refresh(ErratiaWindow *window);
void file_explorer_clear(ErratiaWindow *window);

// File operations
void file_explorer_create_file(ErratiaWindow *window);
void file_explorer_create_folder(ErratiaWindow *window);
void file_explorer_delete_item(ErratiaWindow *window);
void file_explorer_rename_item(ErratiaWindow *window);

// Event handlers
void file_explorer_on_item_activated(GtkTreeView *tree_view, GtkTreePath *path,
                                     GtkTreeViewColumn *column, gpointer user_data);
gboolean file_explorer_on_button_press(GtkWidget *widget, GdkEventButton *event,
                                       gpointer user_data);
void file_explorer_on_row_expanded(GtkTreeView *tree_view, GtkTreeIter *iter,
                                   GtkTreePath *path, gpointer user_data);

// Utility functions
gchar* file_explorer_get_selected_path(ErratiaWindow *window);
gboolean file_explorer_is_folder_open(ErratiaWindow *window);
void file_explorer_expand_all(ErratiaWindow *window);
void file_explorer_collapse_all(ErratiaWindow *window);

// File monitoring
void file_explorer_start_monitoring(ErratiaWindow *window);
void file_explorer_stop_monitoring(ErratiaWindow *window);

#endif