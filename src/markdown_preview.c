#include "markdown_preview.h"
#include <string.h>

static gchar* process_wiki_links(const gchar *text);
static gchar* convert_markdown_to_html(const gchar *markdown);

gchar* markdown_to_html(const gchar *markdown_text) {
    gchar *processed = process_wiki_links(markdown_text);
    gchar *html = convert_markdown_to_html(processed);
    
    gchar *full_html = g_strdup_printf(
        "<!DOCTYPE html>\n"
        "<html>\n"
        "<head>\n"
        "<meta charset=\"utf-8\">\n"
        "<style>\n"
        "body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; "
        "line-height: 1.6; max-width: 900px; margin: 0 auto; padding: 20px; }\n"
        "h1, h2, h3, h4, h5, h6 { margin-top: 24px; margin-bottom: 16px; font-weight: 600; }\n"
        "h1 { font-size: 2em; border-bottom: 1px solid #eaecef; padding-bottom: 0.3em; }\n"
        "h2 { font-size: 1.5em; border-bottom: 1px solid #eaecef; padding-bottom: 0.3em; }\n"
        "code { background-color: rgba(27,31,35,0.05); padding: 0.2em 0.4em; border-radius: 3px; }\n"
        "pre { background-color: #f6f8fa; padding: 16px; overflow: auto; border-radius: 6px; }\n"
        "blockquote { padding: 0 1em; color: #6a737d; border-left: 0.25em solid #dfe2e5; }\n"
        "a { color: #0366d6; text-decoration: none; }\n"
        "a:hover { text-decoration: underline; }\n"
        ".wiki-link { color: #d73a49; font-weight: 500; }\n"
        "table { border-collapse: collapse; margin: 16px 0; }\n"
        "th, td { padding: 6px 13px; border: 1px solid #dfe2e5; }\n"
        "th { background-color: #f6f8fa; font-weight: 600; }\n"
        "ul, ol { padding-left: 2em; }\n"
        "li { margin: 0.25em 0; }\n"
        "</style>\n"
        "</head>\n"
        "<body>\n%s\n</body>\n"
        "</html>",
        html
    );
    
    g_free(processed);
    g_free(html);
    
    return full_html;
}

static gchar* process_wiki_links(const gchar *text) {
    GRegex *regex = g_regex_new("\\[\\[([^\\]]+)\\]\\]", 0, 0, NULL);
    gchar *result = g_regex_replace(regex, text, -1, 0, 
                                   "<a href=\"#\" class=\"wiki-link\">[[\\1]]</a>", 0, NULL);
    g_regex_unref(regex);
    return result;
}

static gboolean is_table_delimiter(const gchar *line) {
    // Check if line is a table delimiter (e.g., |---|---|---)
    if (!line || strlen(line) < 3) return FALSE;
    
    // Should contain pipes and dashes/colons
    gboolean has_pipe = FALSE;
    gboolean has_dash = FALSE;
    
    for (const gchar *p = line; *p; p++) {
        if (*p == '|') has_pipe = TRUE;
        else if (*p == '-') has_dash = TRUE;
        else if (*p != ' ' && *p != ':') return FALSE;
    }
    
    return has_pipe && has_dash;
}

static gchar** parse_table_row(const gchar *line) {
    // Parse a table row, splitting by pipes
    if (!line || !strchr(line, '|')) return NULL;
    
    // Trim leading/trailing pipes and spaces
    gchar *trimmed = g_strstrip(g_strdup(line));
    if (trimmed[0] == '|') trimmed++;
    if (trimmed[strlen(trimmed) - 1] == '|') trimmed[strlen(trimmed) - 1] = '\0';
    
    gchar **cells = g_strsplit(trimmed, "|", -1);
    
    // Trim each cell
    for (int i = 0; cells[i]; i++) {
        g_strstrip(cells[i]);
    }
    
    return cells;
}

