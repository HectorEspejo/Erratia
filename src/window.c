#include "window.h"
#include "editor.h"
#include "file_manager.h"
#include "search_replace.h"
#include "tags.h"
#include "outline.h"
#include "logger.h"
#include "markdown_toolbar.h"
#include "file_explorer.h"
#include "terminal.h"

static void create_menu_bar(ErratiaWindow *window, GtkWidget *vbox);
static void create_toolbar(ErratiaWindow *window, GtkWidget *vbox);
static void on_tab_switch(GtkNotebook *notebook, GtkWidget *page, guint page_num, gpointer user_data);
static void on_add_tag_clicked(ErratiaWindow *window);
static void on_remove_tag_clicked(ErratiaWindow *window);
static void on_tag_row_activated(GtkTreeView *tree_view, GtkTreePath *path,
                                 GtkTreeViewColumn *column, gpointer user_data);
static void on_open_folder_activate(GtkMenuItem *menuitem, gpointer user_data);
static void on_close_folder_activate(GtkMenuItem *menuitem, gpointer user_data);
static void update_current_file_tags(ErratiaWindow *window);
static void on_window_realize(GtkWidget *widget, gpointer user_data);
static gboolean on_window_delete_event(GtkWidget *widget, GdkEvent *event, gpointer user_data);

// Menu callbacks
static void on_new_activate(GtkMenuItem *menuitem, gpointer user_data) {
    file_new((ErratiaWindow *)user_data);
}

static void on_open_activate(GtkMenuItem *menuitem, gpointer user_data) {
    file_open((ErratiaWindow *)user_data);
}

static void on_save_activate(GtkMenuItem *menuitem, gpointer user_data) {
    file_save((ErratiaWindow *)user_data);
}

static void on_save_as_activate(GtkMenuItem *menuitem, gpointer user_data) {
    file_save_as((ErratiaWindow *)user_data);
}

static void on_close_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    gint current_page = gtk_notebook_get_current_page(GTK_NOTEBOOK(window->notebook));
    if (current_page >= 0) {
        file_close_tab(window, current_page);
    }
}

static void on_quit_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Trigger the delete-event to check for unsaved changes
    GdkEvent *event = gdk_event_new(GDK_DELETE);
    gboolean should_prevent_close = on_window_delete_event(window->window, event, window);
    gdk_event_free(event);
    
    // Only destroy the window if the delete-event handler allows it
    if (!should_prevent_close) {
        gtk_widget_destroy(window->window);
    }
}

static void on_open_folder_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Open Folder",
                                                    GTK_WINDOW(window->window),
                                                    GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Open", GTK_RESPONSE_ACCEPT,
                                                    NULL);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        gchar *folder_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        
        if (folder_path) {
            file_explorer_open_folder(window, folder_path);
            
            // Switch to file explorer view and mark as active
            if (window->sidebar_stack) {
                gtk_stack_set_visible_child_name(GTK_STACK(window->sidebar_stack), "explorer");
                window->folder_view_active = TRUE;
            }
            
            g_free(folder_path);
        }
    }
    
    gtk_widget_destroy(dialog);
}

static void on_close_folder_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    file_explorer_close_folder(window);
    
    // Switch back to outline/tags view and mark as inactive
    if (window->sidebar_stack) {
        gtk_stack_set_visible_child_name(GTK_STACK(window->sidebar_stack), "outline-tags");
        window->folder_view_active = FALSE;
    }
}

static void on_cut_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        g_signal_emit_by_name(tab->source_view, "cut-clipboard");
    }
}

static void on_copy_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        g_signal_emit_by_name(tab->source_view, "copy-clipboard");
    }
}

static void on_paste_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        g_signal_emit_by_name(tab->source_view, "paste-clipboard");
    }
}

static void on_find_activate(GtkMenuItem *menuitem, gpointer user_data) {
    search_show_bar((ErratiaWindow *)user_data);
}

static void on_replace_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    search_show_bar(window);
    gtk_widget_show(window->replace_entry);
}

static void on_find_next_activate(GtkMenuItem *menuitem, gpointer user_data) {
    search_find_next((ErratiaWindow *)user_data);
}

static void on_find_previous_activate(GtkMenuItem *menuitem, gpointer user_data) {
    search_find_previous((ErratiaWindow *)user_data);
}

static void on_toggle_preview_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        editor_toggle_preview(tab);
    }
}

static void on_distraction_free_activate(GtkMenuItem *menuitem, gpointer user_data) {
    window_toggle_distraction_free((ErratiaWindow *)user_data);
}

static void on_toggle_sidebar_activate(GtkMenuItem *menuitem, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    if (gtk_widget_get_visible(window->sidebar)) {
        gtk_widget_hide(window->sidebar);
    } else {
        gtk_widget_show(window->sidebar);
    }
}

static gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Markdown formatting shortcuts (only for markdown files)
    if (window->is_markdown_file) {
        if ((event->state & GDK_CONTROL_MASK) && (event->state & GDK_SHIFT_MASK)) {
            switch (event->keyval) {
                case GDK_KEY_c:
                case GDK_KEY_C:
                    markdown_format_code_block(window);
                    return TRUE;
                case GDK_KEY_l:
                case GDK_KEY_L:
                    markdown_format_unordered_list(window);
                    return TRUE;
                case GDK_KEY_o:
                case GDK_KEY_O:
                    markdown_format_ordered_list(window);
                    return TRUE;
                case GDK_KEY_greater:
                    markdown_format_blockquote(window);
                    return TRUE;
            }
        } else if (event->state & GDK_CONTROL_MASK) {
            switch (event->keyval) {
                case GDK_KEY_b:
                    markdown_format_bold(window);
                    return TRUE;
                case GDK_KEY_i:
                    markdown_format_italic(window);
                    return TRUE;
                case GDK_KEY_k:
                    markdown_format_link(window);
                    return TRUE;
                case GDK_KEY_grave:  // backtick
                    markdown_format_code_inline(window);
                    return TRUE;
                case GDK_KEY_1:
                    markdown_format_heading(window, 1);
                    return TRUE;
                case GDK_KEY_2:
                    markdown_format_heading(window, 2);
                    return TRUE;
                case GDK_KEY_3:
                    markdown_format_heading(window, 3);
                    return TRUE;
                case GDK_KEY_4:
                    markdown_format_heading(window, 4);
                    return TRUE;
                case GDK_KEY_5:
                    markdown_format_heading(window, 5);
                    return TRUE;
                case GDK_KEY_6:
                    markdown_format_heading(window, 6);
                    return TRUE;
            }
        }
    }
    
    if (event->state & GDK_CONTROL_MASK) {
        switch (event->keyval) {
            case GDK_KEY_f:
                search_show_bar(window);
                return TRUE;
            case GDK_KEY_h:
                search_show_bar(window);
                gtk_widget_show(window->replace_entry);
                return TRUE;
            case GDK_KEY_g:
                search_find_next(window);
                return TRUE;
            case GDK_KEY_p:
                on_toggle_preview_activate(NULL, window);
                return TRUE;
            case GDK_KEY_grave:  // Ctrl+` for terminal toggle (only when not markdown)
                if (!window->is_markdown_file) {
                    terminal_toggle(window);
                    return TRUE;
                }
                break;
        }
    }
    
    // Ctrl+Shift+T for terminal toggle (works everywhere)
    if ((event->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
        if (event->keyval == GDK_KEY_T || event->keyval == GDK_KEY_t) {
            terminal_toggle(window);
            return TRUE;
        }
    }
    
    if (event->keyval == GDK_KEY_F11) {
        window_toggle_distraction_free(window);
        return TRUE;
    }
    
    if (event->keyval == GDK_KEY_Escape) {
        search_hide_bar(window);
        return TRUE;
    }
    
    return FALSE;
}

