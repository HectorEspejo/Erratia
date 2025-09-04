#include "file_explorer.h"
#include "file_manager.h"
#include "editor.h"
#include "logger.h"
#include "window.h"
#include "markdown_toolbar.h"
#include <sys/stat.h>
#include <dirent.h>

// Column identifiers for the tree store
enum {
    COL_ICON,
    COL_NAME,
    COL_PATH,
    COL_IS_DIR,
    COL_LOADED,  // Has this directory been loaded?
    NUM_COLS
};

// File type icons
static const gchar* get_file_icon(const gchar *filename, gboolean is_dir) {
    if (is_dir) {
        return "folder";
    }
    
    // Check file extensions
    if (g_str_has_suffix(filename, ".c") || g_str_has_suffix(filename, ".cpp")) {
        return "text-x-csrc";
    } else if (g_str_has_suffix(filename, ".h") || g_str_has_suffix(filename, ".hpp")) {
        return "text-x-chdr";
    } else if (g_str_has_suffix(filename, ".py")) {
        return "text-x-python";
    } else if (g_str_has_suffix(filename, ".js")) {
        return "text-x-javascript";
    } else if (g_str_has_suffix(filename, ".md") || g_str_has_suffix(filename, ".markdown")) {
        return "text-x-markdown";
    } else if (g_str_has_suffix(filename, ".txt")) {
        return "text-x-generic";
    } else if (g_str_has_suffix(filename, ".xml") || g_str_has_suffix(filename, ".html")) {
        return "text-html";
    } else if (g_str_has_suffix(filename, ".json")) {
        return "application-json";
    } else if (g_str_has_suffix(filename, ".sh")) {
        return "text-x-script";
    }
    
    return "text-x-generic";
}

// Timer data structure for delayed single-click
typedef struct {
    ErratiaWindow *window;
    gchar *file_path;
    guint timer_id;
} SingleClickData;

// Global pointer for pending single-click action
static SingleClickData *pending_single_click = NULL;

// Forward declarations
static void populate_tree_store(GtkTreeStore *store, GtkTreeIter *parent, const gchar *path);
static gint compare_items(GtkTreeModel *model, GtkTreeIter *a, GtkTreeIter *b, gpointer user_data);
static void on_folder_changed(GFileMonitor *monitor, GFile *file, GFile *other_file,
                             GFileMonitorEvent event_type, gpointer user_data);
static void on_selection_changed(GtkTreeSelection *selection, gpointer user_data);
static gboolean on_single_click_timeout(gpointer user_data);