static gchar* convert_markdown_to_html(const gchar *markdown) {
    GString *html = g_string_new("");
    gchar **lines = g_strsplit(markdown, "\n", -1);
    gboolean in_code_block = FALSE;
    gboolean in_list = FALSE;
    gboolean in_blockquote = FALSE;
    gboolean in_table = FALSE;
    gboolean table_header_done = FALSE;
    
    for (int i = 0; lines[i]; i++) {
        gchar *line = lines[i];
        
        if (g_str_has_prefix(line, "```")) {
            if (!in_code_block) {
                g_string_append(html, "<pre><code>");
                in_code_block = TRUE;
            } else {
                g_string_append(html, "</code></pre>\n");
                in_code_block = FALSE;
            }
            continue;
        }
        
        if (in_code_block) {
            g_string_append(html, line);
            g_string_append(html, "\n");
            continue;
        }
        
        // Check for table rows
        if (strchr(line, '|')) {
            // Check if this is a table delimiter line
            if (is_table_delimiter(line)) {
                if (!in_table) {
                    // Start table and process previous line as header
                    if (i > 0) {
                        gchar **header_cells = parse_table_row(lines[i-1]);
                        if (header_cells) {
                            g_string_append(html, "<table>\n<thead>\n<tr>");
                            for (int j = 0; header_cells[j]; j++) {
                                g_string_append_printf(html, "<th>%s</th>", header_cells[j]);
                            }
                            g_string_append(html, "</tr>\n</thead>\n<tbody>\n");
                            g_strfreev(header_cells);
                            in_table = TRUE;
                            table_header_done = TRUE;
                        }
                    }
                }
                continue;
            } else if (in_table || (i + 1 < g_strv_length(lines) && is_table_delimiter(lines[i + 1]))) {
                // This is a table row (either we're in a table or next line is delimiter)
                if (!in_table && i + 1 < g_strv_length(lines) && is_table_delimiter(lines[i + 1])) {
                    // This is a header row, skip processing here as it will be handled when we hit the delimiter
                    continue;
                }
                
                // Process as regular table row
                gchar **cells = parse_table_row(line);
                if (cells) {
                    g_string_append(html, "<tr>");
                    for (int j = 0; cells[j]; j++) {
                        g_string_append_printf(html, "<td>%s</td>", cells[j]);
                    }
                    g_string_append(html, "</tr>\n");
                    g_strfreev(cells);
                }
                continue;
            }
        }
        
        // If we were in a table and hit a non-table line, close the table
        if (in_table && !strchr(line, '|')) {
            g_string_append(html, "</tbody>\n</table>\n");
            in_table = FALSE;
            table_header_done = FALSE;
        }
        
        if (strlen(line) == 0) {
            if (in_list) {
                g_string_append(html, "</ul>\n");
                in_list = FALSE;
            }
            if (in_blockquote) {
                g_string_append(html, "</blockquote>\n");
                in_blockquote = FALSE;
            }
            g_string_append(html, "<br>\n");
            continue;
        }
        
        if (g_str_has_prefix(line, "# ")) {
            g_string_append_printf(html, "<h1>%s</h1>\n", line + 2);
        } else if (g_str_has_prefix(line, "## ")) {
            g_string_append_printf(html, "<h2>%s</h2>\n", line + 3);
        } else if (g_str_has_prefix(line, "### ")) {
            g_string_append_printf(html, "<h3>%s</h3>\n", line + 4);
        } else if (g_str_has_prefix(line, "#### ")) {
            g_string_append_printf(html, "<h4>%s</h4>\n", line + 5);
        } else if (g_str_has_prefix(line, "##### ")) {
            g_string_append_printf(html, "<h5>%s</h5>\n", line + 6);
        } else if (g_str_has_prefix(line, "###### ")) {
            g_string_append_printf(html, "<h6>%s</h6>\n", line + 7);
        } else if (g_str_has_prefix(line, "> ")) {
            if (!in_blockquote) {
                g_string_append(html, "<blockquote>");
                in_blockquote = TRUE;
            }
            g_string_append_printf(html, "%s<br>\n", line + 2);
        } else if (g_str_has_prefix(line, "- ") || g_str_has_prefix(line, "* ")) {
            if (!in_list) {
                g_string_append(html, "<ul>\n");
                in_list = TRUE;
            }
            g_string_append_printf(html, "<li>%s</li>\n", line + 2);
        } else if (g_str_has_prefix(line, "---") || g_str_has_prefix(line, "***")) {
            g_string_append(html, "<hr>\n");
        } else {
            gchar *processed = g_strdup(line);
            
            GRegex *bold_regex = g_regex_new("\\*\\*([^\\*]+)\\*\\*", 0, 0, NULL);
            gchar *temp = g_regex_replace(bold_regex, processed, -1, 0, "<strong>\\1</strong>", 0, NULL);
            g_free(processed);
            processed = temp;
            g_regex_unref(bold_regex);
            
            GRegex *italic_regex = g_regex_new("\\*([^\\*]+)\\*", 0, 0, NULL);
            temp = g_regex_replace(italic_regex, processed, -1, 0, "<em>\\1</em>", 0, NULL);
            g_free(processed);
            processed = temp;
            g_regex_unref(italic_regex);
            
            GRegex *code_regex = g_regex_new("`([^`]+)`", 0, 0, NULL);
            temp = g_regex_replace(code_regex, processed, -1, 0, "<code>\\1</code>", 0, NULL);
            g_free(processed);
            processed = temp;
            g_regex_unref(code_regex);
            
            GRegex *link_regex = g_regex_new("\\[([^\\]]+)\\]\\(([^\\)]+)\\)", 0, 0, NULL);
            temp = g_regex_replace(link_regex, processed, -1, 0, "<a href=\"\\2\">\\1</a>", 0, NULL);
            g_free(processed);
            processed = temp;
            g_regex_unref(link_regex);
            
            g_string_append_printf(html, "<p>%s</p>\n", processed);
            g_free(processed);
        }
    }
    
    if (in_table) {
        g_string_append(html, "</tbody>\n</table>\n");
    }
    if (in_list) {
        g_string_append(html, "</ul>\n");
    }
    if (in_blockquote) {
        g_string_append(html, "</blockquote>\n");
    }
    
    g_strfreev(lines);
    
    gchar *result = g_string_free(html, FALSE);
    return result;
}

void markdown_update_preview(EditorTab *tab) {
    editor_update_preview(tab);
}

void markdown_toggle_preview(EditorTab *tab) {
    editor_toggle_preview(tab);
}

void markdown_export_html(EditorTab *tab, const gchar *filename) {
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(GTK_TEXT_BUFFER(tab->buffer), &start, &end);
    gchar *text = gtk_text_buffer_get_text(GTK_TEXT_BUFFER(tab->buffer), &start, &end, FALSE);
    
    gchar *html = markdown_to_html(text);
    
    GError *error = NULL;
    if (!g_file_set_contents(filename, html, -1, &error)) {
        if (error) {
            g_printerr("Error exporting HTML: %s\n", error->message);
            g_error_free(error);
        }
    }
    
    g_free(text);
    g_free(html);
}