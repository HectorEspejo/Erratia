#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <glib.h>

typedef enum {
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARNING,
    LOG_LEVEL_ERROR
} LogLevel;

typedef struct {
    FILE *file;
    LogLevel min_level;
    gboolean use_colors;
    gboolean log_to_file;
    gboolean log_to_console;
} Logger;

// Initialize the logger
void logger_init(const char *logfile, LogLevel min_level);
void logger_cleanup(void);

// Core logging function
void logger_log(LogLevel level, const char *file, int line, const char *func, const char *format, ...);

// Convenience macros
#define LOG_DEBUG(fmt, ...) \
    logger_log(LOG_LEVEL_DEBUG, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

#define LOG_INFO(fmt, ...) \
    logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

#define LOG_WARNING(fmt, ...) \
    logger_log(LOG_LEVEL_WARNING, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

#define LOG_ERROR(fmt, ...) \
    logger_log(LOG_LEVEL_ERROR, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

// Feature-specific logging helpers
void logger_log_feature_status(const char *feature, gboolean enabled, const char *details);
void logger_log_file_operation(const char *operation, const char *filepath, gboolean success);
void logger_log_language_detection(const char *filename, const char *language);
void logger_log_search_operation(const char *query, int matches_found);
void logger_log_performance(const char *operation, double time_ms);

// Debug utilities
void logger_dump_state(void);
void logger_set_level(LogLevel level);
LogLevel logger_get_level(void);
const char* logger_level_to_string(LogLevel level);

#endif