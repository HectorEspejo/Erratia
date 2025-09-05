#include "editor.h"
#include "markdown_preview.h"
#include "window.h"
#include "outline.h"
#include "logger.h"
#include "search_replace.h"
#include "markdown_toolbar.h"
#include "file_manager.h"

static void on_buffer_changed(GtkTextBuffer *buffer, gpointer user_data);
static void on_cursor_moved(GtkTextBuffer *buffer, GParamSpec *pspec, gpointer user_data);
static gboolean on_source_view_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data);
static gboolean set_initial_paned_position(gpointer user_data);

EditorTab* editor_create_tab(ErratiaWindow *window) {
    LOG_DEBUG("Creating new editor tab");
    EditorTab *tab = g_malloc0(sizeof(EditorTab));
    
    tab->paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    
    tab->scrolled_window = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(tab->scrolled_window),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    
    tab->source_view = GTK_WIDGET(gtk_source_view_new());
    GtkSourceView *source_view = GTK_SOURCE_VIEW(tab->source_view);
    
    gtk_source_view_set_show_line_numbers(source_view, TRUE);
    gtk_source_view_set_show_line_marks(source_view, TRUE);
    gtk_source_view_set_auto_indent(source_view, TRUE);
    gtk_source_view_set_indent_on_tab(source_view, TRUE);
    gtk_source_view_set_tab_width(source_view, 4);
    gtk_source_view_set_highlight_current_line(source_view, TRUE);
    gtk_source_view_set_show_right_margin(source_view, FALSE);
    gtk_source_view_set_right_margin_position(source_view, 80);
    gtk_source_view_set_smart_backspace(source_view, TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(source_view), GTK_WRAP_WORD_CHAR);
    
    GtkSourceLanguageManager *lang_manager = gtk_source_language_manager_get_default();
    GtkSourceStyleSchemeManager *style_manager = gtk_source_style_scheme_manager_get_default();
    GtkSourceStyleScheme *style_scheme = gtk_source_style_scheme_manager_get_scheme(style_manager, "classic");
    
    if (style_scheme) {
        LOG_DEBUG("Applied style scheme: classic");
    } else {
        LOG_WARNING("Failed to apply style scheme: classic");
    }
    
    tab->buffer = gtk_source_buffer_new(NULL);
    gtk_source_buffer_set_style_scheme(tab->buffer, style_scheme);
    gtk_text_view_set_buffer(GTK_TEXT_VIEW(source_view), GTK_TEXT_BUFFER(tab->buffer));
    
    // Initialize search highlight tags
    search_init_buffer_tags(tab->buffer);
    
    g_signal_connect(tab->buffer, "changed", G_CALLBACK(on_buffer_changed), tab);
    g_signal_connect(tab->buffer, "notify::cursor-position", G_CALLBACK(on_cursor_moved), window);
    
    // Connect right-click handler for context menu
    g_signal_connect(tab->source_view, "button-press-event", G_CALLBACK(on_source_view_button_press), window);
    
    gtk_container_add(GTK_CONTAINER(tab->scrolled_window), tab->source_view);
    
    tab->webview = webkit_web_view_new();
    GtkWidget *webview_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(webview_scroll), tab->webview);
    
    gtk_paned_pack1(GTK_PANED(tab->paned), tab->scrolled_window, TRUE, TRUE);
    gtk_paned_pack2(GTK_PANED(tab->paned), webview_scroll, TRUE, FALSE);
    
    // Make sure all widgets are shown except webview
    gtk_widget_show_all(tab->paned);
    gtk_widget_hide(webview_scroll);
    
    tab->modified = FALSE;
    tab->preview_mode = FALSE;
    tab->filename = NULL;
    tab->tab_label = NULL;
    tab->tab_box = NULL;
    
    // Set initial paned position after widget is realized
    g_idle_add(set_initial_paned_position, tab);
    
    return tab;
}

void editor_destroy_tab(EditorTab *tab) {
    if (tab->filename) {
        g_free(tab->filename);
    }
    g_free(tab);
}