// Create the file explorer widget
GtkWidget* file_explorer_create(ErratiaWindow *window) {
    LOG_DEBUG("Creating file explorer");
    
    // Create the main container
    GtkWidget *container = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    
    // Create toolbar
    window->explorer_toolbar = gtk_toolbar_new();
    gtk_toolbar_set_style(GTK_TOOLBAR(window->explorer_toolbar), GTK_TOOLBAR_ICONS);
    gtk_toolbar_set_icon_size(GTK_TOOLBAR(window->explorer_toolbar), GTK_ICON_SIZE_SMALL_TOOLBAR);
    
    // New file button
    GtkToolItem *new_file_btn = gtk_tool_button_new(
        gtk_image_new_from_icon_name("document-new", GTK_ICON_SIZE_SMALL_TOOLBAR), "New File");
    gtk_tool_item_set_tooltip_text(new_file_btn, "Create New File");
    g_signal_connect_swapped(new_file_btn, "clicked", G_CALLBACK(file_explorer_create_file), window);
    gtk_toolbar_insert(GTK_TOOLBAR(window->explorer_toolbar), new_file_btn, -1);
    
    // New folder button
    GtkToolItem *new_folder_btn = gtk_tool_button_new(
        gtk_image_new_from_icon_name("folder-new", GTK_ICON_SIZE_SMALL_TOOLBAR), "New Folder");
    gtk_tool_item_set_tooltip_text(new_folder_btn, "Create New Folder");
    g_signal_connect_swapped(new_folder_btn, "clicked", G_CALLBACK(file_explorer_create_folder), window);
    gtk_toolbar_insert(GTK_TOOLBAR(window->explorer_toolbar), new_folder_btn, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(window->explorer_toolbar), gtk_separator_tool_item_new(), -1);
    
    // Refresh button
    GtkToolItem *refresh_btn = gtk_tool_button_new(
        gtk_image_new_from_icon_name("view-refresh", GTK_ICON_SIZE_SMALL_TOOLBAR), "Refresh");
    gtk_tool_item_set_tooltip_text(refresh_btn, "Refresh File Tree");
    g_signal_connect_swapped(refresh_btn, "clicked", G_CALLBACK(file_explorer_refresh), window);
    gtk_toolbar_insert(GTK_TOOLBAR(window->explorer_toolbar), refresh_btn, -1);
    
    // Collapse all button
    GtkToolItem *collapse_btn = gtk_tool_button_new(
        gtk_image_new_from_icon_name("zoom-out", GTK_ICON_SIZE_SMALL_TOOLBAR), "Collapse");
    gtk_tool_item_set_tooltip_text(collapse_btn, "Collapse All");
    g_signal_connect_swapped(collapse_btn, "clicked", G_CALLBACK(file_explorer_collapse_all), window);
    gtk_toolbar_insert(GTK_TOOLBAR(window->explorer_toolbar), collapse_btn, -1);
    
    gtk_box_pack_start(GTK_BOX(container), window->explorer_toolbar, FALSE, FALSE, 0);
    
    // Create scrolled window for tree view
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    
    // Create tree store and tree view
    GtkTreeStore *store = gtk_tree_store_new(NUM_COLS,
                                             G_TYPE_STRING,  // Icon
                                             G_TYPE_STRING,  // Name
                                             G_TYPE_STRING,  // Path
                                             G_TYPE_BOOLEAN, // Is directory
                                             G_TYPE_BOOLEAN);// Loaded
    
    // Set sort function
    gtk_tree_sortable_set_sort_func(GTK_TREE_SORTABLE(store), COL_NAME,
                                    compare_items, NULL, NULL);
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(store), COL_NAME,
                                         GTK_SORT_ASCENDING);
    
    window->file_explorer_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);
    
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(window->file_explorer_view), FALSE);
    
    // Create columns
    GtkCellRenderer *icon_renderer = gtk_cell_renderer_pixbuf_new();
    GtkCellRenderer *text_renderer = gtk_cell_renderer_text_new();
    
    GtkTreeViewColumn *column = gtk_tree_view_column_new();
    gtk_tree_view_column_pack_start(column, icon_renderer, FALSE);
    gtk_tree_view_column_pack_start(column, text_renderer, TRUE);
    gtk_tree_view_column_set_attributes(column, icon_renderer,
                                        "icon-name", COL_ICON, NULL);
    gtk_tree_view_column_set_attributes(column, text_renderer,
                                        "text", COL_NAME, NULL);
    
    gtk_tree_view_append_column(GTK_TREE_VIEW(window->file_explorer_view), column);
    
    // Connect signals
    g_signal_connect(window->file_explorer_view, "row-activated",
                    G_CALLBACK(file_explorer_on_item_activated), window);
    g_signal_connect(window->file_explorer_view, "button-press-event",
                    G_CALLBACK(file_explorer_on_button_press), window);
    g_signal_connect(window->file_explorer_view, "row-expanded",
                    G_CALLBACK(file_explorer_on_row_expanded), window);
    
    // Connect selection changed for single-click behavior
    GtkTreeSelection *selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(window->file_explorer_view));
    g_signal_connect(selection, "changed", G_CALLBACK(on_selection_changed), window);
    
    gtk_container_add(GTK_CONTAINER(scrolled), window->file_explorer_view);
    gtk_box_pack_start(GTK_BOX(container), scrolled, TRUE, TRUE, 0);
    
    gtk_widget_show_all(container);
    
    return container;
}

