#include "markdown_toolbar.h"
#include "file_manager.h"
#include "editor.h"
#include "logger.h"
#include "markdown_preview.h"

// Helper function to wrap selected text with markers
static void wrap_selection(GtkTextBuffer *buffer, const gchar *prefix, const gchar *suffix) {
    GtkTextIter start, end;
    
    if (!gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        // No selection, insert at cursor
        gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        gtk_text_buffer_insert(buffer, &start, prefix, -1);
        if (suffix && strlen(suffix) > 0) {
            gtk_text_buffer_insert(buffer, &start, suffix, -1);
            // Move cursor between markers
            gtk_text_iter_backward_chars(&start, strlen(suffix));
            gtk_text_buffer_place_cursor(buffer, &start);
        }
        return;
    }
    
    // Get selected text
    gchar *selected_text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
    
    // Create wrapped text
    gchar *wrapped_text = g_strdup_printf("%s%s%s", prefix, selected_text, suffix ? suffix : "");
    
    // Replace selection
    gtk_text_buffer_delete(buffer, &start, &end);
    gtk_text_buffer_insert(buffer, &start, wrapped_text, -1);
    
    // Reselect the formatted text
    GtkTextIter new_end = start;
    gtk_text_iter_forward_chars(&new_end, g_utf8_strlen(wrapped_text, -1));
    gtk_text_buffer_select_range(buffer, &start, &new_end);
    
    g_free(selected_text);
    g_free(wrapped_text);
}

// Helper function to add prefix to each selected line
static void prefix_lines(GtkTextBuffer *buffer, const gchar *prefix) {
    GtkTextIter start, end;
    
    if (!gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        // No selection, add prefix to current line
        gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        gtk_text_iter_set_line_offset(&start, 0);
        gtk_text_buffer_insert(buffer, &start, prefix, -1);
        return;
    }
    
    // Get line numbers
    gint start_line = gtk_text_iter_get_line(&start);
    gint end_line = gtk_text_iter_get_line(&end);
    
    // Process each line
    for (gint line = start_line; line <= end_line; line++) {
        GtkTextIter line_start;
        gtk_text_buffer_get_iter_at_line(buffer, &line_start, line);
        gtk_text_buffer_insert(buffer, &line_start, prefix, -1);
    }
}

// Formatting functions
void markdown_format_bold(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    wrap_selection(GTK_TEXT_BUFFER(tab->buffer), "**", "**");
    LOG_DEBUG("Applied bold formatting");
}

void markdown_format_italic(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    wrap_selection(GTK_TEXT_BUFFER(tab->buffer), "*", "*");
    LOG_DEBUG("Applied italic formatting");
}

void markdown_format_code_inline(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    wrap_selection(GTK_TEXT_BUFFER(tab->buffer), "`", "`");
    LOG_DEBUG("Applied inline code formatting");
}

void markdown_format_code_block(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start, end;
    
    if (gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        // Wrap selection in code block
        gchar *selected_text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
        gchar *wrapped_text = g_strdup_printf("```\n%s\n```", selected_text);
        
        gtk_text_buffer_delete(buffer, &start, &end);
        gtk_text_buffer_insert(buffer, &start, wrapped_text, -1);
        
        g_free(selected_text);
        g_free(wrapped_text);
    } else {
        // Insert empty code block
        gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        gtk_text_buffer_insert(buffer, &start, "```\n\n```", -1);
        
        // Move cursor inside block
        gtk_text_iter_backward_chars(&start, 4);
        gtk_text_buffer_place_cursor(buffer, &start);
    }
    
    LOG_DEBUG("Applied code block formatting");
}