void editor_load_file(EditorTab *tab, const gchar *filename) {
    LOG_INFO("Loading file: %s", filename);
    gchar *contents;
    gsize length;
    GError *error = NULL;
    
    if (g_file_get_contents(filename, &contents, &length, &error)) {
        gtk_text_buffer_set_text(GTK_TEXT_BUFFER(tab->buffer), contents, length);
        g_free(contents);
        
        LOG_DEBUG("File loaded successfully, size: %lu bytes", (unsigned long)length);
        
        if (tab->filename) {
            g_free(tab->filename);
        }
        tab->filename = g_strdup(filename);
        tab->modified = FALSE;
        
        const gchar *content_type = g_content_type_guess(filename, NULL, 0, NULL);
        LOG_DEBUG("Content type detected: %s", content_type ? content_type : "unknown");
        
        GtkSourceLanguageManager *lang_manager = gtk_source_language_manager_get_default();
        GtkSourceLanguage *language = gtk_source_language_manager_guess_language(lang_manager, filename, content_type);
        
        if (language) {
            const gchar *lang_name = gtk_source_language_get_name(language);
            const gchar *lang_id = gtk_source_language_get_id(language);
            gtk_source_buffer_set_language(tab->buffer, language);
            logger_log_language_detection(filename, lang_name);
            LOG_DEBUG("Language ID: %s, Name: %s", lang_id, lang_name);
            logger_log_feature_status("Syntax Highlighting", TRUE, lang_name);
        } else {
            logger_log_language_detection(filename, NULL);
            LOG_WARNING("No language detected for file: %s", filename);
        }
        
        if (g_str_has_suffix(filename, ".md") || g_str_has_suffix(filename, ".markdown")) {
            LOG_DEBUG("Markdown file detected, updating preview");
            editor_update_preview(tab);
            
            // Update markdown toolbar visibility
            ErratiaWindow *window = g_object_get_data(G_OBJECT(gtk_widget_get_toplevel(tab->source_view)), "erratia-window");
            if (window) {
                markdown_toolbar_update_state(window);
            }
        }
    } else {
        if (error) {
            LOG_ERROR("Failed to load file %s: %s", filename, error->message);
            g_printerr("Error loading file: %s\n", error->message);
            g_error_free(error);
        }
        logger_log_file_operation("load", filename, FALSE);
    }
}

void editor_save_file(EditorTab *tab, const gchar *filename) {
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(GTK_TEXT_BUFFER(tab->buffer), &start, &end);
    gchar *text = gtk_text_buffer_get_text(GTK_TEXT_BUFFER(tab->buffer), &start, &end, FALSE);
    
    GError *error = NULL;
    if (g_file_set_contents(filename, text, -1, &error)) {
        // If filename is the same as tab->filename, we need to be careful not to free it
        // before duplicating it, as they might point to the same memory
        if (tab->filename != filename) {
            if (tab->filename) {
                g_free(tab->filename);
            }
            tab->filename = g_strdup(filename);
        }
        tab->modified = FALSE;
    } else {
        if (error) {
            g_printerr("Error saving file: %s\n", error->message);
            g_error_free(error);
        }
    }
    
    g_free(text);
}

void editor_set_language(EditorTab *tab, const gchar *language_id) {
    GtkSourceLanguageManager *lang_manager = gtk_source_language_manager_get_default();
    GtkSourceLanguage *language = gtk_source_language_manager_get_language(lang_manager, language_id);
    
    if (language) {
        gtk_source_buffer_set_language(tab->buffer, language);
    }
}

void editor_toggle_preview(EditorTab *tab) {
    tab->preview_mode = !tab->preview_mode;
    LOG_INFO("Preview mode toggled: %s", tab->preview_mode ? "ON" : "OFF");
    logger_log_feature_status("Markdown Preview", tab->preview_mode, 
                             tab->filename ? tab->filename : "current buffer");
    
    GtkWidget *parent = gtk_widget_get_parent(tab->webview);
    if (tab->preview_mode) {
        gtk_widget_show(parent);
        editor_update_preview(tab);
        
        // Set paned position to show preview (split view)
        GtkAllocation allocation;
        gtk_widget_get_allocation(GTK_WIDGET(tab->paned), &allocation);
        gtk_paned_set_position(GTK_PANED(tab->paned), allocation.width / 2);
        LOG_DEBUG("Preview pane shown, split at %dpx", allocation.width / 2);
    } else {
        gtk_widget_hide(parent);
        
        // Set paned position to maximum to completely hide the right panel
        GtkAllocation allocation;
        gtk_widget_get_allocation(GTK_WIDGET(tab->paned), &allocation);
        gtk_paned_set_position(GTK_PANED(tab->paned), allocation.width);
        LOG_DEBUG("Preview pane completely hidden");
    }
}

