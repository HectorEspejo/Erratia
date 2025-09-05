#include "file_manager.h"
#include "editor.h"
#include "window.h"
#include "logger.h"
#include "markdown_toolbar.h"

static void on_new_activate(GtkMenuItem *menuitem, gpointer user_data);
static void on_open_activate(GtkMenuItem *menuitem, gpointer user_data);
static void on_save_activate(GtkMenuItem *menuitem, gpointer user_data);
static void on_save_as_activate(GtkMenuItem *menuitem, gpointer user_data);
static void on_close_tab_clicked(GtkButton *button, gpointer user_data);

void file_manager_init(ErratiaWindow *window) {
    LOG_DEBUG("Initializing file manager");
    file_new(window);
    LOG_INFO("File manager initialized with new tab");
}

void file_new(ErratiaWindow *window) {
    LOG_INFO("=== FILE_NEW CALLED ===");
    LOG_DEBUG("Window: %p, Notebook: %p", window, window->notebook);
    
    EditorTab *tab = editor_create_tab(window);
    if (!tab) {
        LOG_ERROR("Failed to create editor tab!");
        return;
    }
    LOG_DEBUG("Editor tab created successfully");
    
    GtkWidget *tab_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *tab_label = gtk_label_new("Untitled");
    GtkWidget *close_button = gtk_button_new();
    
    // Store references in the tab structure
    tab->tab_label = tab_label;
    tab->tab_box = tab_box;
    
    GtkWidget *close_image = gtk_image_new_from_icon_name("window-close", GTK_ICON_SIZE_MENU);
    gtk_button_set_image(GTK_BUTTON(close_button), close_image);
    gtk_button_set_relief(GTK_BUTTON(close_button), GTK_RELIEF_NONE);
    
    gtk_box_pack_start(GTK_BOX(tab_box), tab_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(tab_box), close_button, FALSE, FALSE, 0);
    gtk_widget_show_all(tab_box);
    
    gint page_num = gtk_notebook_append_page(GTK_NOTEBOOK(window->notebook), tab->paned, tab_box);
    LOG_DEBUG("gtk_notebook_append_page returned: %d", page_num);
    
    if (page_num == -1) {
        LOG_ERROR("Failed to append page to notebook!");
        return;
    }
    
    gtk_notebook_set_current_page(GTK_NOTEBOOK(window->notebook), page_num);
    LOG_DEBUG("Set current page to: %d", page_num);
    
    g_signal_connect(close_button, "clicked", G_CALLBACK(on_close_tab_clicked), window);
    
    window->tabs = g_list_append(window->tabs, tab);
    
    gtk_widget_grab_focus(tab->source_view);
    LOG_DEBUG("New tab created successfully, total tabs: %d, notebook pages: %d", 
              g_list_length(window->tabs), gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->notebook)));
    
    // Hide markdown toolbar for new untitled files
    markdown_toolbar_update_state(window);
}

void file_open(ErratiaWindow *window) {
    LOG_INFO("Opening file dialog");
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Open File",
                                                    GTK_WINDOW(window->window),
                                                    GTK_FILE_CHOOSER_ACTION_OPEN,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Open", GTK_RESPONSE_ACCEPT,
                                                    NULL);
    
    GtkFileFilter *filter_all = gtk_file_filter_new();
    gtk_file_filter_set_name(filter_all, "All Files");
    gtk_file_filter_add_pattern(filter_all, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter_all);
    
    GtkFileFilter *filter_text = gtk_file_filter_new();
    gtk_file_filter_set_name(filter_text, "Text Files");
    gtk_file_filter_add_mime_type(filter_text, "text/plain");
    gtk_file_filter_add_pattern(filter_text, "*.txt");
    gtk_file_filter_add_pattern(filter_text, "*.md");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter_text);
    
    GtkFileFilter *filter_code = gtk_file_filter_new();
    gtk_file_filter_set_name(filter_code, "Source Code");
    gtk_file_filter_add_pattern(filter_code, "*.c");
    gtk_file_filter_add_pattern(filter_code, "*.h");
    gtk_file_filter_add_pattern(filter_code, "*.cpp");
    gtk_file_filter_add_pattern(filter_code, "*.py");
    gtk_file_filter_add_pattern(filter_code, "*.js");
    gtk_file_filter_add_pattern(filter_code, "*.java");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter_code);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        gchar *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        LOG_INFO("User selected file: %s", filename);
        
        EditorTab *tab = file_get_current_tab(window);
        if (!tab || tab->modified || tab->filename) {
            LOG_DEBUG("Creating new tab for file");
            file_new(window);
            tab = file_get_current_tab(window);
        }
        
        editor_load_file(tab, filename);
        logger_log_file_operation("open", filename, TRUE);
        
        // Update tab label using our new function
        file_update_tab_label(tab);
        
        window_update_title(window, filename);
        file_add_to_recent(filename);
        LOG_DEBUG("File added to recent files list");
        
        // Update markdown toolbar visibility based on file type
        markdown_toolbar_update_state(window);
        
        // Switch to Outline/Tags view when opening a file
        if (window->sidebar_stack) {
            gtk_stack_set_visible_child_name(GTK_STACK(window->sidebar_stack), "outline-tags");
            window->folder_view_active = FALSE;
        }
        
        g_free(filename);
    } else {
        LOG_DEBUG("File open dialog cancelled");
    }
    
    gtk_widget_destroy(dialog);
}