// Open and display a folder tree
void file_explorer_open_folder(ErratiaWindow *window, const gchar *folder_path) {
    if (!folder_path || !g_file_test(folder_path, G_FILE_TEST_IS_DIR)) {
        LOG_ERROR("Invalid folder path: %s", folder_path ? folder_path : "NULL");
        return;
    }
    
    LOG_INFO("Opening folder: %s", folder_path);
    
    // Clear existing tree
    file_explorer_clear(window);
    
    // Store current folder path
    if (window->current_folder_path) {
        g_free(window->current_folder_path);
    }
    window->current_folder_path = g_strdup(folder_path);
    window->folder_view_active = TRUE;
    
    // Get tree store
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(window->file_explorer_view));
    GtkTreeStore *store = GTK_TREE_STORE(model);
    
    // Populate the tree
    populate_tree_store(store, NULL, folder_path);
    
    // Start monitoring
    file_explorer_start_monitoring(window);
    
    // Update window title
    gchar *folder_name = g_path_get_basename(folder_path);
    gchar *title = g_strdup_printf("%s - %s", folder_name, APP_NAME);
    gtk_window_set_title(GTK_WINDOW(window->window), title);
    g_free(folder_name);
    g_free(title);
    
    LOG_DEBUG("Folder opened successfully");
}

// Close the current folder
void file_explorer_close_folder(ErratiaWindow *window) {
    LOG_INFO("Closing folder");
    
    file_explorer_stop_monitoring(window);
    file_explorer_clear(window);
    
    if (window->current_folder_path) {
        g_free(window->current_folder_path);
        window->current_folder_path = NULL;
    }
    
    window->folder_view_active = FALSE;
    gtk_window_set_title(GTK_WINDOW(window->window), APP_NAME);
}

// Refresh the tree view
void file_explorer_refresh(ErratiaWindow *window) {
    if (!window->current_folder_path) {
        return;
    }
    
    LOG_DEBUG("Refreshing file explorer");
    
    // Save expanded state
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(window->file_explorer_view));
    GtkTreePath *cursor_path = NULL;
    GtkTreeViewColumn *focus_column = NULL;
    gtk_tree_view_get_cursor(GTK_TREE_VIEW(window->file_explorer_view), &cursor_path, &focus_column);
    
    // Reload folder
    gchar *path = g_strdup(window->current_folder_path);
    file_explorer_open_folder(window, path);
    g_free(path);
    
    // Restore cursor if possible
    if (cursor_path) {
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(window->file_explorer_view),
                                 cursor_path, focus_column, FALSE);
        gtk_tree_path_free(cursor_path);
    }
}

// Clear the tree view
void file_explorer_clear(ErratiaWindow *window) {
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(window->file_explorer_view));
    if (model) {
        GtkTreeStore *store = GTK_TREE_STORE(model);
        gtk_tree_store_clear(store);
    }
}

// Populate tree store with directory contents
static void populate_tree_store(GtkTreeStore *store, GtkTreeIter *parent, const gchar *path) {
    DIR *dir = opendir(path);
    if (!dir) {
        LOG_ERROR("Failed to open directory: %s", path);
        return;
    }
    
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        // Skip . and .. and hidden files
        if (entry->d_name[0] == '.') {
            continue;
        }
        
        gchar *full_path = g_build_filename(path, entry->d_name, NULL);
        struct stat file_stat;
        
        if (stat(full_path, &file_stat) == 0) {
            gboolean is_dir = S_ISDIR(file_stat.st_mode);
            
            GtkTreeIter iter;
            gtk_tree_store_append(store, &iter, parent);
            gtk_tree_store_set(store, &iter,
                              COL_ICON, get_file_icon(entry->d_name, is_dir),
                              COL_NAME, entry->d_name,
                              COL_PATH, full_path,
                              COL_IS_DIR, is_dir,
                              COL_LOADED, FALSE,
                              -1);
            
            // For directories, add a dummy child to show expand arrow
            if (is_dir) {
                GtkTreeIter dummy;
                gtk_tree_store_append(store, &dummy, &iter);
                gtk_tree_store_set(store, &dummy,
                                  COL_NAME, "Loading...",
                                  -1);
            }
        }
        
        g_free(full_path);
    }
    
    closedir(dir);
}