void markdown_format_link(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start, end;
    gchar *link_text = NULL;
    
    // Get selected text if any
    if (gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        link_text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
    }
    
    // Create dialog for URL input
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Insert Link",
                                                    GTK_WINDOW(window->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_OK", GTK_RESPONSE_OK,
                                                    NULL);
    
    GtkWidget *content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 10);
    
    GtkWidget *text_label = gtk_label_new("Link Text:");
    GtkWidget *text_entry = gtk_entry_new();
    if (link_text) {
        gtk_entry_set_text(GTK_ENTRY(text_entry), link_text);
    }
    
    GtkWidget *url_label = gtk_label_new("URL:");
    GtkWidget *url_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(url_entry), "https://example.com");
    
    gtk_grid_attach(GTK_GRID(grid), text_label, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), text_entry, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), url_label, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), url_entry, 1, 1, 1, 1);
    
    gtk_widget_set_hexpand(text_entry, TRUE);
    gtk_widget_set_hexpand(url_entry, TRUE);
    
    gtk_container_add(GTK_CONTAINER(content_area), grid);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *text = gtk_entry_get_text(GTK_ENTRY(text_entry));
        const gchar *url = gtk_entry_get_text(GTK_ENTRY(url_entry));
        
        gchar *link = g_strdup_printf("[%s](%s)", text, url);
        
        if (gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
            gtk_text_buffer_delete(buffer, &start, &end);
        } else {
            gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        }
        
        gtk_text_buffer_insert(buffer, &start, link, -1);
        g_free(link);
    }
    
    gtk_widget_destroy(dialog);
    if (link_text) g_free(link_text);
    
    LOG_DEBUG("Inserted link");
}

void markdown_format_image(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start;
    
    // Create dialog for image input
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Insert Image",
                                                    GTK_WINDOW(window->window),
                                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_OK", GTK_RESPONSE_OK,
                                                    NULL);
    
    GtkWidget *content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 10);
    
    GtkWidget *alt_label = gtk_label_new("Alt Text:");
    GtkWidget *alt_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(alt_entry), "Image description");
    
    GtkWidget *url_label = gtk_label_new("Image URL:");
    GtkWidget *url_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(url_entry), "https://example.com/image.png");
    
    gtk_grid_attach(GTK_GRID(grid), alt_label, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), alt_entry, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), url_label, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), url_entry, 1, 1, 1, 1);
    
    gtk_widget_set_hexpand(alt_entry, TRUE);
    gtk_widget_set_hexpand(url_entry, TRUE);
    
    gtk_container_add(GTK_CONTAINER(content_area), grid);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar *alt = gtk_entry_get_text(GTK_ENTRY(alt_entry));
        const gchar *url = gtk_entry_get_text(GTK_ENTRY(url_entry));
        
        gchar *image = g_strdup_printf("![%s](%s)", alt, url);
        
        gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        gtk_text_buffer_insert(buffer, &start, image, -1);
        
        g_free(image);
    }
    
    gtk_widget_destroy(dialog);
    LOG_DEBUG("Inserted image");
}

void markdown_format_heading(ErratiaWindow *window, gint level) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    // Create heading prefix
    gchar *prefix = g_strnfill(level, '#');
    gchar *heading_prefix = g_strdup_printf("%s ", prefix);
    
    prefix_lines(GTK_TEXT_BUFFER(tab->buffer), heading_prefix);
    
    g_free(prefix);
    g_free(heading_prefix);
    
    LOG_DEBUG("Applied heading level %d", level);
}

void markdown_format_unordered_list(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    prefix_lines(GTK_TEXT_BUFFER(tab->buffer), "- ");
    LOG_DEBUG("Applied unordered list formatting");
}

void markdown_format_ordered_list(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter start, end;
    
    if (!gtk_text_buffer_get_selection_bounds(buffer, &start, &end)) {
        // No selection, add number to current line
        gtk_text_buffer_get_iter_at_mark(buffer, &start, gtk_text_buffer_get_insert(buffer));
        gtk_text_iter_set_line_offset(&start, 0);
        gtk_text_buffer_insert(buffer, &start, "1. ", -1);
        return;
    }
    
    // Get line numbers
    gint start_line = gtk_text_iter_get_line(&start);
    gint end_line = gtk_text_iter_get_line(&end);
    
    // Process each line with incrementing numbers
    gint number = 1;
    for (gint line = start_line; line <= end_line; line++) {
        GtkTextIter line_start;
        gtk_text_buffer_get_iter_at_line(buffer, &line_start, line);
        
        gchar *prefix = g_strdup_printf("%d. ", number++);
        gtk_text_buffer_insert(buffer, &line_start, prefix, -1);
        g_free(prefix);
    }
    
    LOG_DEBUG("Applied ordered list formatting");
}

