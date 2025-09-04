#include "terminal.h"
#include "logger.h"
#include "file_manager.h"
#include "editor.h"
#include <vte/vte.h>
#include <stdlib.h>

// Terminal tab structure
typedef struct {
    GtkWidget *terminal;
    GtkWidget *scrolled_window;
    gchar *working_dir;
} TerminalTab;

// Signal handlers
static void on_terminal_child_exited(VteTerminal *terminal, gint status, gpointer user_data);
static void on_terminal_title_changed(VteTerminal *terminal, gpointer user_data);
static gboolean on_terminal_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data);
static void on_terminal_tab_close_clicked(GtkWidget *button, gpointer user_data);
static gboolean on_terminal_tab_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data);
static GtkWidget* create_tab_label_with_close(const gchar *text, GtkWidget *tab_content, ErratiaWindow *window);
static void close_terminal_tab_at_index(ErratiaWindow *window, gint page_num);
static void on_terminal_context_close(GtkMenuItem *item, gpointer user_data);
static void on_terminal_context_close_others(GtkMenuItem *item, gpointer user_data);
static void on_terminal_context_new(GtkMenuItem *item, gpointer user_data);

// Create the terminal widget
GtkWidget* terminal_create(ErratiaWindow *window) {
    LOG_DEBUG("Creating terminal widget");
    
    // Create container for terminal
    GtkWidget *terminal_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    
    // Create notebook for multiple terminals
    window->terminal_notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(window->terminal_notebook), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(window->terminal_notebook), FALSE);
    
    // Connect button press event for context menu on tabs
    g_signal_connect(window->terminal_notebook, "button-press-event",
                     G_CALLBACK(on_terminal_tab_button_press), window);
    
    // Create toolbar for terminal
    GtkWidget *terminal_toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    
    // Add toolbar buttons
    GtkWidget *new_terminal_btn = gtk_button_new_from_icon_name("tab-new", GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_widget_set_tooltip_text(new_terminal_btn, "New Terminal Tab");
    g_signal_connect_swapped(new_terminal_btn, "clicked", G_CALLBACK(terminal_new_tab), window);
    gtk_box_pack_start(GTK_BOX(terminal_toolbar), new_terminal_btn, FALSE, FALSE, 0);
    
    GtkWidget *clear_btn = gtk_button_new_from_icon_name("edit-clear", GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_widget_set_tooltip_text(clear_btn, "Clear Terminal");
    g_signal_connect_swapped(clear_btn, "clicked", G_CALLBACK(terminal_clear), window);
    gtk_box_pack_start(GTK_BOX(terminal_toolbar), clear_btn, FALSE, FALSE, 0);
    
    GtkWidget *close_terminal_btn = gtk_button_new_from_icon_name("window-close", GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_widget_set_tooltip_text(close_terminal_btn, "Hide Terminal");
    g_signal_connect_swapped(close_terminal_btn, "clicked", G_CALLBACK(terminal_hide), window);
    gtk_box_pack_end(GTK_BOX(terminal_toolbar), close_terminal_btn, FALSE, FALSE, 0);
    
    gtk_box_pack_start(GTK_BOX(terminal_box), terminal_toolbar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(terminal_box), window->terminal_notebook, TRUE, TRUE, 0);
    
    // Create first terminal tab
    terminal_new_tab(window);
    
    // Set initial size
    gtk_widget_set_size_request(terminal_box, -1, 200);
    
    return terminal_box;
}

// Initialize terminal system
void terminal_init(ErratiaWindow *window) {
    LOG_INFO("Initializing terminal system");
    
    window->terminal_panel = terminal_create(window);
    window->terminal_visible = FALSE;
    
    // Hide initially
    gtk_widget_hide(window->terminal_panel);
    
    LOG_DEBUG("Terminal system initialized");
}

// Toggle terminal visibility
void terminal_toggle(ErratiaWindow *window) {
    LOG_DEBUG("Toggling terminal visibility");
    
    if (window->terminal_visible) {
        terminal_hide(window);
    } else {
        terminal_show(window);
    }
}

// Show terminal
void terminal_show(ErratiaWindow *window) {
    if (!window->terminal_panel) {
        LOG_ERROR("Terminal panel not initialized");
        return;
    }
    
    LOG_INFO("Showing terminal");
    gtk_widget_show_all(window->terminal_panel);
    window->terminal_visible = TRUE;
    
    // Set paned position to show terminal
    if (window->main_vpaned) {
        gint height = gtk_widget_get_allocated_height(window->window);
        gtk_paned_set_position(GTK_PANED(window->main_vpaned), height - 250); // Show 250px terminal
    }
    
    // Focus the terminal
    GtkWidget *current_page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook),
                                                        gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook)));
    if (current_page) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(current_page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            gtk_widget_grab_focus(GTK_WIDGET(children->data));
        }
        g_list_free(children);
    }
}

