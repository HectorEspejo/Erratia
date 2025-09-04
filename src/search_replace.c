#include "search_replace.h"
#include "file_manager.h"
#include "editor.h"
#include "logger.h"
#include "window.h"

#define SEARCH_HIGHLIGHT_TAG "search_highlight"
#define SEARCH_HIGHLIGHT_COLOR "#FFFF66"

typedef struct {
    GtkTextIter start;
    GtkTextIter end;
    gboolean found;
} SearchResult;

static SearchResult search_forward(GtkTextBuffer *buffer, const gchar *text, gboolean regex_mode);
static SearchResult search_backward(GtkTextBuffer *buffer, const gchar *text, gboolean regex_mode);
static void search_clear_highlights(GtkTextBuffer *buffer);
static void search_highlight_all(ErratiaWindow *window);

void search_init_buffer_tags(GtkSourceBuffer *buffer) {
    LOG_DEBUG("Initializing search highlight tag for buffer");
    gtk_text_buffer_create_tag(GTK_TEXT_BUFFER(buffer), SEARCH_HIGHLIGHT_TAG,
                                "background", SEARCH_HIGHLIGHT_COLOR,
                                "background-set", TRUE,
                                NULL);
}

void search_show_bar(ErratiaWindow *window) {
    gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(window->search_bar), TRUE);
    gtk_widget_grab_focus(window->search_entry);
    
    // Highlight all occurrences when showing the search bar
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    if (search_text && strlen(search_text) > 0) {
        search_highlight_all(window);
    }
}

void search_hide_bar(ErratiaWindow *window) {
    gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(window->search_bar), FALSE);
    
    EditorTab *tab = file_get_current_tab(window);
    if (tab) {
        // Clear highlights when hiding search bar
        search_clear_highlights(GTK_TEXT_BUFFER(tab->buffer));
        gtk_widget_grab_focus(tab->source_view);
    }
}

void search_find_next(ErratiaWindow *window) {
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    if (!search_text || strlen(search_text) == 0) return;
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    
    // First time searching - highlight all occurrences
    if (!gtk_text_buffer_get_has_selection(buffer)) {
        search_highlight_all(window);
    }
    
    SearchResult result = search_forward(buffer, search_text, FALSE);
    
    if (result.found) {
        gtk_text_buffer_select_range(buffer, &result.start, &result.end);
        GtkTextView *text_view = GTK_TEXT_VIEW(tab->source_view);
        gtk_text_view_scroll_to_iter(text_view, &result.start, 0.1, FALSE, 0.0, 0.0);
        LOG_DEBUG("Found next match for '%s'", search_text);
    } else {
        window_show_message(window, "No more matches found");
        LOG_DEBUG("No more matches found for '%s'", search_text);
    }
}

void search_find_previous(ErratiaWindow *window) {
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    if (!search_text || strlen(search_text) == 0) return;
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    
    // First time searching - highlight all occurrences
    if (!gtk_text_buffer_get_has_selection(buffer)) {
        search_highlight_all(window);
    }
    
    SearchResult result = search_backward(buffer, search_text, FALSE);
    
    if (result.found) {
        gtk_text_buffer_select_range(buffer, &result.start, &result.end);
        GtkTextView *text_view = GTK_TEXT_VIEW(tab->source_view);
        gtk_text_view_scroll_to_iter(text_view, &result.start, 0.1, FALSE, 0.0, 0.0);
        LOG_DEBUG("Found previous match for '%s'", search_text);
    } else {
        window_show_message(window, "No more matches found");
        LOG_DEBUG("No more matches found for '%s'", search_text);
    }
}

void search_replace(ErratiaWindow *window) {
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    const gchar *replace_text = gtk_entry_get_text(GTK_ENTRY(window->replace_entry));
    
    if (!search_text || strlen(search_text) == 0) return;
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start, end;
    
    if (gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        gchar *selected_text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
        
        if (g_strcmp0(selected_text, search_text) == 0) {
            gtk_text_buffer_delete(buffer, &start, &end);
            gtk_text_buffer_insert(buffer, &start, replace_text, -1);
        }
        
        g_free(selected_text);
    }
    
    search_find_next(window);
}

void search_replace_all(ErratiaWindow *window) {
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    const gchar *replace_text = gtk_entry_get_text(GTK_ENTRY(window->replace_entry));
    
    if (!search_text || strlen(search_text) == 0) return;
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start, end;
    gint count = 0;
    
    gtk_text_buffer_get_start_iter(buffer, &start);
    
    while (gtk_text_iter_forward_search(&start, search_text,
                                        GTK_TEXT_SEARCH_TEXT_ONLY,
                                        &start, &end, NULL)) {
        gtk_text_buffer_delete(buffer, &start, &end);
        gtk_text_buffer_insert(buffer, &start, replace_text, -1);
        count++;
    }
    
    gchar *message = g_strdup_printf("%d occurrences replaced", count);
    window_show_message(window, message);
    g_free(message);
}