void editor_update_preview(EditorTab *tab) {
    if (!tab->preview_mode) return;
    
    LOG_DEBUG("Updating markdown preview");
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(GTK_TEXT_BUFFER(tab->buffer), &start, &end);
    gchar *text = gtk_text_buffer_get_text(GTK_TEXT_BUFFER(tab->buffer), &start, &end, FALSE);
    
    gsize text_len = strlen(text);
    LOG_DEBUG("Converting %lu bytes of markdown to HTML", (unsigned long)text_len);
    
    gchar *html = markdown_to_html(text);
    gsize html_len = strlen(html);
    LOG_DEBUG("Generated HTML size: %lu bytes", (unsigned long)html_len);
    
    webkit_web_view_load_html(WEBKIT_WEB_VIEW(tab->webview), html, NULL);
    LOG_DEBUG("HTML loaded into WebKit view");
    
    g_free(text);
    g_free(html);
}

GtkSourceView* editor_get_source_view(EditorTab *tab) {
    return GTK_SOURCE_VIEW(tab->source_view);
}

gboolean editor_is_modified(EditorTab *tab) {
    return tab->modified;
}

static void on_buffer_changed(GtkTextBuffer *buffer, gpointer user_data) {
    EditorTab *tab = (EditorTab *)user_data;
    gboolean was_modified = tab->modified;
    tab->modified = TRUE;
    
    // Update tab label if modification state changed
    if (!was_modified) {
        file_update_tab_label(tab);
    }
    
    if (tab->preview_mode) {
        editor_update_preview(tab);
    }
    
    // Update outline for markdown files
    if (tab->filename && (g_str_has_suffix(tab->filename, ".md") || g_str_has_suffix(tab->filename, ".markdown"))) {
        GtkTextIter start, end;
        gtk_text_buffer_get_bounds(buffer, &start, &end);
        gchar *text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
        
        // Find the window containing this tab
        GtkWidget *toplevel = gtk_widget_get_toplevel(GTK_WIDGET(tab->source_view));
        if (GTK_IS_WINDOW(toplevel)) {
            ErratiaWindow *window = g_object_get_data(G_OBJECT(toplevel), "erratia-window");
            if (window) {
                outline_update(window, text);
            }
        }
        
        g_free(text);
    }
}

static void on_cursor_moved(GtkTextBuffer *buffer, GParamSpec *pspec, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    GtkTextIter cursor;
    gtk_text_buffer_get_iter_at_mark(buffer, &cursor, gtk_text_buffer_get_insert(buffer));
    
    gint line = gtk_text_iter_get_line(&cursor) + 1;
    gint column = gtk_text_iter_get_line_offset(&cursor) + 1;
    
    window_update_statusbar(window, line, column);
}

static gboolean on_source_view_button_press(GtkWidget *widget, GdkEventButton *event, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    
    // Check for right-click
    if (event->button == 3 && event->type == GDK_BUTTON_PRESS) {
        // Only show markdown context menu for markdown files
        if (window->is_markdown_file) {
            markdown_show_context_menu(window, event);
            return TRUE; // Event handled
        }
    }
    
    return FALSE; // Let default handler process the event
}

// Helper function to set initial paned position
static gboolean set_initial_paned_position(gpointer user_data) {
    EditorTab *tab = (EditorTab *)user_data;
    
    if (!tab->preview_mode) {
        // Get the allocation of the paned widget
        GtkAllocation allocation;
        gtk_widget_get_allocation(GTK_WIDGET(tab->paned), &allocation);
        
        // Set position to maximum width to hide preview completely
        if (allocation.width > 0) {
            gtk_paned_set_position(GTK_PANED(tab->paned), allocation.width);
            LOG_DEBUG("Initial paned position set to %d (preview hidden)", allocation.width);
        }
    }
    
    return FALSE; // Remove idle callback
}