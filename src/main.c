#include "erratia.h"
#include "window.h"
#include "file_manager.h"
#include "logger.h"
#include <gtksourceview/gtksource.h>
#include <webkit2/webkit2.h>

static void log_versions(void) {
    LOG_INFO("=== Erratia %s Starting ===", APP_VERSION);
    LOG_INFO("GTK Version: %d.%d.%d", 
             gtk_get_major_version(),
             gtk_get_minor_version(),
             gtk_get_micro_version());
    
    // GtkSourceView version
    LOG_INFO("GtkSourceView Version: %d.%d.%d",
             GTK_SOURCE_MAJOR_VERSION,
             GTK_SOURCE_MINOR_VERSION,
             GTK_SOURCE_MICRO_VERSION);
    
    // WebKit version
    LOG_INFO("WebKit Version: %d.%d.%d",
             webkit_get_major_version(),
             webkit_get_minor_version(),
             webkit_get_micro_version());
    
    // SQLite version
    LOG_INFO("SQLite Version: %s", sqlite3_version);
    
    // Available languages
    GtkSourceLanguageManager *lang_manager = gtk_source_language_manager_get_default();
    const gchar * const *language_ids = gtk_source_language_manager_get_language_ids(lang_manager);
    int lang_count = 0;
    if (language_ids) {
        while (language_ids[lang_count]) lang_count++;
    }
    LOG_INFO("Available syntax languages: %d", lang_count);
    
    // Available style schemes
    GtkSourceStyleSchemeManager *style_manager = gtk_source_style_scheme_manager_get_default();
    const gchar * const *scheme_ids = gtk_source_style_scheme_manager_get_scheme_ids(style_manager);
    int scheme_count = 0;
    if (scheme_ids) {
        while (scheme_ids[scheme_count]) scheme_count++;
    }
    LOG_INFO("Available style schemes: %d", scheme_count);
}

static void activate(GtkApplication *app, gpointer user_data) {
    LOG_INFO("Application activated");
    
    LOG_DEBUG("Creating main window...");
    ErratiaWindow *window = window_create(app);
    if (!window) {
        LOG_ERROR("Failed to create main window");
        return;
    }
    LOG_INFO("Main window created successfully");
    
    LOG_DEBUG("Initializing file manager...");
    file_manager_init(window);
    LOG_INFO("File manager initialized");
    
    LOG_DEBUG("Showing main window...");
    gtk_widget_show_all(GTK_WIDGET(window->window));
    LOG_INFO("Application ready");
    
    // Log feature status
    logger_log_feature_status("Syntax Highlighting", TRUE, "GtkSourceView");
    logger_log_feature_status("Markdown Preview", TRUE, "WebKit2GTK");
    logger_log_feature_status("Tag System", TRUE, "SQLite");
    logger_log_feature_status("Search/Replace", TRUE, "Built-in with regex");
    logger_log_feature_status("Multiple Tabs", TRUE, "GtkNotebook");
    logger_log_feature_status("Distraction-Free Mode", TRUE, "F11 key");
}

int main(int argc, char **argv) {
    GtkApplication *app;
    int status;
    
    // Parse command line arguments for logging
    LogLevel log_level = LOG_LEVEL_INFO;
    const char *log_file = NULL;
    gboolean debug_mode = FALSE;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--debug") == 0) {
            log_level = LOG_LEVEL_DEBUG;
            debug_mode = TRUE;
        } else if (strncmp(argv[i], "--log-file=", 11) == 0) {
            log_file = argv[i] + 11;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            log_level = LOG_LEVEL_DEBUG;
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("Erratia Text Editor v%s\n", APP_VERSION);
            printf("Usage: %s [OPTIONS] [FILE...]\n", argv[0]);
            printf("Options:\n");
            printf("  --debug          Enable debug logging\n");
            printf("  --log-file=PATH  Write logs to file\n");
            printf("  --verbose        Increase verbosity\n");
            printf("  --help           Show this help\n");
            return 0;
        }
    }
    
    // Initialize logger
    if (!log_file && debug_mode) {
        // Create default log file in temp directory
        char *temp_dir = g_get_tmp_dir();
        char *default_log = g_strdup_printf("%s/erratia_%d.log", temp_dir, getpid());
        logger_init(default_log, log_level);
        LOG_INFO("Debug mode enabled, logging to: %s", default_log);
        g_free(default_log);
    } else {
        logger_init(log_file, log_level);
    }
    
    LOG_INFO("Starting Erratia with %d arguments", argc);
    for (int i = 0; i < argc; i++) {
        LOG_DEBUG("argv[%d] = %s", i, argv[i]);
    }
    
    // Log system information
    log_versions();
    
    LOG_DEBUG("Creating GTK application...");
    app = gtk_application_new("org.erratia.editor", G_APPLICATION_FLAGS_NONE);
    if (!app) {
        LOG_ERROR("Failed to create GTK application");
        return 1;
    }
    
    LOG_DEBUG("Connecting activate signal...");
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    
    LOG_INFO("Running GTK application main loop...");
    
    // Filter out our custom arguments before passing to GTK
    char **filtered_argv = g_malloc0((argc + 1) * sizeof(char*));
    int filtered_argc = 0;
    filtered_argv[filtered_argc++] = argv[0];
    
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "--debug", 7) != 0 &&
            strncmp(argv[i], "--log-file=", 11) != 0 &&
            strncmp(argv[i], "--verbose", 9) != 0) {
            filtered_argv[filtered_argc++] = argv[i];
        }
    }
    
    status = g_application_run(G_APPLICATION(app), filtered_argc, filtered_argv);
    g_free(filtered_argv);
    
    LOG_INFO("Application exiting with status: %d", status);
    g_object_unref(app);
    
    logger_cleanup();
    
    return status;
}