#include "logger.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

static Logger *g_logger = NULL;

// ANSI color codes
#define COLOR_RESET   "\033[0m"
#define COLOR_RED     "\033[31m"
#define COLOR_YELLOW  "\033[33m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_GREEN   "\033[32m"
#define COLOR_GRAY    "\033[90m"

void logger_init(const char *logfile, LogLevel min_level) {
    if (g_logger) {
        logger_cleanup();
    }
    
    g_logger = g_malloc0(sizeof(Logger));
    g_logger->min_level = min_level;
    g_logger->use_colors = isatty(STDERR_FILENO);
    g_logger->log_to_console = TRUE;
    g_logger->log_to_file = (logfile != NULL);
    
    if (logfile) {
        g_logger->file = fopen(logfile, "a");
        if (!g_logger->file) {
            fprintf(stderr, "Warning: Could not open log file %s\n", logfile);
            g_logger->log_to_file = FALSE;
        } else {
            // Write header
            time_t now = time(NULL);
            fprintf(g_logger->file, "\n=== Erratia Log Started: %s", ctime(&now));
            fprintf(g_logger->file, "=== Log Level: %s\n\n", logger_level_to_string(min_level));
            fflush(g_logger->file);
        }
    }
    
    LOG_INFO("Logger initialized (level: %s, file: %s)", 
             logger_level_to_string(min_level),
             logfile ? logfile : "none");
}

void logger_cleanup(void) {
    if (g_logger) {
        if (g_logger->file) {
            time_t now = time(NULL);
            fprintf(g_logger->file, "\n=== Erratia Log Ended: %s\n", ctime(&now));
            fclose(g_logger->file);
        }
        g_free(g_logger);
        g_logger = NULL;
    }
}

static const char* get_color_for_level(LogLevel level) {
    switch (level) {
        case LOG_LEVEL_DEBUG:   return COLOR_GRAY;
        case LOG_LEVEL_INFO:    return COLOR_GREEN;
        case LOG_LEVEL_WARNING: return COLOR_YELLOW;
        case LOG_LEVEL_ERROR:   return COLOR_RED;
        default:                return COLOR_RESET;
    }
}

const char* logger_level_to_string(LogLevel level) {
    switch (level) {
        case LOG_LEVEL_DEBUG:   return "DEBUG";
        case LOG_LEVEL_INFO:    return "INFO";
        case LOG_LEVEL_WARNING: return "WARNING";
        case LOG_LEVEL_ERROR:   return "ERROR";
        default:                return "UNKNOWN";
    }
}

void logger_log(LogLevel level, const char *file, int line, const char *func, 
                const char *format, ...) {
    if (!g_logger) {
        // Fallback to stderr if logger not initialized
        g_logger = g_malloc0(sizeof(Logger));
        g_logger->log_to_console = TRUE;
        g_logger->min_level = LOG_LEVEL_DEBUG;
        g_logger->use_colors = isatty(STDERR_FILENO);
    }
    
    if (level < g_logger->min_level) {
        return;
    }
    
    // Get timestamp
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%H:%M:%S", tm_info);
    
    // Get just the filename (not full path)
    const char *filename = strrchr(file, '/');
    if (filename) {
        filename++;
    } else {
        filename = file;
    }
    
    // Format the message
    va_list args;
    char message[2048];
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    
    // Log to console
    if (g_logger->log_to_console) {
        if (g_logger->use_colors) {
            fprintf(stderr, "%s[%s]%s %s%-7s%s %s%s:%d%s [%s] %s\n",
                    COLOR_BLUE, timestamp, COLOR_RESET,
                    get_color_for_level(level), logger_level_to_string(level), COLOR_RESET,
                    COLOR_GRAY, filename, line, COLOR_RESET,
                    func, message);
        } else {
            fprintf(stderr, "[%s] %-7s %s:%d [%s] %s\n",
                    timestamp, logger_level_to_string(level),
                    filename, line, func, message);
        }
    }
    
    // Log to file
    if (g_logger->log_to_file && g_logger->file) {
        fprintf(g_logger->file, "[%s] %-7s %s:%d [%s] %s\n",
                timestamp, logger_level_to_string(level),
                filename, line, func, message);
        fflush(g_logger->file);
    }
}

void logger_log_feature_status(const char *feature, gboolean enabled, const char *details) {
    const char *status = enabled ? "ENABLED" : "DISABLED";
    if (details) {
        LOG_INFO("Feature: %s is %s (%s)", feature, status, details);
    } else {
        LOG_INFO("Feature: %s is %s", feature, status);
    }
}

void logger_log_file_operation(const char *operation, const char *filepath, gboolean success) {
    if (success) {
        LOG_INFO("File %s: %s - SUCCESS", operation, filepath);
    } else {
        LOG_ERROR("File %s: %s - FAILED", operation, filepath);
    }
}

void logger_log_language_detection(const char *filename, const char *language) {
    if (language) {
        LOG_INFO("Language detected for %s: %s", filename, language);
    } else {
        LOG_WARNING("No language detected for %s", filename);
    }
}

void logger_log_search_operation(const char *query, int matches_found) {
    LOG_DEBUG("Search for '%s' found %d matches", query, matches_found);
}

void logger_log_performance(const char *operation, double time_ms) {
    if (time_ms > 100) {
        LOG_WARNING("Performance: %s took %.2f ms (slow)", operation, time_ms);
    } else {
        LOG_DEBUG("Performance: %s took %.2f ms", operation, time_ms);
    }
}

void logger_dump_state(void) {
    if (!g_logger) {
        return;
    }
    
    LOG_INFO("=== Logger State Dump ===");
    LOG_INFO("Min Level: %s", logger_level_to_string(g_logger->min_level));
    LOG_INFO("Console Output: %s", g_logger->log_to_console ? "YES" : "NO");
    LOG_INFO("File Output: %s", g_logger->log_to_file ? "YES" : "NO");
    LOG_INFO("Use Colors: %s", g_logger->use_colors ? "YES" : "NO");
    LOG_INFO("=========================");
}

void logger_set_level(LogLevel level) {
    if (g_logger) {
        g_logger->min_level = level;
        LOG_INFO("Log level changed to: %s", logger_level_to_string(level));
    }
}

LogLevel logger_get_level(void) {
    return g_logger ? g_logger->min_level : LOG_LEVEL_INFO;
}