// Compare function for sorting (folders first, then alphabetical)
static gint compare_items(GtkTreeModel *model, GtkTreeIter *a, GtkTreeIter *b, gpointer user_data) {
    gboolean is_dir_a, is_dir_b;
    gchar *name_a, *name_b;
    gint result;
    
    gtk_tree_model_get(model, a,
                      COL_IS_DIR, &is_dir_a,
                      COL_NAME, &name_a,
                      -1);
    gtk_tree_model_get(model, b,
                      COL_IS_DIR, &is_dir_b,
                      COL_NAME, &name_b,
                      -1);
    
    // Folders come first
    if (is_dir_a && !is_dir_b) {
        result = -1;
    } else if (!is_dir_a && is_dir_b) {
        result = 1;
    } else {
        // Both are folders or both are files - sort alphabetically
        result = g_strcmp0(name_a, name_b);
    }
    
    g_free(name_a);
    g_free(name_b);
    
    return result;
}

// Handle item activation (double-click) - always opens in new tab
void file_explorer_on_item_activated(GtkTreeView *tree_view, GtkTreePath *path,
                                     GtkTreeViewColumn *column, gpointer user_data) {
    LOG_DEBUG("=== DOUBLE-CLICK EVENT TRIGGERED ===");
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    GtkTreeModel *model = gtk_tree_view_get_model(tree_view);
    GtkTreeIter iter;
    
    // Cancel any pending single-click action since this is a double-click
    if (pending_single_click) {
        LOG_DEBUG("Cancelling pending single-click (timer_id=%d)", pending_single_click->timer_id);
        if (pending_single_click->timer_id > 0) {
            g_source_remove(pending_single_click->timer_id);
        }
        g_free(pending_single_click->file_path);
        g_free(pending_single_click);
        pending_single_click = NULL;
    } else {
        LOG_DEBUG("No pending single-click to cancel");
    }
    
    if (gtk_tree_model_get_iter(model, &iter, path)) {
        gchar *file_path;
        gboolean is_dir;
        
        gtk_tree_model_get(model, &iter,
                          COL_PATH, &file_path,
                          COL_IS_DIR, &is_dir,
                          -1);
        
        if (!is_dir && file_path) {
            // Always create a new tab for double-click
            LOG_INFO("Double-click: Opening file in new tab: %s", file_path);
            
            // Count tabs before
            gint tabs_before = g_list_length(window->tabs);
            gint notebook_pages_before = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->notebook));
            LOG_DEBUG("Before creating tab: %d tabs in list, %d notebook pages", tabs_before, notebook_pages_before);
            
            // For double-click, ALWAYS create a new tab
            // Don't check if file is already open - allow multiple tabs of same file
            file_new(window);
            
            // Count tabs after
            gint tabs_after = g_list_length(window->tabs);
            gint notebook_pages_after = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->notebook));
            LOG_DEBUG("After file_new: %d tabs in list, %d notebook pages", tabs_after, notebook_pages_after);
            
            if (tabs_after > tabs_before) {
                LOG_DEBUG("SUCCESS: New tab created");
            } else {
                LOG_ERROR("FAILED: file_new() did not create a new tab!");
            }
            
            EditorTab *tab = file_get_current_tab(window);
            if (tab) {
                LOG_DEBUG("Got current tab, loading file: %s", file_path);
                editor_load_file(tab, file_path);
                
                // Update tab label
                gint page_num = gtk_notebook_get_current_page(GTK_NOTEBOOK(window->notebook));
                GtkWidget *tab_label = gtk_notebook_get_tab_label(GTK_NOTEBOOK(window->notebook),
                                                                  gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->notebook), page_num));
                if (GTK_IS_BOX(tab_label)) {
                    GList *children = gtk_container_get_children(GTK_CONTAINER(tab_label));
                    if (children) {
                        GtkWidget *label = GTK_WIDGET(children->data);
                        if (GTK_IS_LABEL(label)) {
                            gchar *basename = g_path_get_basename(file_path);
                            gtk_label_set_text(GTK_LABEL(label), basename);
                            g_free(basename);
                        }
                        g_list_free(children);
                    }
                }
                
                window_update_title(window, file_path);
                
                // Update markdown toolbar visibility based on file type
                markdown_toolbar_update_state(window);
            }
        }
        
        g_free(file_path);
    }
}