// Hide terminal
void terminal_hide(ErratiaWindow *window) {
    if (!window->terminal_panel) {
        LOG_ERROR("Terminal panel not initialized");
        return;
    }
    
    LOG_INFO("Hiding terminal");
    gtk_widget_hide(window->terminal_panel);
    window->terminal_visible = FALSE;
    
    // Reset paned position
    if (window->main_vpaned) {
        gint height = gtk_widget_get_allocated_height(window->window);
        gtk_paned_set_position(GTK_PANED(window->main_vpaned), height);
    }
}

// Clear terminal
void terminal_clear(ErratiaWindow *window) {
    LOG_DEBUG("Clearing terminal");
    
    GtkWidget *current_page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook),
                                                        gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook)));
    if (current_page) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(current_page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            vte_terminal_reset(VTE_TERMINAL(children->data), TRUE, TRUE);
        }
        g_list_free(children);
    }
}

// Reset terminal
void terminal_reset(ErratiaWindow *window) {
    terminal_clear(window);
}

// Run command in terminal
void terminal_run_command(ErratiaWindow *window, const gchar *command) {
    LOG_INFO("Running command in terminal: %s", command);
    
    GtkWidget *current_page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook),
                                                        gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook)));
    if (current_page) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(current_page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            VteTerminal *terminal = VTE_TERMINAL(children->data);
            gchar *cmd_with_newline = g_strdup_printf("%s\n", command);
            vte_terminal_feed_child(terminal, cmd_with_newline, -1);
            g_free(cmd_with_newline);
        }
        g_list_free(children);
    }
}

// Set working directory
void terminal_set_working_directory(ErratiaWindow *window, const gchar *path) {
    LOG_INFO("Setting terminal working directory: %s", path);
    
    // For new terminals, this will be the default directory
    window->terminal_working_dir = g_strdup(path);
    
    // Change directory in current terminal
    gchar *cd_command = g_strdup_printf("cd '%s'", path);
    terminal_run_command(window, cd_command);
    g_free(cd_command);
}

// Copy from terminal
void terminal_copy(ErratiaWindow *window) {
    GtkWidget *current_page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook),
                                                        gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook)));
    if (current_page) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(current_page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            vte_terminal_copy_clipboard_format(VTE_TERMINAL(children->data), VTE_FORMAT_TEXT);
        }
        g_list_free(children);
    }
}

// Paste to terminal
void terminal_paste(ErratiaWindow *window) {
    GtkWidget *current_page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook),
                                                        gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook)));
    if (current_page) {
        GList *children = gtk_container_get_children(GTK_CONTAINER(current_page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            vte_terminal_paste_clipboard(VTE_TERMINAL(children->data));
        }
        g_list_free(children);
    }
}