void markdown_format_blockquote(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    prefix_lines(GTK_TEXT_BUFFER(tab->buffer), "> ");
    LOG_DEBUG("Applied blockquote formatting");
}

void markdown_format_horizontal_rule(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter iter;
    
    gtk_text_buffer_get_iter_at_mark(buffer, &iter, gtk_text_buffer_get_insert(buffer));
    
    // Ensure we're at start of line
    if (gtk_text_iter_get_line_offset(&iter) > 0) {
        gtk_text_buffer_insert(buffer, &iter, "\n", -1);
    }
    
    gtk_text_buffer_insert(buffer, &iter, "---\n", -1);
    LOG_DEBUG("Inserted horizontal rule");
}

void markdown_format_strikethrough(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    wrap_selection(GTK_TEXT_BUFFER(tab->buffer), "~~", "~~");
    LOG_DEBUG("Applied strikethrough formatting");
}

void markdown_format_table(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTextBuffer *buffer = GTK_TEXT_BUFFER(tab->buffer);
    GtkTextIter iter;
    
    gtk_text_buffer_get_iter_at_mark(buffer, &iter, gtk_text_buffer_get_insert(buffer));
    
    // Insert table template
    const gchar *table_template = 
        "| Header 1 | Header 2 | Header 3 |\n"
        "|----------|----------|----------|\n"
        "| Cell 1   | Cell 2   | Cell 3   |\n"
        "| Cell 4   | Cell 5   | Cell 6   |\n";
    
    gtk_text_buffer_insert(buffer, &iter, table_template, -1);
    LOG_DEBUG("Inserted table template");
}

// Callback functions for toolbar buttons
static void on_bold_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_bold((ErratiaWindow *)user_data);
}

static void on_italic_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_italic((ErratiaWindow *)user_data);
}

static void on_code_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_code_inline((ErratiaWindow *)user_data);
}

static void on_code_block_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_code_block((ErratiaWindow *)user_data);
}

static void on_link_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_link((ErratiaWindow *)user_data);
}

static void on_image_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_image((ErratiaWindow *)user_data);
}

static void on_h1_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_heading((ErratiaWindow *)user_data, 1);
}

static void on_h2_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_heading((ErratiaWindow *)user_data, 2);
}

static void on_h3_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_heading((ErratiaWindow *)user_data, 3);
}

static void on_ul_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_unordered_list((ErratiaWindow *)user_data);
}

static void on_ol_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_ordered_list((ErratiaWindow *)user_data);
}

static void on_quote_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_blockquote((ErratiaWindow *)user_data);
}

static void on_hr_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_horizontal_rule((ErratiaWindow *)user_data);
}

static void on_strike_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_strikethrough((ErratiaWindow *)user_data);
}

static void on_table_clicked(GtkWidget *button, gpointer user_data) {
    markdown_format_table((ErratiaWindow *)user_data);
}

