#ifndef ERRATIA_H
#define ERRATIA_H

#include <gtk/gtk.h>
#include <gtksourceview/gtksource.h>
#include <webkit2/webkit2.h>
#include <sqlite3.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define APP_NAME "Erratia"
#define APP_VERSION "1.0"
#define MAX_RECENT_FILES 10

typedef struct {
    GtkWidget *window;
    GtkWidget *notebook;
    GtkWidget *statusbar;
    GtkWidget *search_bar;
    GtkWidget *search_entry;
    GtkWidget *replace_entry;
    GtkWidget *sidebar;
    GtkWidget *sidebar_stack;
    GtkWidget *file_explorer_view;
    GtkWidget *explorer_toolbar;
    GtkWidget *explorer_context_menu;
    GtkWidget *outline_view;
    GtkWidget *tag_view;
    GtkWidget *tag_entry;
    GtkWidget *current_file_tags_label;
    GtkWidget *markdown_toolbar;
    GtkWidget *markdown_context_menu;
    GtkWidget *main_vpaned;          // Vertical paned for editor/terminal split
    GtkWidget *terminal_panel;        // Container for terminal
    GtkWidget *terminal_notebook;     // Notebook for multiple terminals
    gchar *terminal_working_dir;      // Current working directory for terminals
    gboolean terminal_visible;        // Terminal visibility state
    GList *tabs;
    gchar *current_folder_path;
    GFileMonitor *folder_monitor;
    gboolean distraction_free;
    gboolean markdown_preview_mode;
    gboolean is_markdown_file;
    gboolean folder_view_active;
    sqlite3 *tag_db;
} ErratiaWindow;

typedef struct {
    GtkWidget *scrolled_window;
    GtkWidget *source_view;
    GtkWidget *webview;
    GtkWidget *paned;
    GtkSourceBuffer *buffer;
    gchar *filename;
    gboolean modified;
    gboolean preview_mode;
    GtkWidget *tab_label;    // Reference to the tab's label widget
    GtkWidget *tab_box;      // Reference to the tab's container box
} EditorTab;

#endif