// Create new terminal tab
void terminal_new_tab(ErratiaWindow *window) {
    LOG_DEBUG("Creating new terminal tab");
    
    // Create VTE terminal
    GtkWidget *terminal = vte_terminal_new();
    
    // Configure terminal
    VteTerminal *vte = VTE_TERMINAL(terminal);
    
    // Set font
    PangoFontDescription *font_desc = pango_font_description_from_string("Monospace 10");
    vte_terminal_set_font(vte, font_desc);
    pango_font_description_free(font_desc);
    
    // Set colors (dark theme)
    GdkRGBA bg = {0.1, 0.1, 0.1, 1.0};
    GdkRGBA fg = {0.9, 0.9, 0.9, 1.0};
    vte_terminal_set_color_background(vte, &bg);
    vte_terminal_set_color_foreground(vte, &fg);
    
    // Set other properties
    vte_terminal_set_scrollback_lines(vte, 10000);
    vte_terminal_set_allow_hyperlink(vte, TRUE);
    vte_terminal_set_audible_bell(vte, FALSE);
    vte_terminal_set_cursor_blink_mode(vte, VTE_CURSOR_BLINK_ON);
    
    // Create scrolled window
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scrolled), terminal);
    
    // Get shell
    const gchar *shell = g_getenv("SHELL");
    if (!shell) {
        shell = "/bin/bash";
    }
    
    // Get working directory
    gchar *working_dir = NULL;
    gboolean should_free_dir = FALSE;
    
    // First priority: if a folder is open, use that
    if (window->current_folder_path) {
        working_dir = window->current_folder_path;
        LOG_DEBUG("Using opened folder as terminal directory: %s", working_dir);
    }
    // Second priority: if a file is open, use its directory
    else {
        EditorTab *tab = file_get_current_tab(window);
        if (tab && tab->filename) {
            gchar *dir = g_path_get_dirname(tab->filename);
            if (dir && g_file_test(dir, G_FILE_TEST_IS_DIR)) {
                working_dir = dir;
                should_free_dir = TRUE;
                LOG_DEBUG("Using current file's directory: %s", working_dir);
            }
        }
    }
    
    // Fallback: use explicitly set directory or home
    if (!working_dir) {
        working_dir = window->terminal_working_dir;
    }
    if (!working_dir) {
        working_dir = g_get_home_dir();
        LOG_DEBUG("Using home directory as fallback: %s", working_dir);
    }
    
    // Spawn shell
    gchar *argv[] = {(gchar *)shell, NULL};
    gchar **envp = g_get_environ();
    
    vte_terminal_spawn_async(vte,
                            VTE_PTY_DEFAULT,
                            working_dir,
                            argv,
                            envp,
                            G_SPAWN_DEFAULT,
                            NULL, NULL, NULL,
                            -1,
                            NULL,
                            NULL,
                            NULL);
    
    g_strfreev(envp);
    
    // Free the directory if we allocated it
    if (should_free_dir && working_dir) {
        g_free(working_dir);
    }
    
    // Connect signals
    g_signal_connect(terminal, "child-exited", G_CALLBACK(on_terminal_child_exited), window);
    g_signal_connect(terminal, "window-title-changed", G_CALLBACK(on_terminal_title_changed), window);
    g_signal_connect(terminal, "key-press-event", G_CALLBACK(on_terminal_key_press), window);
    
    // Add to notebook with close button
    gchar *tab_title = g_strdup_printf("Terminal %d", 
                                       gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->terminal_notebook)) + 1);
    GtkWidget *tab_label = create_tab_label_with_close(tab_title, scrolled, window);
    gint page_num = gtk_notebook_append_page(GTK_NOTEBOOK(window->terminal_notebook),
                                             scrolled,
                                             tab_label);
    g_free(tab_title);
    
    // Enable reordering
    gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(window->terminal_notebook), scrolled, TRUE);
    
    gtk_widget_show_all(scrolled);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(window->terminal_notebook), page_num);
    
    LOG_DEBUG("Terminal tab created");
}

// Close terminal tab
void terminal_close_tab(ErratiaWindow *window) {
    gint current_page = gtk_notebook_get_current_page(GTK_NOTEBOOK(window->terminal_notebook));
    close_terminal_tab_at_index(window, current_page);
}

// Close terminal tab at specific index
static void close_terminal_tab_at_index(ErratiaWindow *window, gint page_num) {
    if (page_num < 0) return;
    
    gint n_pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->terminal_notebook));
    
    // Don't close if it's the last tab
    if (n_pages > 1) {
        gtk_notebook_remove_page(GTK_NOTEBOOK(window->terminal_notebook), page_num);
        LOG_DEBUG("Closed terminal tab %d", page_num);
    } else {
        // If it's the last tab, hide the terminal instead
        terminal_hide(window);
    }
}

// Switch terminal tab
void terminal_switch_tab(ErratiaWindow *window, gint tab_index) {
    gtk_notebook_set_current_page(GTK_NOTEBOOK(window->terminal_notebook), tab_index);
}

// Set terminal font
void terminal_set_font(ErratiaWindow *window, const gchar *font_name) {
    PangoFontDescription *font_desc = pango_font_description_from_string(font_name);
    
    gint n_pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->terminal_notebook));
    for (gint i = 0; i < n_pages; i++) {
        GtkWidget *page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook), i);
        GList *children = gtk_container_get_children(GTK_CONTAINER(page));
        if (children && VTE_IS_TERMINAL(children->data)) {
            vte_terminal_set_font(VTE_TERMINAL(children->data), font_desc);
        }
        g_list_free(children);
    }
    
    pango_font_description_free(font_desc);
}