// Handle button press events (single-click and right-click)
gboolean file_explorer_on_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // For single click, let's check if it's really a single click, not part of double-click
    if (event->button == 1 && event->type == GDK_BUTTON_PRESS) {
        // Don't handle single clicks here - let row-activated handle double-clicks
        // and we'll add a selection-changed handler for single clicks
        return FALSE; // Allow default handling
    }
    else if (event->button == 1 && event->type == GDK_2BUTTON_PRESS) {
        // This is a double-click, let row-activated handle it
        return FALSE;
    }
    else if (event->button == 3 && event->type == GDK_BUTTON_PRESS) {
        // Right-click - show context menu
        if (!window->explorer_context_menu) {
            // Create context menu
            window->explorer_context_menu = gtk_menu_new();
            
            GtkWidget *new_file = gtk_menu_item_new_with_label("New File");
            g_signal_connect_swapped(new_file, "activate", G_CALLBACK(file_explorer_create_file), window);
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu), new_file);
            
            GtkWidget *new_folder = gtk_menu_item_new_with_label("New Folder");
            g_signal_connect_swapped(new_folder, "activate", G_CALLBACK(file_explorer_create_folder), window);
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu), new_folder);
            
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu),
                                gtk_separator_menu_item_new());
            
            GtkWidget *rename = gtk_menu_item_new_with_label("Rename");
            g_signal_connect_swapped(rename, "activate", G_CALLBACK(file_explorer_rename_item), window);
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu), rename);
            
            GtkWidget *delete = gtk_menu_item_new_with_label("Delete");
            g_signal_connect_swapped(delete, "activate", G_CALLBACK(file_explorer_delete_item), window);
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu), delete);
            
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu),
                                gtk_separator_menu_item_new());
            
            GtkWidget *refresh = gtk_menu_item_new_with_label("Refresh");
            g_signal_connect_swapped(refresh, "activate", G_CALLBACK(file_explorer_refresh), window);
            gtk_menu_shell_append(GTK_MENU_SHELL(window->explorer_context_menu), refresh);
            
            gtk_widget_show_all(window->explorer_context_menu);
        }
        
        // Select the item under cursor
        GtkTreePath *path;
        if (gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(widget),
                                          event->x, event->y,
                                          &path, NULL, NULL, NULL)) {
            gtk_tree_view_set_cursor(GTK_TREE_VIEW(widget), path, NULL, FALSE);
            gtk_tree_path_free(path);
        }
        
        gtk_menu_popup_at_pointer(GTK_MENU(window->explorer_context_menu), (GdkEvent *)event);
        
        return TRUE;
    }
    
    return FALSE;
}

