#include "outline.h"
#include "file_manager.h"

typedef struct {
    gchar *title;
    gint level;
    gint line;
} OutlineItem;

static GList* parse_markdown_headers(const gchar *text);
static void free_outline_item(OutlineItem *item);

void outline_update(ErratiaWindow *window, const gchar *text) {
    outline_clear(window);
    
    GList *items = parse_markdown_headers(text);
    if (!items) return;
    
    GtkListStore *store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT);
    GtkTreeIter iter;
    
    for (GList *l = items; l; l = l->next) {
        OutlineItem *item = (OutlineItem *)l->data;
        
        gchar *indented_title = g_strdup_printf("%*s%s", 
                                               (item->level - 1) * 2, "",
                                               item->title);
        
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter,
                          0, indented_title,
                          1, item->level,
                          2, item->line,
                          -1);
        
        g_free(indented_title);
    }
    
    gtk_tree_view_set_model(GTK_TREE_VIEW(window->outline_view), GTK_TREE_MODEL(store));
    
    if (gtk_tree_view_get_column(GTK_TREE_VIEW(window->outline_view), 0) == NULL) {
        GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
            "Outline", renderer, "text", 0, NULL);
        gtk_tree_view_append_column(GTK_TREE_VIEW(window->outline_view), column);
        
        g_signal_connect(window->outline_view, "row-activated",
                        G_CALLBACK(outline_on_row_activated), window);
    }
    
    g_object_unref(store);
    g_list_free_full(items, (GDestroyNotify)free_outline_item);
}

void outline_clear(ErratiaWindow *window) {
    gtk_tree_view_set_model(GTK_TREE_VIEW(window->outline_view), NULL);
}

void outline_on_row_activated(GtkTreeView *tree_view, GtkTreePath *path,
                             GtkTreeViewColumn *column, gpointer user_data) {
    ErratiaWindow *window = (ErratiaWindow *)user_data;
    EditorTab *tab = file_get_current_tab(window);
    if (!tab) return;
    
    GtkTreeModel *model = gtk_tree_view_get_model(tree_view);
    GtkTreeIter iter;
    
    if (gtk_tree_model_get_iter(model, &iter, path)) {
        gint line;
        gtk_tree_model_get(model, &iter, 2, &line, -1);
        
        GtkTextIter text_iter;
        gtk_text_buffer_get_iter_at_line(GTK_TEXT_BUFFER(tab->buffer), &text_iter, line);
        gtk_text_buffer_place_cursor(GTK_TEXT_BUFFER(tab->buffer), &text_iter);
        
        GtkTextView *text_view = GTK_TEXT_VIEW(tab->source_view);
        gtk_text_view_scroll_to_iter(text_view, &text_iter, 0.1, FALSE, 0.0, 0.0);
        
        gtk_widget_grab_focus(tab->source_view);
    }
}

static GList* parse_markdown_headers(const gchar *text) {
    GList *items = NULL;
    gchar **lines = g_strsplit(text, "\n", -1);
    
    for (int i = 0; lines[i]; i++) {
        gchar *line = lines[i];
        
        if (g_str_has_prefix(line, "#")) {
            gint level = 0;
            gchar *p = line;
            
            while (*p == '#' && level < 6) {
                level++;
                p++;
            }
            
            if (*p == ' ' && level > 0) {
                p++;
                while (*p == ' ') p++;
                
                if (*p) {
                    OutlineItem *item = g_new(OutlineItem, 1);
                    item->title = g_strdup(p);
                    item->level = level;
                    item->line = i;
                    items = g_list_append(items, item);
                }
            }
        }
    }
    
    g_strfreev(lines);
    return items;
}

static void free_outline_item(OutlineItem *item) {
    g_free(item->title);
    g_free(item);
}