// Set terminal colors
void terminal_set_colors(ErratiaWindow *window) {
    // This can be expanded to support different color schemes
    // For now, using default dark theme set in terminal_new_tab
}

// Signal handlers

static void on_terminal_child_exited(VteTerminal *terminal, gint status, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    LOG_DEBUG("Terminal child exited with status: %d", status);
    
    // Respawn the shell
    const gchar *shell = g_getenv("SHELL");
    if (!shell) {
        shell = "/bin/bash";
    }
    
    gchar *argv[] = {(gchar *)shell, NULL};
    gchar **envp = g_get_environ();
    
    // Use the same logic as terminal_new_tab for directory
    gchar *working_dir = NULL;
    gboolean should_free_dir = FALSE;
    
    if (window->current_folder_path) {
        working_dir = window->current_folder_path;
    } else {
        EditorTab *tab = file_get_current_tab(window);
        if (tab && tab->filename) {
            gchar *dir = g_path_get_dirname(tab->filename);
            if (dir && g_file_test(dir, G_FILE_TEST_IS_DIR)) {
                working_dir = dir;
                should_free_dir = TRUE;
            }
        }
    }
    
    if (!working_dir) {
        working_dir = window->terminal_working_dir ? window->terminal_working_dir : g_get_home_dir();
    }
    
    vte_terminal_spawn_async(terminal,
                            VTE_PTY_DEFAULT,
                            working_dir,
                            argv,
                            envp,
                            G_SPAWN_DEFAULT,
                            NULL, NULL, NULL,
                            -1,
                            NULL,
                            NULL,
                            NULL);
    
    g_strfreev(envp);
    
    // Free the directory if we allocated it
    if (should_free_dir && working_dir) {
        g_free(working_dir);
    }
}

static void on_terminal_title_changed(VteTerminal *terminal, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    const gchar *title = vte_terminal_get_window_title(terminal);
    
    // Update tab label with terminal title
    GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(terminal));
    if (parent && GTK_IS_SCROLLED_WINDOW(parent)) {
        gint page_num = gtk_notebook_page_num(GTK_NOTEBOOK(window->terminal_notebook), parent);
        if (page_num >= 0 && title) {
            // Get the label widget from our custom tab label
            GtkWidget *label = g_object_get_data(G_OBJECT(parent), "tab-label");
            if (label && GTK_IS_LABEL(label)) {
                gtk_label_set_text(GTK_LABEL(label), title);
            }
        }
    }
}

static gboolean on_terminal_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Handle Ctrl+Shift+C for copy
    if ((event->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
        if (event->keyval == GDK_KEY_C || event->keyval == GDK_KEY_c) {
            terminal_copy(window);
            return TRUE;
        }
        // Handle Ctrl+Shift+V for paste
        else if (event->keyval == GDK_KEY_V || event->keyval == GDK_KEY_v) {
            terminal_paste(window);
            return TRUE;
        }
        // Handle Ctrl+Shift+T for new tab
        else if (event->keyval == GDK_KEY_T || event->keyval == GDK_KEY_t) {
            terminal_new_tab(window);
            return TRUE;
        }
        // Handle Ctrl+Shift+W to close tab
        else if (event->keyval == GDK_KEY_W || event->keyval == GDK_KEY_w) {
            terminal_close_tab(window);
            return TRUE;
        }
    }
    
    return FALSE;
}

// Helper function to create tab label with close button
static GtkWidget* create_tab_label_with_close(const gchar *text, GtkWidget *tab_content, ErratiaWindow *window) {
    // Create horizontal box for label and close button
    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    
    // Create label
    GtkWidget *label = gtk_label_new(text);
    gtk_box_pack_start(GTK_BOX(hbox), label, TRUE, TRUE, 0);
    
    // Create close button
    GtkWidget *close_button = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(close_button), GTK_RELIEF_NONE);
    gtk_widget_set_focus_on_click(close_button, FALSE);
    
    // Add close icon
    GtkWidget *close_icon = gtk_image_new_from_icon_name("window-close", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(close_button), close_icon);
    
    // Make button small
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider,
        "button { padding: 0px; min-width: 16px; min-height: 16px; }", -1, NULL);
    GtkStyleContext *context = gtk_widget_get_style_context(close_button);
    gtk_style_context_add_provider(context, GTK_STYLE_PROVIDER(provider),
                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
    
    // Store tab widget reference in button
    g_object_set_data(G_OBJECT(close_button), "tab-widget", tab_content);
    g_object_set_data(G_OBJECT(close_button), "window", window);
    
    // Connect close button signal
    g_signal_connect(close_button, "clicked", G_CALLBACK(on_terminal_tab_close_clicked), window);
    
    gtk_box_pack_start(GTK_BOX(hbox), close_button, FALSE, FALSE, 0);
    gtk_widget_show_all(hbox);
    
    // Store label widget for later updates
    g_object_set_data(G_OBJECT(tab_content), "tab-label", label);
    
    return hbox;
}