// Create markdown toolbar
GtkWidget* markdown_toolbar_create(ErratiaWindow *window) {
    GtkWidget *toolbar = gtk_toolbar_new();
    gtk_toolbar_set_style(GTK_TOOLBAR(toolbar), GTK_TOOLBAR_ICONS);
    
    // Bold button
    GtkToolItem *bold_button = gtk_tool_button_new(
        gtk_image_new_from_icon_name("format-text-bold", GTK_ICON_SIZE_SMALL_TOOLBAR), "Bold");
    gtk_tool_item_set_tooltip_text(bold_button, "Bold (Ctrl+B)");
    g_signal_connect(bold_button, "clicked", G_CALLBACK(on_bold_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), bold_button, -1);
    
    // Italic button
    GtkToolItem *italic_button = gtk_tool_button_new(
        gtk_image_new_from_icon_name("format-text-italic", GTK_ICON_SIZE_SMALL_TOOLBAR), "Italic");
    gtk_tool_item_set_tooltip_text(italic_button, "Italic (Ctrl+I)");
    g_signal_connect(italic_button, "clicked", G_CALLBACK(on_italic_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), italic_button, -1);
    
    // Strikethrough button
    GtkToolItem *strike_button = gtk_tool_button_new(
        gtk_image_new_from_icon_name("format-text-strikethrough", GTK_ICON_SIZE_SMALL_TOOLBAR), "Strikethrough");
    gtk_tool_item_set_tooltip_text(strike_button, "Strikethrough");
    g_signal_connect(strike_button, "clicked", G_CALLBACK(on_strike_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), strike_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Code inline button
    GtkWidget *code_label = gtk_label_new("<>");
    GtkToolItem *code_button = gtk_tool_button_new(code_label, "Code");
    gtk_tool_item_set_tooltip_text(code_button, "Inline Code (Ctrl+`)");
    g_signal_connect(code_button, "clicked", G_CALLBACK(on_code_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), code_button, -1);
    
    // Code block button
    GtkWidget *codeblock_label = gtk_label_new("[<>]");
    GtkToolItem *codeblock_button = gtk_tool_button_new(codeblock_label, "Code Block");
    gtk_tool_item_set_tooltip_text(codeblock_button, "Code Block (Ctrl+Shift+C)");
    g_signal_connect(codeblock_button, "clicked", G_CALLBACK(on_code_block_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), codeblock_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Heading buttons
    GtkWidget *h1_label = gtk_label_new("H1");
    GtkToolItem *h1_button = gtk_tool_button_new(h1_label, "Heading 1");
    gtk_tool_item_set_tooltip_text(h1_button, "Heading 1 (Ctrl+1)");
    g_signal_connect(h1_button, "clicked", G_CALLBACK(on_h1_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), h1_button, -1);
    
    GtkWidget *h2_label = gtk_label_new("H2");
    GtkToolItem *h2_button = gtk_tool_button_new(h2_label, "Heading 2");
    gtk_tool_item_set_tooltip_text(h2_button, "Heading 2 (Ctrl+2)");
    g_signal_connect(h2_button, "clicked", G_CALLBACK(on_h2_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), h2_button, -1);
    
    GtkWidget *h3_label = gtk_label_new("H3");
    GtkToolItem *h3_button = gtk_tool_button_new(h3_label, "Heading 3");
    gtk_tool_item_set_tooltip_text(h3_button, "Heading 3 (Ctrl+3)");
    g_signal_connect(h3_button, "clicked", G_CALLBACK(on_h3_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), h3_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // List buttons
    // Try multiple icon names for better compatibility
    GtkWidget *ul_icon = NULL;
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "format-unordered-list")) {
        ul_icon = gtk_image_new_from_icon_name("format-unordered-list", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "format-list-unordered")) {
        ul_icon = gtk_image_new_from_icon_name("format-list-unordered", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "view-list-symbolic")) {
        ul_icon = gtk_image_new_from_icon_name("view-list-symbolic", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else {
        // Fallback to text label
        ul_icon = gtk_label_new("• —");
    }
    GtkToolItem *ul_button = gtk_tool_button_new(ul_icon, "Bullet List");
    gtk_tool_item_set_tooltip_text(ul_button, "Unordered List (Ctrl+Shift+L)");
    g_signal_connect(ul_button, "clicked", G_CALLBACK(on_ul_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), ul_button, -1);
    
    GtkWidget *ol_icon = NULL;
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "format-ordered-list")) {
        ol_icon = gtk_image_new_from_icon_name("format-ordered-list", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "format-list-ordered")) {
        ol_icon = gtk_image_new_from_icon_name("format-list-ordered", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "format-justify-left")) {
        ol_icon = gtk_image_new_from_icon_name("format-justify-left", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else {
        // Fallback to text label
        ol_icon = gtk_label_new("1.");
    }
    GtkToolItem *ol_button = gtk_tool_button_new(ol_icon, "Numbered List");
    gtk_tool_item_set_tooltip_text(ol_button, "Ordered List (Ctrl+Shift+O)");
    g_signal_connect(ol_button, "clicked", G_CALLBACK(on_ol_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), ol_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Quote button
    GtkWidget *quote_label = gtk_label_new("\"");
    GtkToolItem *quote_button = gtk_tool_button_new(quote_label, "Quote");
    gtk_tool_item_set_tooltip_text(quote_button, "Blockquote (Ctrl+Shift+>)");
    g_signal_connect(quote_button, "clicked", G_CALLBACK(on_quote_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), quote_button, -1);
    
    // Link button
    GtkToolItem *link_button = gtk_tool_button_new(
        gtk_image_new_from_icon_name("insert-link", GTK_ICON_SIZE_SMALL_TOOLBAR), "Link");
    gtk_tool_item_set_tooltip_text(link_button, "Insert Link (Ctrl+K)");
    g_signal_connect(link_button, "clicked", G_CALLBACK(on_link_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), link_button, -1);
    
    // Image button
    GtkToolItem *image_button = gtk_tool_button_new(
        gtk_image_new_from_icon_name("insert-image", GTK_ICON_SIZE_SMALL_TOOLBAR), "Image");
    gtk_tool_item_set_tooltip_text(image_button, "Insert Image");
    g_signal_connect(image_button, "clicked", G_CALLBACK(on_image_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), image_button, -1);
    
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), gtk_separator_tool_item_new(), -1);
    
    // Horizontal rule button
    GtkWidget *hr_label = gtk_label_new("—");
    GtkToolItem *hr_button = gtk_tool_button_new(hr_label, "Horizontal Rule");
    gtk_tool_item_set_tooltip_text(hr_button, "Horizontal Rule");
    g_signal_connect(hr_button, "clicked", G_CALLBACK(on_hr_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), hr_button, -1);
    
    // Table button
    GtkWidget *table_icon = NULL;
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "insert-table")) {
        table_icon = gtk_image_new_from_icon_name("insert-table", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "table")) {
        table_icon = gtk_image_new_from_icon_name("table", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "x-office-spreadsheet")) {
        table_icon = gtk_image_new_from_icon_name("x-office-spreadsheet", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "view-grid-symbolic")) {
        table_icon = gtk_image_new_from_icon_name("view-grid-symbolic", GTK_ICON_SIZE_SMALL_TOOLBAR);
    } else {
        // Fallback to text label that looks like a table
        table_icon = gtk_label_new("⊞");
    }
    GtkToolItem *table_button = gtk_tool_button_new(table_icon, "Table");
    gtk_tool_item_set_tooltip_text(table_button, "Insert Table");
    g_signal_connect(table_button, "clicked", G_CALLBACK(on_table_clicked), window);
    gtk_toolbar_insert(GTK_TOOLBAR(toolbar), table_button, -1);
    
    return toolbar;
}