// Handle row expansion (lazy loading)
void file_explorer_on_row_expanded(GtkTreeView *tree_view, GtkTreeIter *iter,
                                   GtkTreePath *path, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    GtkTreeModel *model = gtk_tree_view_get_model(tree_view);
    GtkTreeStore *store = GTK_TREE_STORE(model);
    
    gboolean loaded;
    gchar *dir_path;
    
    gtk_tree_model_get(model, iter,
                      COL_PATH, &dir_path,
                      COL_LOADED, &loaded,
                      -1);
    
    if (!loaded && dir_path) {
        // Remove dummy child
        GtkTreeIter child;
        if (gtk_tree_model_iter_children(model, &child, iter)) {
            gtk_tree_store_remove(store, &child);
        }
        
        // Load directory contents
        populate_tree_store(store, iter, dir_path);
        
        // Mark as loaded
        gtk_tree_store_set(store, iter, COL_LOADED, TRUE, -1);
    }
    
    g_free(dir_path);
}

// File operation functions
void file_explorer_create_file(ErratiaWindow *window) {
    if (!window->current_folder_path) {
        return;
    }
    
    // Create dialog
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Create New File",
                                                    GTK_WINDOW(window->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Create", GTK_RESPONSE_OK,
                                                    NULL);
    
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "filename.txt");
    gtk_container_add(GTK_CONTAINER(content), entry);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *filename = gtk_entry_get_text(GTK_ENTRY(entry));
        
        if (filename && strlen(filename) > 0) {
            // Get selected directory or use root
            gchar *parent_path = file_explorer_get_selected_path(window);
            if (!parent_path || !g_file_test(parent_path, G_FILE_TEST_IS_DIR)) {
                g_free(parent_path);
                parent_path = g_strdup(window->current_folder_path);
            }
            
            gchar *full_path = g_build_filename(parent_path, filename, NULL);
            
            // Create the file
            FILE *f = fopen(full_path, "w");
            if (f) {
                fclose(f);
                LOG_INFO("Created file: %s", full_path);
                
                // Refresh the tree
                file_explorer_refresh(window);
                
                // Open the new file
                file_new(window);
                EditorTab *tab = file_get_current_tab(window);
                if (tab) {
                    editor_load_file(tab, full_path);
                }
            } else {
                LOG_ERROR("Failed to create file: %s", full_path);
                window_show_message(window, "Failed to create file");
            }
            
            g_free(full_path);
            g_free(parent_path);
        }
    }
    
    gtk_widget_destroy(dialog);
}

void file_explorer_create_folder(ErratiaWindow *window) {
    if (!window->current_folder_path) {
        return;
    }
    
    // Create dialog
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Create New Folder",
                                                    GTK_WINDOW(window->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Create", GTK_RESPONSE_OK,
                                                    NULL);
    
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "folder_name");
    gtk_container_add(GTK_CONTAINER(content), entry);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *foldername = gtk_entry_get_text(GTK_ENTRY(entry));
        
        if (foldername && strlen(foldername) > 0) {
            // Get selected directory or use root
            gchar *parent_path = file_explorer_get_selected_path(window);
            if (!parent_path || !g_file_test(parent_path, G_FILE_TEST_IS_DIR)) {
                g_free(parent_path);
                parent_path = g_strdup(window->current_folder_path);
            }
            
            gchar *full_path = g_build_filename(parent_path, foldername, NULL);
            
            // Create the directory
            if (g_mkdir(full_path, 0755) == 0) {
                LOG_INFO("Created folder: %s", full_path);
                file_explorer_refresh(window);
            } else {
                LOG_ERROR("Failed to create folder: %s", full_path);
                window_show_message(window, "Failed to create folder");
            }
            
            g_free(full_path);
            g_free(parent_path);
        }
    }
    
    gtk_widget_destroy(dialog);
}