// Callback for close button on terminal tab
static void on_terminal_tab_close_clicked(GtkWidget *button, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    GtkWidget *tab_widget = g_object_get_data(G_OBJECT(button), "tab-widget");
    
    if (tab_widget) {
        gint page_num = gtk_notebook_page_num(GTK_NOTEBOOK(window->terminal_notebook), tab_widget);
        close_terminal_tab_at_index(window, page_num);
    }
}

// Handle right-click on terminal tabs for context menu
static gboolean on_terminal_tab_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Check for right-click
    if (event->type == GDK_BUTTON_PRESS && event->button == 3) {
        // Get the tab at click position
        gint x = event->x;
        gint y = event->y;
        
        // Find which tab was clicked
        gint n_pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->terminal_notebook));
        for (gint i = 0; i < n_pages; i++) {
            GtkWidget *page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(window->terminal_notebook), i);
            GtkWidget *tab_label = gtk_notebook_get_tab_label(GTK_NOTEBOOK(window->terminal_notebook), page);
            
            if (tab_label) {
                GtkAllocation allocation;
                gtk_widget_get_allocation(tab_label, &allocation);
                
                // Convert to notebook coordinates
                gint tab_x, tab_y;
                gtk_widget_translate_coordinates(tab_label, widget, 0, 0, &tab_x, &tab_y);
                
                // Check if click is within this tab
                if (x >= tab_x && x <= tab_x + allocation.width &&
                    y >= tab_y && y <= tab_y + allocation.height) {
                    
                    // Create context menu
                    GtkWidget *menu = gtk_menu_new();
                    
                    // Close terminal item
                    GtkWidget *close_item = gtk_menu_item_new_with_label("Close Terminal");
                    g_object_set_data(G_OBJECT(close_item), "page-num", GINT_TO_POINTER(i));
                    g_signal_connect(close_item, "activate",
                                   G_CALLBACK(on_terminal_context_close), window);
                    gtk_menu_shell_append(GTK_MENU_SHELL(menu), close_item);
                    
                    // Close other terminals item
                    if (n_pages > 1) {
                        GtkWidget *close_others_item = gtk_menu_item_new_with_label("Close Other Terminals");
                        g_object_set_data(G_OBJECT(close_others_item), "page-num", GINT_TO_POINTER(i));
                        g_signal_connect(close_others_item, "activate",
                                       G_CALLBACK(on_terminal_context_close_others), window);
                        gtk_menu_shell_append(GTK_MENU_SHELL(menu), close_others_item);
                    }
                    
                    // Separator
                    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
                    
                    // New terminal item
                    GtkWidget *new_item = gtk_menu_item_new_with_label("New Terminal");
                    g_signal_connect(new_item, "activate",
                                   G_CALLBACK(on_terminal_context_new), window);
                    gtk_menu_shell_append(GTK_MENU_SHELL(menu), new_item);
                    
                    gtk_widget_show_all(menu);
                    gtk_menu_popup_at_pointer(GTK_MENU(menu), (GdkEvent *)event);
                    
                    return TRUE;
                }
            }
        }
    }
    
    return FALSE;
}

// Context menu handlers
static void on_terminal_context_close(GtkMenuItem *item, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    gint page_num = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(item), "page-num"));
    close_terminal_tab_at_index(window, page_num);
}

static void on_terminal_context_close_others(GtkMenuItem *item, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    gint keep_page = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(item), "page-num"));
    gint n_pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(window->terminal_notebook));
    
    // Close all tabs except the specified one (iterate backwards to avoid index issues)
    for (gint i = n_pages - 1; i >= 0; i--) {
        if (i != keep_page) {
            gtk_notebook_remove_page(GTK_NOTEBOOK(window->terminal_notebook), i);
        }
    }
}

static void on_terminal_context_new(GtkMenuItem *item, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    terminal_new_tab(window);
}