ErratiaWindow* window_create(GtkApplication *app) {
    ErratiaWindow *window = g_malloc0(sizeof(ErratiaWindow));
    
    window->window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window->window), APP_NAME);
    gtk_window_set_default_size(GTK_WINDOW(window->window), 1200, 800);
    
    // Set application icon name for theme lookup
    gtk_window_set_icon_name(GTK_WINDOW(window->window), "erratia");
    
    // Also try to load icon directly for fallback
    GError *icon_error = NULL;
    GdkPixbuf *icon = NULL;
    const gchar *icon_paths[] = {
        "resources/icons/logo.png",
        "./resources/icons/logo.png",
        "../resources/icons/logo.png",
        "logo.png",
        "./logo.png",
        "/usr/share/pixmaps/erratia.png",
        "/usr/local/share/pixmaps/erratia.png",
        "/usr/share/icons/hicolor/48x48/apps/erratia.png",
        "/usr/local/share/icons/hicolor/48x48/apps/erratia.png",
        NULL
    };
    
    for (int i = 0; icon_paths[i] != NULL && icon == NULL; i++) {
        if (g_file_test(icon_paths[i], G_FILE_TEST_EXISTS)) {
            icon = gdk_pixbuf_new_from_file(icon_paths[i], &icon_error);
            if (icon) {
                gtk_window_set_icon(GTK_WINDOW(window->window), icon);
                gtk_window_set_default_icon(icon);  // Set as default for all windows
                LOG_INFO("Application icon set from %s", icon_paths[i]);
                g_object_unref(icon);
                break;
            }
            if (icon_error) {
                g_error_free(icon_error);
                icon_error = NULL;
            }
        }
    }
    
    if (!icon) {
        LOG_WARNING("Application icon not found in any standard location");
    }
    
    // Store window reference for access from child widgets
    g_object_set_data(G_OBJECT(window->window), "erratia-window", window);
    
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window->window), vbox);
    
    // Create menu bar
    create_menu_bar(window, vbox);
    
    // Create toolbar
    create_toolbar(window, vbox);
    
    // Create markdown toolbar (initially hidden)
    window->markdown_toolbar = markdown_toolbar_create(window);
    gtk_box_pack_start(GTK_BOX(vbox), window->markdown_toolbar, FALSE, FALSE, 0);
    gtk_widget_hide(window->markdown_toolbar);
    
    // Search bar
    window->search_bar = gtk_search_bar_new();
    gtk_box_pack_start(GTK_BOX(vbox), window->search_bar, FALSE, FALSE, 0);
    
    GtkWidget *search_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_container_add(GTK_CONTAINER(window->search_bar), search_box);
    
    window->search_entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(window->search_entry), "Find...");
    gtk_box_pack_start(GTK_BOX(search_box), window->search_entry, FALSE, FALSE, 0);
    g_signal_connect_swapped(window->search_entry, "activate", G_CALLBACK(search_find_next), window);
    g_signal_connect(window->search_entry, "search-changed", G_CALLBACK(on_search_entry_changed), window);
    
    window->replace_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(window->replace_entry), "Replace with...");
    gtk_box_pack_start(GTK_BOX(search_box), window->replace_entry, FALSE, FALSE, 0);
    
    GtkWidget *find_next_btn = gtk_button_new_with_label("Find Next");
    g_signal_connect_swapped(find_next_btn, "clicked", G_CALLBACK(search_find_next), window);
    gtk_box_pack_start(GTK_BOX(search_box), find_next_btn, FALSE, FALSE, 0);
    
    GtkWidget *find_prev_btn = gtk_button_new_with_label("Find Previous");
    g_signal_connect_swapped(find_prev_btn, "clicked", G_CALLBACK(search_find_previous), window);
    gtk_box_pack_start(GTK_BOX(search_box), find_prev_btn, FALSE, FALSE, 0);
    
    GtkWidget *replace_btn = gtk_button_new_with_label("Replace");
    g_signal_connect_swapped(replace_btn, "clicked", G_CALLBACK(search_replace), window);
    gtk_box_pack_start(GTK_BOX(search_box), replace_btn, FALSE, FALSE, 0);
    
    GtkWidget *replace_all_btn = gtk_button_new_with_label("Replace All");
    g_signal_connect_swapped(replace_all_btn, "clicked", G_CALLBACK(search_replace_all), window);
    gtk_box_pack_start(GTK_BOX(search_box), replace_all_btn, FALSE, FALSE, 0);
    
    // Main content area with vertical split for terminal
    window->main_vpaned = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_box_pack_start(GTK_BOX(vbox), window->main_vpaned, TRUE, TRUE, 0);
    
    // Horizontal paned for sidebar and editor
    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_pack1(GTK_PANED(window->main_vpaned), paned, TRUE, TRUE);
    
    // Sidebar
    window->sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(window->sidebar, 250, -1);
    
    // Create stack for different sidebar views
    window->sidebar_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(window->sidebar_stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_box_pack_start(GTK_BOX(window->sidebar), window->sidebar_stack, TRUE, TRUE, 0);
    
    // File explorer view
    GtkWidget *explorer_container = file_explorer_create(window);
    gtk_stack_add_named(GTK_STACK(window->sidebar_stack), explorer_container, "explorer");
    
    // Outline/Tags notebook view
    GtkWidget *outline_tags_notebook = gtk_notebook_new();
    
    // Outline view
    window->outline_view = gtk_tree_view_new();
    GtkWidget *outline_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(outline_scroll), window->outline_view);
    gtk_notebook_append_page(GTK_NOTEBOOK(outline_tags_notebook), outline_scroll, gtk_label_new("Outline"));
    
    // Tag view with controls
    GtkWidget *tag_container = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    
    // Current file tags display
    GtkWidget *current_tags_frame = gtk_frame_new("Current File Tags");
    window->current_file_tags_label = gtk_label_new("No file selected");
    gtk_label_set_line_wrap(GTK_LABEL(window->current_file_tags_label), TRUE);
    gtk_label_set_xalign(GTK_LABEL(window->current_file_tags_label), 0.0);
    gtk_container_add(GTK_CONTAINER(current_tags_frame), window->current_file_tags_label);
    gtk_box_pack_start(GTK_BOX(tag_container), current_tags_frame, FALSE, FALSE, 0);
    
    // All tags tree view
    GtkWidget *all_tags_frame = gtk_frame_new("All Tags");
    window->tag_view = gtk_tree_view_new();
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(window->tag_view), FALSE);
    GtkWidget *tag_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(tag_scroll), 
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(tag_scroll, -1, 200);
    gtk_container_add(GTK_CONTAINER(tag_scroll), window->tag_view);
    gtk_container_add(GTK_CONTAINER(all_tags_frame), tag_scroll);
    gtk_box_pack_start(GTK_BOX(tag_container), all_tags_frame, TRUE, TRUE, 0);
    
    // Tag input controls
    GtkWidget *input_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    
    window->tag_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(window->tag_entry), "Enter tag name...");
    gtk_box_pack_start(GTK_BOX(input_box), window->tag_entry, FALSE, FALSE, 0);
    
    GtkWidget *button_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *add_tag_btn = gtk_button_new_with_label("Add Tag");
    GtkWidget *remove_tag_btn = gtk_button_new_with_label("Remove Tag");
    gtk_box_pack_start(GTK_BOX(button_box), add_tag_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(button_box), remove_tag_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(input_box), button_box, FALSE, FALSE, 0);
    
    gtk_box_pack_start(GTK_BOX(tag_container), input_box, FALSE, FALSE, 0);
    
    // Connect tag signals
    g_signal_connect_swapped(add_tag_btn, "clicked", 
                            G_CALLBACK(on_add_tag_clicked), window);
    g_signal_connect_swapped(remove_tag_btn, "clicked", 
                            G_CALLBACK(on_remove_tag_clicked), window);
    g_signal_connect(window->tag_view, "row-activated", 
                    G_CALLBACK(on_tag_row_activated), window);
    g_signal_connect_swapped(window->tag_entry, "activate", 
                            G_CALLBACK(on_add_tag_clicked), window);
    
    gtk_notebook_append_page(GTK_NOTEBOOK(outline_tags_notebook), tag_container, gtk_label_new("Tags"));
    
    // Add the notebook to the stack
    gtk_stack_add_named(GTK_STACK(window->sidebar_stack), outline_tags_notebook, "outline-tags");
    
    // Set default view to outline/tags (file explorer only shows when folder is opened)
    gtk_stack_set_visible_child_name(GTK_STACK(window->sidebar_stack), "outline-tags");
    
    gtk_paned_pack1(GTK_PANED(paned), window->sidebar, FALSE, FALSE);
    
    // Notebook for editor tabs
    window->notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(window->notebook), TRUE);
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(window->notebook), TRUE);  // Always show tabs
    g_signal_connect(window->notebook, "switch-page", G_CALLBACK(on_tab_switch), window);
    gtk_paned_pack2(GTK_PANED(paned), window->notebook, TRUE, TRUE);
    
    // Initialize terminal
    terminal_init(window);
    gtk_paned_pack2(GTK_PANED(window->main_vpaned), window->terminal_panel, FALSE, FALSE);
    
    // Store window pointer in the widget for easy access
    g_object_set_data(G_OBJECT(window->window), "erratia-window", window);
    
    // Set initial paned position (hide terminal initially)
    g_signal_connect(window->window, "realize", G_CALLBACK(on_window_realize), window);
    g_signal_connect(window->window, "delete-event", G_CALLBACK(on_window_delete_event), window);
    
    // Status bar
    window->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), window->statusbar, FALSE, FALSE, 0);
    
    // Connect key press handler
    g_signal_connect(window->window, "key-press-event", G_CALLBACK(on_key_press), window);
    
    window->distraction_free = FALSE;
    window->markdown_preview_mode = FALSE;
    window->is_markdown_file = FALSE;
    window->markdown_context_menu = NULL;
    window->explorer_context_menu = NULL;
    window->current_folder_path = NULL;
    window->folder_monitor = NULL;
    window->folder_view_active = FALSE;
    window->tabs = NULL;  // Initialize tabs list
    window->terminal_working_dir = NULL;
    window->terminal_visible = FALSE;
    
    // Initialize tag database
    tags_init_db(window);
    
    return window;
}