void file_explorer_delete_item(ErratiaWindow *window) {
    gchar *path = file_explorer_get_selected_path(window);
    if (!path) {
        return;
    }
    
    gchar *basename = g_path_get_basename(path);
    gchar *msg = g_strdup_printf("Are you sure you want to delete '%s'?", basename);
    
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window->window),
                                               GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                               GTK_MESSAGE_QUESTION,
                                               GTK_BUTTONS_YES_NO,
                                               "%s", msg);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_YES) {
        if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
            // Remove directory (must be empty)
            if (g_rmdir(path) == 0) {
                LOG_INFO("Deleted folder: %s", path);
                file_explorer_refresh(window);
            } else {
                window_show_message(window, "Cannot delete non-empty folder");
            }
        } else {
            // Remove file
            if (g_remove(path) == 0) {
                LOG_INFO("Deleted file: %s", path);
                file_explorer_refresh(window);
            } else {
                window_show_message(window, "Failed to delete file");
            }
        }
    }
    
    gtk_widget_destroy(dialog);
    g_free(msg);
    g_free(basename);
    g_free(path);
}

void file_explorer_rename_item(ErratiaWindow *window) {
    gchar *old_path = file_explorer_get_selected_path(window);
    if (!old_path) {
        return;
    }
    
    gchar *old_name = g_path_get_basename(old_path);
    
    // Create dialog
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Rename",
                                                    GTK_WINDOW(window->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Rename", GTK_RESPONSE_OK,
                                                    NULL);
    
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), old_name);
    gtk_container_add(GTK_CONTAINER(content), entry);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *new_name = gtk_entry_get_text(GTK_ENTRY(entry));
        
        if (new_name && strlen(new_name) > 0 && g_strcmp0(new_name, old_name) != 0) {
            gchar *parent = g_path_get_dirname(old_path);
            gchar *new_path = g_build_filename(parent, new_name, NULL);
            
            if (g_rename(old_path, new_path) == 0) {
                LOG_INFO("Renamed: %s -> %s", old_path, new_path);
                file_explorer_refresh(window);
            } else {
                window_show_message(window, "Failed to rename");
            }
            
            g_free(new_path);
            g_free(parent);
        }
    }
    
    gtk_widget_destroy(dialog);
    g_free(old_name);
    g_free(old_path);
}

// Utility functions
gchar* file_explorer_get_selected_path(ErratiaWindow *window) {
    GtkTreeSelection *selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(window->file_explorer_view));
    GtkTreeModel *model;
    GtkTreeIter iter;
    
    if (gtk_tree_selection_get_selected(selection, &model, &iter)) {
        gchar *path;
        gtk_tree_model_get(model, &iter, COL_PATH, &path, -1);
        return path;
    }
    
    return NULL;
}

gboolean file_explorer_is_folder_open(ErratiaWindow *window) {
    return window->folder_view_active && window->current_folder_path != NULL;
}

void file_explorer_expand_all(ErratiaWindow *window) {
    gtk_tree_view_expand_all(GTK_TREE_VIEW(window->file_explorer_view));
}

void file_explorer_collapse_all(ErratiaWindow *window) {
    gtk_tree_view_collapse_all(GTK_TREE_VIEW(window->file_explorer_view));
}

// File monitoring
void file_explorer_start_monitoring(ErratiaWindow *window) {
    if (!window->current_folder_path) {
        return;
    }
    
    // Stop existing monitor
    file_explorer_stop_monitoring(window);
    
    GFile *folder = g_file_new_for_path(window->current_folder_path);
    window->folder_monitor = g_file_monitor_directory(folder,
                                                      G_FILE_MONITOR_NONE,
                                                      NULL, NULL);
    
    if (window->folder_monitor) {
        g_signal_connect(window->folder_monitor, "changed",
                        G_CALLBACK(on_folder_changed), window);
        LOG_DEBUG("Started monitoring folder: %s", window->current_folder_path);
    }
    
    g_object_unref(folder);
}

void file_explorer_stop_monitoring(ErratiaWindow *window) {
    if (window->folder_monitor) {
        g_file_monitor_cancel(window->folder_monitor);
        g_object_unref(window->folder_monitor);
        window->folder_monitor = NULL;
        LOG_DEBUG("Stopped folder monitoring");
    }
}