void search_set_regex_mode(ErratiaWindow *window, gboolean regex) {
}

static SearchResult search_forward(GtkTextBuffer *buffer, const gchar *text, gboolean regex_mode) {
    SearchResult result = {0};
    GtkTextIter cursor, match_start, match_end;
    
    gtk_text_buffer_get_iter_at_mark(buffer, &cursor, gtk_text_buffer_get_insert(buffer));
    
    if (gtk_text_buffer_get_has_selection(buffer)) {
        gtk_text_buffer_get_selection_bounds(buffer, NULL, &cursor);
    }
    
    if (regex_mode) {
        GError *error = NULL;
        GRegex *regex = g_regex_new(text, G_REGEX_MULTILINE, 0, &error);
        
        if (regex) {
            GtkTextIter buffer_end;
            gtk_text_buffer_get_end_iter(buffer, &buffer_end);
            gchar *buffer_text = gtk_text_buffer_get_text(buffer, &cursor, &buffer_end, FALSE);
            
            GMatchInfo *match_info;
            if (g_regex_match(regex, buffer_text, 0, &match_info)) {
                gint start_pos, end_pos;
                g_match_info_fetch_pos(match_info, 0, &start_pos, &end_pos);
                
                result.start = cursor;
                result.end = cursor;
                gtk_text_iter_forward_chars(&result.start, g_utf8_pointer_to_offset(buffer_text, buffer_text + start_pos));
                gtk_text_iter_forward_chars(&result.end, g_utf8_pointer_to_offset(buffer_text, buffer_text + end_pos));
                result.found = TRUE;
            }
            
            g_match_info_free(match_info);
            g_regex_unref(regex);
            g_free(buffer_text);
        }
        
        if (error) {
            g_error_free(error);
        }
    } else {
        result.found = gtk_text_iter_forward_search(&cursor, text,
                                                    GTK_TEXT_SEARCH_TEXT_ONLY,
                                                    &match_start, &match_end, NULL);
        if (result.found) {
            result.start = match_start;
            result.end = match_end;
        }
    }
    
    return result;
}

static SearchResult search_backward(GtkTextBuffer *buffer, const gchar *text, gboolean regex_mode) {
    SearchResult result = {0};
    GtkTextIter cursor, match_start, match_end;
    
    gtk_text_buffer_get_iter_at_mark(buffer, &cursor, gtk_text_buffer_get_insert(buffer));
    
    if (gtk_text_buffer_get_has_selection(buffer)) {
        gtk_text_buffer_get_selection_bounds(buffer, &cursor, NULL);
    }
    
    result.found = gtk_text_iter_backward_search(&cursor, text,
                                                 GTK_TEXT_SEARCH_TEXT_ONLY,
                                                 &match_start, &match_end, NULL);
    if (result.found) {
        result.start = match_start;
        result.end = match_end;
    }
    
    return result;
}

static void search_clear_highlights(GtkTextBuffer *buffer) {
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buffer, &start, &end);
    gtk_text_buffer_remove_tag_by_name(buffer, SEARCH_HIGHLIGHT_TAG, &start, &end);
    LOG_DEBUG("Cleared search highlights");
}

static void search_highlight_all(ErratiaWindow *window) {
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(window->search_entry));
    if (!search_text || strlen(search_text) == 0) return;
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    
    // Clear previous highlights
    search_clear_highlights(buffer);
    
    // Get start iterator
    GtkTextIter iter, match_start, match_end;
    gtk_text_buffer_get_start_iter(buffer, &iter);
    
    gint count = 0;
    
    // Find and highlight all occurrences
    while (gtk_text_iter_forward_search(&iter, search_text,
                                        GTK_TEXT_SEARCH_TEXT_ONLY,
                                        &match_start, &match_end, NULL)) {
        gtk_text_buffer_apply_tag_by_name(buffer, SEARCH_HIGHLIGHT_TAG,
                                          &match_start, &match_end);
        iter = match_end;
        count++;
    }
    
    LOG_INFO("Highlighted %d occurrences of '%s'", count, search_text);
}

void on_search_entry_changed(GtkSearchEntry *entry, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    const gchar *search_text = gtk_entry_get_text(GTK_ENTRY(entry));
    
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    
    if (!search_text || strlen(search_text) == 0) {
        // Clear highlights if search is empty
        search_clear_highlights(buffer);
    } else {
        // Highlight all matches as user types
        search_highlight_all(window);
    }
}