void file_save(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) {
        LOG_WARNING("No active tab to save");
        return;
    }
    
    if (tab->filename) {
        LOG_INFO("Saving file: %s", tab->filename);
        editor_save_file(tab, tab->filename);
        file_update_tab_label(tab);  // Update label to remove modification dot
        window_show_message(window, "File saved");
        logger_log_file_operation("save", tab->filename, TRUE);
    } else {
        LOG_DEBUG("No filename set, opening save as dialog");
        file_save_as(window);
    }
}

void file_save_as(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) {
        LOG_WARNING("No active tab to save");
        return;
    }
    
    LOG_INFO("Opening save as dialog");
    
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Save File",
                                                    GTK_WINDOW(window->window),
                                                    GTK_FILE_CHOOSER_ACTION_SAVE,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Save", GTK_RESPONSE_ACCEPT,
                                                    NULL);
    
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dialog), TRUE);
    
    if (tab->filename) {
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dialog), tab->filename);
    } else {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), "Untitled.txt");
    }
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        gchar *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        LOG_INFO("Saving file as: %s", filename);
        editor_save_file(tab, filename);
        logger_log_file_operation("save as", filename, TRUE);
        
        // Update tab label using our new function
        file_update_tab_label(tab);
        
        window_update_title(window, filename);
        file_add_to_recent(filename);
        window_show_message(window, "File saved");
        LOG_DEBUG("File saved successfully");
        
        g_free(filename);
    } else {
        LOG_DEBUG("Save as dialog cancelled");
    }
    
    gtk_widget_destroy(dialog);
}

void file_close_tab(ErratiaWindow *window, gint tab_index) {
    LOG_INFO("Closing tab at index: %d", tab_index);
    EditorTab *tab = g_list_nth_data(window->tabs, tab_index);
    if (!tab) {
        LOG_WARNING("Tab not found at index: %d", tab_index);
        return;
    }
    
    if (editor_is_modified(tab)) {
        GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window->window),
                                                  GTK_DIALOG_MODAL,
                                                  GTK_MESSAGE_QUESTION,
                                                  GTK_BUTTONS_NONE,
                                                  "Save changes to document before closing?");
        
        gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                             "_Save", GTK_RESPONSE_YES,
                             "_Discard", GTK_RESPONSE_NO,
                             "_Cancel", GTK_RESPONSE_CANCEL,
                             NULL);
        
        gint response = gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        
        if (response == GTK_RESPONSE_YES) {
            file_save(window);
        } else if (response == GTK_RESPONSE_CANCEL) {
            return;
        }
    }
    
    gtk_notebook_remove_page(GTK_NOTEBOOK(window->notebook), tab_index);
    window->tabs = g_list_remove(window->tabs, tab);
    editor_destroy_tab(tab);
    
    if (gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->notebook)) == 0) {
        file_new(window);
    }
}

EditorTab* file_get_current_tab(ErratiaWindow *window) {
    gint page_num = gtk_notebook_get_current_page(GTK_NOTEBOOK(window->notebook));
    if (page_num < 0) return NULL;
    
    return g_list_nth_data(window->tabs, page_num);
}

void file_add_to_recent(const gchar *filename) {
    GtkRecentManager *recent_manager = gtk_recent_manager_get_default();
    gchar *uri = g_filename_to_uri(filename, NULL, NULL);
    
    if (uri) {
        gtk_recent_manager_add_item(recent_manager, uri);
        g_free(uri);
    }
}

void file_update_tab_label(EditorTab *tab) {
    if (!tab || !tab->tab_label) {
        return;
    }
    
    const gchar *filename = tab->filename;
    gchar *label_text;
    
    if (!filename) {
        if (tab->modified) {
            label_text = g_strdup("• Untitled");
        } else {
            label_text = g_strdup("Untitled");
        }
    } else {
        gchar *basename = g_path_get_basename(filename);
        if (tab->modified) {
            label_text = g_strdup_printf("• %s", basename);
        } else {
            label_text = g_strdup(basename);
        }
        g_free(basename);
    }
    
    gtk_label_set_text(GTK_LABEL(tab->tab_label), label_text);
    g_free(label_text);
    
    LOG_DEBUG("Updated tab label: %s (modified: %d)", filename ? filename : "Untitled", tab->modified);
}

gboolean file_has_unsaved_changes(ErratiaWindow *window) {
    GList *current = window->tabs;
    while (current) {
        EditorTab *tab = (EditorTab *)current->data;
        if (tab && tab->modified) {
            return TRUE;
        }
        current = current->next;
    }
    return FALSE;
}

gint file_save_all_modified(ErratiaWindow *window) {
    GList *current = window->tabs;
    gint saved_count = 0;
    gint tab_index = 0;
    
    while (current) {
        EditorTab *tab = (EditorTab *)current->data;
        if (tab && tab->modified) {
            // Switch to this tab
            gtk_notebook_set_current_page(GTK_NOTEBOOK(window->notebook), tab_index);
            
            if (tab->filename) {
                // Save existing file
                file_save(window);
                saved_count++;
            } else {
                // Need to prompt for filename
                file_save_as(window);
                if (!tab->modified) {
                    // User saved the file
                    saved_count++;
                }
            }
        }
        current = current->next;
        tab_index++;
    }
    
    return saved_count;
}

static void on_close_tab_clicked(GtkButton *button, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    GtkWidget *tab_box = gtk_widget_get_parent(GTK_WIDGET(button));
    GtkNotebook *notebook = GTK_NOTEBOOK(window->notebook);
    
    gint n_pages = gtk_notebook_get_n_pages(notebook);
    for (gint i = 0; i < n_pages; i++) {
        GtkWidget *tab_label = gtk_notebook_get_tab_label(notebook, gtk_notebook_get_nth_page(notebook, i));
        if (tab_label == tab_box) {
            file_close_tab(window, i);
            break;
        }
    }
}