static void on_folder_changed(GFileMonitor *monitor, GFile *file, GFile *other_file,
                             GFileMonitorEvent event_type, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    switch (event_type) {
        case G_FILE_MONITOR_EVENT_CREATED:
        case G_FILE_MONITOR_EVENT_DELETED:
        case G_FILE_MONITOR_EVENT_MOVED:
            // Refresh the tree after a short delay to batch multiple changes
            g_timeout_add(500, (GSourceFunc)file_explorer_refresh, window);
            break;
        default:
            break;
    }
}

// Timer callback for delayed single-click action
static gboolean on_single_click_timeout(gpointer user_data) {
    SingleClickData *data = (SingleClickData *)user_data;
    
    if (data && data->file_path) {
        // Execute single-click action: open file in current tab
        LOG_INFO("Single-click (delayed): Opening file in current tab: %s", data->file_path);
        
        EditorTab *tab = file_get_current_tab(data->window);
        if (tab) {
            editor_load_file(tab, data->file_path);
            
            // Update tab label
            gint page_num = gtk_notebook_get_current_page(GTK_NOTEBOOK(data->window->notebook));
            GtkWidget *tab_label = gtk_notebook_get_tab_label(GTK_NOTEBOOK(data->window->notebook),
                                                              gtk_notebook_get_nth_page(GTK_NOTEBOOK(data->window->notebook), page_num));
            if (GTK_IS_BOX(tab_label)) {
                GList *children = gtk_container_get_children(GTK_CONTAINER(tab_label));
                if (children) {
                    GtkWidget *label = GTK_WIDGET(children->data);
                    if (GTK_IS_LABEL(label)) {
                        gchar *basename = g_path_get_basename(data->file_path);
                        gtk_label_set_text(GTK_LABEL(label), basename);
                        g_free(basename);
                    }
                    g_list_free(children);
                }
            }
            
            window_update_title(data->window, data->file_path);
            
            // Update markdown toolbar visibility based on file type
            markdown_toolbar_update_state(data->window);
        }
    }
    
    // Clean up
    if (pending_single_click) {
        g_free(pending_single_click->file_path);
        g_free(pending_single_click);
        pending_single_click = NULL;
    }
    
    return FALSE; // Don't repeat
}

// Handle selection changed (single-click behavior with delay)
static void on_selection_changed(GtkTreeSelection *selection, gpointer user_data) {
    LOG_DEBUG("=== SELECTION CHANGED EVENT ===");
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    GtkTreeModel *model;
    GtkTreeIter iter;
    
    // Cancel any pending single-click action
    if (pending_single_click) {
        LOG_DEBUG("Cancelling previous pending single-click (timer_id=%d)", pending_single_click->timer_id);
        if (pending_single_click->timer_id > 0) {
            g_source_remove(pending_single_click->timer_id);
        }
        g_free(pending_single_click->file_path);
        g_free(pending_single_click);
        pending_single_click = NULL;
    }
    
    if (gtk_tree_selection_get_selected(selection, &model, &iter)) {
        gchar *file_path;
        gboolean is_dir;
        
        gtk_tree_model_get(model, &iter,
                          COL_PATH, &file_path,
                          COL_IS_DIR, &is_dir,
                          -1);
        
        if (!is_dir && file_path) {
            // Schedule single-click action with a delay
            // This delay allows double-click to cancel it
            pending_single_click = g_malloc(sizeof(SingleClickData));
            pending_single_click->window = window;
            pending_single_click->file_path = g_strdup(file_path);
            pending_single_click->timer_id = g_timeout_add(250, on_single_click_timeout, pending_single_click);
            LOG_DEBUG("Scheduled single-click timer (id=%d) for: %s", pending_single_click->timer_id, file_path);
        } else {
            LOG_DEBUG("Selected item is a directory or null path, no action");
        }
        
        g_free(file_path);
    }
}