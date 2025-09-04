#ifndef MARKDOWN_TOOLBAR_H
#define MARKDOWN_TOOLBAR_H

#include "erratia.h"

// Toolbar creation and management
GtkWidget* markdown_toolbar_create(ErratiaWindow *window);
void markdown_toolbar_show(ErratiaWindow *window);
void markdown_toolbar_hide(ErratiaWindow *window);
void markdown_toolbar_update_state(ErratiaWindow *window);

// Context menu
GtkWidget* markdown_create_context_menu(ErratiaWindow *window);
void markdown_show_context_menu(ErratiaWindow *window, GdkEventButton *event);

// Formatting functions
void markdown_format_bold(ErratiaWindow *window);
void markdown_format_italic(ErratiaWindow *window);
void markdown_format_code_inline(ErratiaWindow *window);
void markdown_format_code_block(ErratiaWindow *window);
void markdown_format_link(ErratiaWindow *window);
void markdown_format_image(ErratiaWindow *window);
void markdown_format_heading(ErratiaWindow *window, gint level);
void markdown_format_unordered_list(ErratiaWindow *window);
void markdown_format_ordered_list(ErratiaWindow *window);
void markdown_format_blockquote(ErratiaWindow *window);
void markdown_format_horizontal_rule(ErratiaWindow *window);
void markdown_format_strikethrough(ErratiaWindow *window);
void markdown_format_table(ErratiaWindow *window);

// Helper to check if current file is markdown
gboolean markdown_is_markdown_file(const gchar *filename);

#endif