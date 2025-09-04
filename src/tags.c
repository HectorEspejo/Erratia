#include "tags.h"
#include "logger.h"
#include <sqlite3.h>

static const char *CREATE_TABLES_SQL = 
    "CREATE TABLE IF NOT EXISTS tags ("
    "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "    name TEXT UNIQUE NOT NULL"
    ");"
    "CREATE TABLE IF NOT EXISTS file_tags ("
    "    file_path TEXT NOT NULL,"
    "    tag_id INTEGER NOT NULL,"
    "    FOREIGN KEY (tag_id) REFERENCES tags(id),"
    "    UNIQUE(file_path, tag_id)"
    ");";

void tags_init_db(ErratiaWindow *window) {
    gchar *db_path = g_build_filename(g_get_user_data_dir(), "erratia", "tags.db", NULL);
    gchar *db_dir = g_path_get_dirname(db_path);
    
    LOG_INFO("Initializing tag database at: %s", db_path);
    g_mkdir_with_parents(db_dir, 0755);
    
    int rc = sqlite3_open(db_path, &window->tag_db);
    if (rc != SQLITE_OK) {
        LOG_ERROR("Cannot open database: %s", sqlite3_errmsg(window->tag_db));
        g_printerr("Cannot open database: %s\n", sqlite3_errmsg(window->tag_db));
        sqlite3_close(window->tag_db);
        window->tag_db = NULL;
    } else {
        char *err_msg = NULL;
        rc = sqlite3_exec(window->tag_db, CREATE_TABLES_SQL, NULL, NULL, &err_msg);
        if (rc != SQLITE_OK) {
            LOG_ERROR("SQL error: %s", err_msg);
            g_printerr("SQL error: %s\n", err_msg);
            sqlite3_free(err_msg);
        } else {
            LOG_INFO("Tag database initialized successfully");
        }
    }
    
    g_free(db_path);
    g_free(db_dir);
}

void tags_add_tag(ErratiaWindow *window, const gchar *filename, const gchar *tag) {
    if (!window->tag_db) {
        LOG_WARNING("Tag database not initialized");
        return;
    }
    
    LOG_DEBUG("Adding tag '%s' to file '%s'", tag, filename);
    
    const char *insert_tag = "INSERT OR IGNORE INTO tags (name) VALUES (?);";
    const char *get_tag_id = "SELECT id FROM tags WHERE name = ?;";
    const char *insert_file_tag = "INSERT OR IGNORE INTO file_tags (file_path, tag_id) VALUES (?, ?);";
    
    sqlite3_stmt *stmt;
    
    sqlite3_prepare_v2(window->tag_db, insert_tag, -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, tag, -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    sqlite3_prepare_v2(window->tag_db, get_tag_id, -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, tag, -1, SQLITE_TRANSIENT);
    
    int tag_id = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        tag_id = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    
    if (tag_id != -1) {
        sqlite3_prepare_v2(window->tag_db, insert_file_tag, -1, &stmt, NULL);
        sqlite3_bind_text(stmt, 1, filename, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, tag_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
    
    tags_update_view(window);
}

void tags_remove_tag(ErratiaWindow *window, const gchar *filename, const gchar *tag) {
    if (!window->tag_db) return;
    
    const char *sql = "DELETE FROM file_tags WHERE file_path = ? AND tag_id = "
                     "(SELECT id FROM tags WHERE name = ?);";
    
    sqlite3_stmt *stmt;
    sqlite3_prepare_v2(window->tag_db, sql, -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, filename, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, tag, -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    tags_update_view(window);
}

GList* tags_get_file_tags(ErratiaWindow *window, const gchar *filename) {
    if (!window->tag_db) return NULL;
    
    const char *sql = "SELECT t.name FROM tags t "
                     "JOIN file_tags ft ON t.id = ft.tag_id "
                     "WHERE ft.file_path = ?;";
    
    GList *tags = NULL;
    sqlite3_stmt *stmt;
    
    sqlite3_prepare_v2(window->tag_db, sql, -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, filename, -1, SQLITE_TRANSIENT);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *tag_name = (const char *)sqlite3_column_text(stmt, 0);
        tags = g_list_append(tags, g_strdup(tag_name));
    }
    
    sqlite3_finalize(stmt);
    return tags;
}

GList* tags_get_all_tags(ErratiaWindow *window) {
    if (!window->tag_db) return NULL;
    
    const char *sql = "SELECT DISTINCT name FROM tags ORDER BY name;";
    
    GList *tags = NULL;
    sqlite3_stmt *stmt;
    
    sqlite3_prepare_v2(window->tag_db, sql, -1, &stmt, NULL);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *tag_name = (const char *)sqlite3_column_text(stmt, 0);
        tags = g_list_append(tags, g_strdup(tag_name));
    }
    
    sqlite3_finalize(stmt);
    return tags;
}

GList* tags_find_files_by_tag(ErratiaWindow *window, const gchar *tag) {
    if (!window->tag_db) return NULL;
    
    const char *sql = "SELECT DISTINCT file_path FROM file_tags ft "
                     "JOIN tags t ON ft.tag_id = t.id "
                     "WHERE t.name = ?;";
    
    GList *files = NULL;
    sqlite3_stmt *stmt;
    
    sqlite3_prepare_v2(window->tag_db, sql, -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, tag, -1, SQLITE_TRANSIENT);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *file_path = (const char *)sqlite3_column_text(stmt, 0);
        files = g_list_append(files, g_strdup(file_path));
    }
    
    sqlite3_finalize(stmt);
    return files;
}

void tags_update_view(ErratiaWindow *window) {
    if (!window->tag_db) {
        LOG_WARNING("Tag database not initialized, cannot update view");
        return;
    }
    
    LOG_DEBUG("Updating tag view");
    GtkListStore *store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_INT);
    GtkTreeIter iter;
    
    const char *sql = "SELECT t.name, COUNT(ft.file_path) as count "
                     "FROM tags t "
                     "LEFT JOIN file_tags ft ON t.id = ft.tag_id "
                     "GROUP BY t.name ORDER BY t.name;";
    
    sqlite3_stmt *stmt;
    sqlite3_prepare_v2(window->tag_db, sql, -1, &stmt, NULL);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *tag_name = (const char *)sqlite3_column_text(stmt, 0);
        int count = sqlite3_column_int(stmt, 1);
        
        gchar *display_text = g_strdup_printf("%s (%d)", tag_name, count);
        
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter,
                          0, display_text,
                          1, count,
                          -1);
        
        g_free(display_text);
    }
    
    sqlite3_finalize(stmt);
    
    gtk_tree_view_set_model(GTK_TREE_VIEW(window->tag_view), GTK_TREE_MODEL(store));
    
    if (gtk_tree_view_get_column(GTK_TREE_VIEW(window->tag_view), 0) == NULL) {
        GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
        GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
            "Tags", renderer, "text", 0, NULL);
        gtk_tree_view_append_column(GTK_TREE_VIEW(window->tag_view), column);
    }
    
    g_object_unref(store);
}