// Context menu creation
GtkWidget* markdown_create_context_menu(ErratiaWindow *window) {
    GtkWidget *menu = gtk_menu_new();
    
    // Bold
    GtkWidget *bold_item = gtk_menu_item_new_with_label("Bold");
    g_signal_connect(bold_item, "activate", G_CALLBACK(on_bold_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), bold_item);
    
    // Italic
    GtkWidget *italic_item = gtk_menu_item_new_with_label("Italic");
    g_signal_connect(italic_item, "activate", G_CALLBACK(on_italic_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), italic_item);
    
    // Strikethrough
    GtkWidget *strike_item = gtk_menu_item_new_with_label("Strikethrough");
    g_signal_connect(strike_item, "activate", G_CALLBACK(on_strike_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), strike_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    
    // Code
    GtkWidget *code_item = gtk_menu_item_new_with_label("Inline Code");
    g_signal_connect(code_item, "activate", G_CALLBACK(on_code_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), code_item);
    
    GtkWidget *codeblock_item = gtk_menu_item_new_with_label("Code Block");
    g_signal_connect(codeblock_item, "activate", G_CALLBACK(on_code_block_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), codeblock_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    
    // Headings submenu
    GtkWidget *heading_item = gtk_menu_item_new_with_label("Heading");
    GtkWidget *heading_menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(heading_item), heading_menu);
    
    GtkWidget *h1_item = gtk_menu_item_new_with_label("Level 1");
    g_signal_connect(h1_item, "activate", G_CALLBACK(on_h1_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(heading_menu), h1_item);
    
    GtkWidget *h2_item = gtk_menu_item_new_with_label("Level 2");
    g_signal_connect(h2_item, "activate", G_CALLBACK(on_h2_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(heading_menu), h2_item);
    
    GtkWidget *h3_item = gtk_menu_item_new_with_label("Level 3");
    g_signal_connect(h3_item, "activate", G_CALLBACK(on_h3_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(heading_menu), h3_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), heading_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    
    // Lists
    GtkWidget *ul_item = gtk_menu_item_new_with_label("Unordered List");
    g_signal_connect(ul_item, "activate", G_CALLBACK(on_ul_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), ul_item);
    
    GtkWidget *ol_item = gtk_menu_item_new_with_label("Ordered List");
    g_signal_connect(ol_item, "activate", G_CALLBACK(on_ol_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), ol_item);
    
    GtkWidget *quote_item = gtk_menu_item_new_with_label("Blockquote");
    g_signal_connect(quote_item, "activate", G_CALLBACK(on_quote_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), quote_item);
    
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    
    // Insert items
    GtkWidget *link_item = gtk_menu_item_new_with_label("Insert Link");
    g_signal_connect(link_item, "activate", G_CALLBACK(on_link_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), link_item);
    
    GtkWidget *image_item = gtk_menu_item_new_with_label("Insert Image");
    g_signal_connect(image_item, "activate", G_CALLBACK(on_image_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), image_item);
    
    GtkWidget *hr_item = gtk_menu_item_new_with_label("Horizontal Rule");
    g_signal_connect(hr_item, "activate", G_CALLBACK(on_hr_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), hr_item);
    
    GtkWidget *table_item = gtk_menu_item_new_with_label("Insert Table");
    g_signal_connect(table_item, "activate", G_CALLBACK(on_table_clicked), window);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), table_item);
    
    gtk_widget_show_all(menu);
    
    return menu;
}

void markdown_show_context_menu(ErratiaWindow *window, GdkEventButton *event) {
    if (!window->is_markdown_file) return;
    
    if (!window->markdown_context_menu) {
        window->markdown_context_menu = markdown_create_context_menu(window);
    }
    
    gtk_menu_popup_at_pointer(GTK_MENU(window->markdown_context_menu), (GdkEvent *)event);
}

// Toolbar visibility functions
void markdown_toolbar_show(ErratiaWindow *window) {
    if (window->markdown_toolbar) {
        gtk_widget_show(window->markdown_toolbar);
        LOG_DEBUG("Showing markdown toolbar");
    }
}

void markdown_toolbar_hide(ErratiaWindow *window) {
    if (window->markdown_toolbar) {
        gtk_widget_hide(window->markdown_toolbar);
        LOG_DEBUG("Hiding markdown toolbar");
    }
}

void markdown_toolbar_update_state(ErratiaWindow *window) {
    EditorTab *tab = file_get_current_tab(window);
    if (!tab || !tab->filename) {
        window->is_markdown_file = FALSE;
        markdown_toolbar_hide(window);
        return;
    }
    
    window->is_markdown_file = markdown_is_markdown_file(tab->filename);
    
    if (window->is_markdown_file) {
        markdown_toolbar_show(window);
    } else {
        markdown_toolbar_hide(window);
    }
}

// Helper function
gboolean markdown_is_markdown_file(const gchar *filename) {
    if (!filename) return FALSE;
    
    return g_str_has_suffix(filename, ".md") || 
           g_str_has_suffix(filename, ".markdown") ||
           g_str_has_suffix(filename, ".mdown") ||
           g_str_has_suffix(filename, ".mkd");
}