static void create_menu_bar(ErratiaWindow *window, GtkWidget *vbox) {
    GtkWidget *menu_bar = gtk_menu_bar_new();
    GtkAccelGroup *accel_group = gtk_accel_group_new();
    gtk_window_add_accel_group(GTK_WINDOW(window->window), accel_group);
    
    // File Menu
    GtkWidget *file_menu_item = gtk_menu_item_new_with_mnemonic("_File");
    GtkWidget *file_menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(file_menu_item), file_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), file_menu_item);
    
    GtkWidget *new_item = gtk_menu_item_new_with_mnemonic("_New");
    gtk_widget_add_accelerator(new_item, "activate", accel_group, GDK_KEY_n, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(new_item, "activate", G_CALLBACK(on_new_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), new_item);
    
    GtkWidget *open_item = gtk_menu_item_new_with_mnemonic("Open _File...");
    gtk_widget_add_accelerator(open_item, "activate", accel_group, GDK_KEY_o, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(open_item, "activate", G_CALLBACK(on_open_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), open_item);
    
    GtkWidget *open_folder_item = gtk_menu_item_new_with_mnemonic("Open _Folder...");
    gtk_widget_add_accelerator(open_folder_item, "activate", accel_group, GDK_KEY_o, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(open_folder_item, "activate", G_CALLBACK(on_open_folder_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), open_folder_item);
    
    GtkWidget *close_folder_item = gtk_menu_item_new_with_mnemonic("Close Folder");
    g_signal_connect(close_folder_item, "activate", G_CALLBACK(on_close_folder_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), close_folder_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());
    
    GtkWidget *save_item = gtk_menu_item_new_with_mnemonic("_Save");
    gtk_widget_add_accelerator(save_item, "activate", accel_group, GDK_KEY_s, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(save_item, "activate", G_CALLBACK(on_save_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), save_item);
    
    GtkWidget *save_as_item = gtk_menu_item_new_with_mnemonic("Save _As...");
    gtk_widget_add_accelerator(save_as_item, "activate", accel_group, GDK_KEY_s, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(save_as_item, "activate", G_CALLBACK(on_save_as_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), save_as_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());
    
    GtkWidget *close_item = gtk_menu_item_new_with_mnemonic("_Close");
    gtk_widget_add_accelerator(close_item, "activate", accel_group, GDK_KEY_w, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(close_item, "activate", G_CALLBACK(on_close_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), close_item);
    
    GtkWidget *quit_item = gtk_menu_item_new_with_mnemonic("_Quit");
    gtk_widget_add_accelerator(quit_item, "activate", accel_group, GDK_KEY_q, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(quit_item, "activate", G_CALLBACK(on_quit_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), quit_item);
    
    // Edit Menu
    GtkWidget *edit_menu_item = gtk_menu_item_new_with_mnemonic("_Edit");
    GtkWidget *edit_menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(edit_menu_item), edit_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), edit_menu_item);
    
    GtkWidget *cut_item = gtk_menu_item_new_with_mnemonic("Cu_t");
    gtk_widget_add_accelerator(cut_item, "activate", accel_group, GDK_KEY_x, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(cut_item, "activate", G_CALLBACK(on_cut_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), cut_item);
    
    GtkWidget *copy_item = gtk_menu_item_new_with_mnemonic("_Copy");
    gtk_widget_add_accelerator(copy_item, "activate", accel_group, GDK_KEY_c, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(copy_item, "activate", G_CALLBACK(on_copy_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), copy_item);
    
    GtkWidget *paste_item = gtk_menu_item_new_with_mnemonic("_Paste");
    gtk_widget_add_accelerator(paste_item, "activate", accel_group, GDK_KEY_v, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(paste_item, "activate", G_CALLBACK(on_paste_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), paste_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), gtk_separator_menu_item_new());
    
    GtkWidget *find_item = gtk_menu_item_new_with_mnemonic("_Find...");
    gtk_widget_add_accelerator(find_item, "activate", accel_group, GDK_KEY_f, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(find_item, "activate", G_CALLBACK(on_find_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), find_item);
    
    GtkWidget *replace_item = gtk_menu_item_new_with_mnemonic("_Replace...");
    gtk_widget_add_accelerator(replace_item, "activate", accel_group, GDK_KEY_h, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(replace_item, "activate", G_CALLBACK(on_replace_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), replace_item);
    
    GtkWidget *find_next_item = gtk_menu_item_new_with_mnemonic("Find _Next");
    gtk_widget_add_accelerator(find_next_item, "activate", accel_group, GDK_KEY_g, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(find_next_item, "activate", G_CALLBACK(on_find_next_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), find_next_item);
    
    GtkWidget *find_prev_item = gtk_menu_item_new_with_mnemonic("Find _Previous");
    gtk_widget_add_accelerator(find_prev_item, "activate", accel_group, GDK_KEY_g, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(find_prev_item, "activate", G_CALLBACK(on_find_previous_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(edit_menu), find_prev_item);
    
    // View Menu
    GtkWidget *view_menu_item = gtk_menu_item_new_with_mnemonic("_View");
    GtkWidget *view_menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(view_menu_item), view_menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), view_menu_item);
    
    GtkWidget *preview_item = gtk_menu_item_new_with_mnemonic("Toggle _Preview");
    gtk_widget_add_accelerator(preview_item, "activate", accel_group, GDK_KEY_p, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(preview_item, "activate", G_CALLBACK(on_toggle_preview_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), preview_item);
    
    GtkWidget *sidebar_item = gtk_menu_item_new_with_mnemonic("Toggle _Sidebar");
    gtk_widget_add_accelerator(sidebar_item, "activate", accel_group, GDK_KEY_B, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect(sidebar_item, "activate", G_CALLBACK(on_toggle_sidebar_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), sidebar_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), gtk_separator_menu_item_new());
    
    // Terminal items
    GtkWidget *terminal_item = gtk_menu_item_new_with_mnemonic("Toggle _Terminal");
    gtk_widget_add_accelerator(terminal_item, "activate", accel_group, GDK_KEY_t, 
                              GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
    g_signal_connect_swapped(terminal_item, "activate", G_CALLBACK(terminal_toggle), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), terminal_item);
    
    GtkWidget *terminal_clear_item = gtk_menu_item_new_with_mnemonic("_Clear Terminal");
    g_signal_connect_swapped(terminal_clear_item, "activate", G_CALLBACK(terminal_clear), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), terminal_clear_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), gtk_separator_menu_item_new());
    
    GtkWidget *distraction_item = gtk_menu_item_new_with_mnemonic("_Distraction-Free Mode");
    gtk_widget_add_accelerator(distraction_item, "activate", accel_group, GDK_KEY_F11, 0, GTK_ACCEL_VISIBLE);
    g_signal_connect(distraction_item, "activate", G_CALLBACK(on_distraction_free_activate), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(view_menu), distraction_item);
    
    gtk_box_pack_start(GTK_BOX(vbox), menu_bar, FALSE, FALSE, 0);
}

static void create_toolbar(ErratiaWindow *window, GtkWidget *vbox) {
    GtkWidget *toolbar = gtk_toolbar_new();
    gtk_toolbar_set_style(GTK_TOOLBAR(toolbar), GTK_TOOLBAR_ICONS);
    
    // New button
    GtkToolItem *new_button = gtk_tool_button_new(gtk_image_new_from_icon_name("document-new", GTK_ICON_SIZE_LARGE_TOOLBAR), "New");
    gtk_tool_item_set_tooltip_text(new_button, "New File (Ctrl+N)");
    g_signal_connect(new_button, "clicked", G_CALLBACK(on_new_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), new_button, -1);
    
    // Open button
    GtkToolItem *open_button = gtk_tool_button_new(gtk_image_new_from_icon_name("document-open", GTK_ICON_SIZE_LARGE_TOOLBAR), "Open");
    gtk_tool_item_set_tooltip_text(open_button, "Open File (Ctrl+O)");
    g_signal_connect(open_button, "clicked", G_CALLBACK(on_open_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), open_button, -1);
    
    // Save button
    GtkToolItem *save_button = gtk_tool_button_new(gtk_image_new_from_icon_name("document-save", GTK_ICON_SIZE_LARGE_TOOLBAR), "Save");
    gtk_tool_item_set_tooltip_text(save_button, "Save File (Ctrl+S)");
    g_signal_connect(save_button, "clicked", G_CALLBACK(on_save_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), save_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Cut button
    GtkToolItem *cut_button = gtk_tool_button_new(gtk_image_new_from_icon_name("edit-cut", GTK_ICON_SIZE_LARGE_TOOLBAR), "Cut");
    gtk_tool_item_set_tooltip_text(cut_button, "Cut (Ctrl+X)");
    g_signal_connect(cut_button, "clicked", G_CALLBACK(on_cut_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), cut_button, -1);
    
    // Copy button
    GtkToolItem *copy_button = gtk_tool_button_new(gtk_image_new_from_icon_name("edit-copy", GTK_ICON_SIZE_LARGE_TOOLBAR), "Copy");
    gtk_tool_item_set_tooltip_text(copy_button, "Copy (Ctrl+C)");
    g_signal_connect(copy_button, "clicked", G_CALLBACK(on_copy_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), copy_button, -1);
    
    // Paste button
    GtkToolItem *paste_button = gtk_tool_button_new(gtk_image_new_from_icon_name("edit-paste", GTK_ICON_SIZE_LARGE_TOOLBAR), "Paste");
    gtk_tool_item_set_tooltip_text(paste_button, "Paste (Ctrl+V)");
    g_signal_connect(paste_button, "clicked", G_CALLBACK(on_paste_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), paste_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Find button
    GtkToolItem *find_button = gtk_tool_button_new(gtk_image_new_from_icon_name("edit-find", GTK_ICON_SIZE_LARGE_TOOLBAR), "Find");
    gtk_tool_item_set_tooltip_text(find_button, "Find (Ctrl+F)");
    g_signal_connect(find_button, "clicked", G_CALLBACK(on_find_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), find_button, -1);
    
    // Preview button
    GtkToolItem *preview_button = gtk_tool_button_new(gtk_image_new_from_icon_name("view-paged", GTK_ICON_SIZE_LARGE_TOOLBAR), "Preview");
    gtk_tool_item_set_tooltip_text(preview_button, "Toggle Preview (Ctrl+P)");
    g_signal_connect(preview_button, "clicked", G_CALLBACK(on_toggle_preview_activate), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), preview_button, -1);
    
    gtk_box_pack_start(GTK_BOX(vbox), toolbar, FALSE, FALSE, 0);
}

static void on_tab_switch(GtkNotebook *notebook, GtkWidget *page, guint page_num, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        if (tab->filename) {
            window_update_title(window, tab->filename);
            
            // Update markdown toolbar visibility
            markdown_toolbar_update_state(window);
            
            // Update outline for markdown files
            if (g_str_has_suffix(tab->filename, ".md") || g_str_has_suffix(tab->filename, ".markdown")) {
                GtkTextIter start, end;
                gtk_text_buffer_get_bounds(GTK_TEXT_BUFFER(tab->buffer), &start, &end);
                gchar *text = gtk_text_buffer_get_text(GTK_TEXT_BUFFER(tab->buffer), &start, &end, FALSE);
                outline_update(window, text);
                g_free(text);
            } else {
                outline_clear(window);
            }
            
            // Update tags display
            update_current_file_tags(window);
        } else {
            window_update_title(window, "Untitled");
            outline_clear(window);
            gtk_label_set_text(GTK_LABEL(window->current_file_tags_label), "No file selected");
        }
    }
}

void window_destroy(ErratiaWindow *window) {
    if (window->tag_db) {
        sqlite3_close(window->tag_db);
    }
    g_free(window);
}

void window_toggle_distraction_free(ErratiaWindow *window) {
    window->distraction_free = !window->distraction_free;
    
    if (window->distraction_free) {
        gtk_window_fullscreen(GTK_WINDOW(window->window));
        gtk_widget_hide(window->sidebar);
        
        // Hide menu and toolbar
        GtkWidget *vbox = gtk_bin_get_child(GTK_BIN(window->window));
        GList *children = gtk_container_get_children(GTK_CONTAINER(vbox));
        if (g_list_length(children) > 0) gtk_widget_hide(GTK_WIDGET(children->data)); // menu
        if (g_list_length(children) > 1) gtk_widget_hide(GTK_WIDGET(g_list_nth_data(children, 1))); // toolbar
        g_list_free(children);
        
        gtk_widget_hide(window->statusbar);
    } else {
        gtk_window_unfullscreen(GTK_WINDOW(window->window));
        gtk_widget_show(window->sidebar);
        
        // Show menu and toolbar
        GtkWidget *vbox = gtk_bin_get_child(GTK_BIN(window->window));
        GList *children = gtk_container_get_children(GTK_CONTAINER(vbox));
        if (g_list_length(children) > 0) gtk_widget_show(GTK_WIDGET(children->data));
        if (g_list_length(children) > 1) gtk_widget_show(GTK_WIDGET(g_list_nth_data(children, 1)));
        g_list_free(children);
        
        gtk_widget_show(window->statusbar);
    }
}

static void on_window_realize(GtkWidget *widget, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Set initial paned position to hide terminal
    if (window->main_vpaned) {
        gint height = gtk_widget_get_allocated_height(widget);
        gtk_paned_set_position(GTK_PANED(window->main_vpaned), height);
    }
}

void window_update_title(ErratiaWindow *window, const gchar *filename) {
    gchar *title = g_strdup_printf("%s - %s", filename ? filename : "Untitled", APP_NAME);
    gtk_window_set_title(GTK_WINDOW(window->window), title);
    g_free(title);
}

void window_update_statusbar(ErratiaWindow *window, gint line, gint column) {
    gchar *message = g_strdup_printf("Line: %d, Column: %d", line, column);
    gtk_statusbar_push(GTK_STATUSBAR(window->statusbar), 0, message);
    g_free(message);
}

void window_show_message(ErratiaWindow *window, const gchar *message) {
    gtk_statusbar_push(GTK_STATUSBAR(window->statusbar), 0, message);
}

static void on_add_tag_clicked(ErratiaWindow *window) {
    const gchar *tag_text = gtk_entry_get_text(GTK_ENTRY(window->tag_entry));
    if (!tag_text || strlen(tag_text) == 0) {
        window_show_message(window, "Please enter a tag name");
        return;
    }
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab || !tab->filename) {
        window_show_message(window, "No file selected - please save the file first");
        return;
    }
    
    LOG_INFO("Adding tag '%s' to file '%s'", tag_text, tab->filename);
    tags_add_tag(window, tab->filename, tag_text);
    
    // Clear the entry
    gtk_entry_set_text(GTK_ENTRY(window->tag_entry), "");
    
    // Update displays
    update_current_file_tags(window);
    tags_update_view(window);
    
    gchar *msg = g_strdup_printf("Tag '%s' added", tag_text);
    window_show_message(window, msg);
    g_free(msg);
}

static void on_remove_tag_clicked(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab || !tab->filename) {
        window_show_message(window, "No file selected");
        return;
    }
    
    // Get selected tag from the tree view
    GtkTreeSelection *selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(window->tag_view));
    GtkTreeModel *model;
    GtkTreeIter iter;
    
    if (gtk_tree_selection_get_selected(selection, &model, &iter)) {
        gchar *tag_display;
        gtk_tree_model_get(model, &iter, 0, &tag_display, -1);
        
        // Extract tag name (remove count)
        gchar *tag_name = g_strdup(tag_display);
        gchar *paren = strchr(tag_name, ' ');
        if (paren) *paren = '\0';
        
        LOG_INFO("Removing tag '%s' from file '%s'", tag_name, tab->filename);
        tags_remove_tag(window, tab->filename, tag_name);
        
        // Update displays
        update_current_file_tags(window);
        tags_update_view(window);
        
        gchar *msg = g_strdup_printf("Tag '%s' removed", tag_name);
        window_show_message(window, msg);
        g_free(msg);
        g_free(tag_name);
        g_free(tag_display);
    } else {
        window_show_message(window, "Please select a tag to remove");
    }
}

static void on_tag_row_activated(GtkTreeView *tree_view, GtkTreePath *path,
                                GtkTreeViewColumn *column, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    GtkTreeModel *model = gtk_tree_view_get_model(tree_view);
    GtkTreeIter iter;
    
    if (gtk_tree_model_get_iter(model, &iter, path)) {
        gchar *tag_display;
        gtk_tree_model_get(model, &iter, 0, &tag_display, -1);
        
        // Extract tag name (remove count)
        gchar *tag_name = g_strdup(tag_display);
        gchar *paren = strchr(tag_name, ' ');
        if (paren) *paren = '\0';
        
        LOG_INFO("Tag clicked: %s", tag_name);
        
        // Get files with this tag
        GList *files = tags_find_files_by_tag(window, tag_name);
        
        if (files) {
            // Create a dialog showing files with this tag
            GtkWidget *dialog = gtk_dialog_new_with_buttons(
                "Files with tag", GTK_WINDOW(window->window),
                GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                "_Close", GTK_RESPONSE_CLOSE,
                NULL);
            
            GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
            
            gchar *title = g_strdup_printf("Files tagged with '%s':", tag_name);
            GtkWidget *label = gtk_label_new(title);
            gtk_box_pack_start(GTK_BOX(content), label, FALSE, FALSE, 5);
            g_free(title);
            
            // Create list of files
            GtkWidget *list_box = gtk_list_box_new();
            for (GList *l = files; l; l = l->next) {
                GtkWidget *row = gtk_label_new((gchar *)l->data);
                gtk_label_set_xalign(GTK_LABEL(row), 0.0);
                gtk_list_box_insert(GTK_LIST_BOX(list_box), row, -1);
            }
            
            GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
            gtk_widget_set_size_request(scrolled, 400, 200);
            gtk_container_add(GTK_CONTAINER(scrolled), list_box);
            gtk_box_pack_start(GTK_BOX(content), scrolled, TRUE, TRUE, 5);
            
            gtk_widget_show_all(dialog);
            gtk_dialog_run(GTK_DIALOG(dialog));
            gtk_widget_destroy(dialog);
            
            g_list_free_full(files, g_free);
        } else {
            gchar *msg = g_strdup_printf("No files found with tag '%s'", tag_name);
            window_show_message(window, msg);
            g_free(msg);
        }
        
        g_free(tag_name);
        g_free(tag_display);
    }
}

static void update_current_file_tags(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab || !tab->filename) {
        gtk_label_set_text(GTK_LABEL(window->current_file_tags_label), "No file selected");
        return;
    }
    
    GList *tags = tags_get_file_tags(window, tab->filename);
    if (tags) {
        GString *tag_str = g_string_new("");
        for (GList *l = tags; l; l = l->next) {
            if (tag_str->len > 0) {
                g_string_append(tag_str, ", ");
            }
            g_string_append_printf(tag_str, "[%s]", (gchar *)l->data);
        }
        gtk_label_set_text(GTK_LABEL(window->current_file_tags_label), tag_str->str);
        g_string_free(tag_str, TRUE);
        g_list_free_full(tags, g_free);
    } else {
        gtk_label_set_text(GTK_LABEL(window->current_file_tags_label), "(no tags)");
    }
}

static gboolean on_window_delete_event(GtkWidget *widget, GdkEvent *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Check if there are any unsaved changes
    if (file_has_unsaved_changes(window)) {
        GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window->window),
                                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                   GTK_MESSAGE_WARNING,
                                                   GTK_BUTTONS_NONE,
                                                   "Do you want to save changes to your documents before closing?");
        
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
                                                  "Your changes will be lost if you don't save them.");
        
        gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                              "_Save All", GTK_RESPONSE_YES,
                              "_Don't Save", GTK_RESPONSE_NO,
                              "_Cancel", GTK_RESPONSE_CANCEL,
                              NULL);
        
        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_YES);
        
        gint response = gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        
        switch (response) {
            case GTK_RESPONSE_YES:
                // Save all modified files
                file_save_all_modified(window);
                // Check again if all files were saved (user might have cancelled)
                if (file_has_unsaved_changes(window)) {
                    return TRUE;  // Prevent window closing
                }
                break;
                
            case GTK_RESPONSE_NO:
                // Don't save, just close
                break;
                
            case GTK_RESPONSE_CANCEL:
            case GTK_RESPONSE_DELETE_EVENT:
                // User cancelled, don't close the window
                return TRUE;
                
            default:
                return TRUE;  // Prevent closing on unexpected response
        }
    }
    
    // Allow the window to close
    return FALSE;
}