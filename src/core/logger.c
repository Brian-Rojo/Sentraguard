#define _GNU_SOURCE

#include "core/sg_logger.h"
#include <stdarg.h>
#include <string.h>
#include <pthread.h>

SGLogger g_logger;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static int current_level = LOG_LEVEL_INFO;

int sg_logger_init(const char *log_path, int level) {
    current_level = level;

    g_logger.file = NULL;
    g_logger.console_enabled = 1;
    g_logger.file_enabled = 0;

    if (log_path) {
        g_logger.file = fopen(log_path, "a");
        if (g_logger.file) {
            g_logger.file_enabled = 1;
        }
    }

    return 0;
}

void sg_logger_close(void) {
    pthread_mutex_lock(&log_mutex);
    if (g_logger.file) {
        fclose(g_logger.file);
        g_logger.file = NULL;
    }
    pthread_mutex_unlock(&log_mutex);
}

const char *sg_logger_level_string(int level) {
    switch (level) {
        case LOG_LEVEL_DEBUG: return "DEBUG";
        case LOG_LEVEL_INFO:  return "INFO ";
        case LOG_LEVEL_WARN:  return "WARN ";
        case LOG_LEVEL_ERROR: return "ERROR";
        case LOG_LEVEL_ALERT: return "ALERT";
        default: return "UNKN ";
    }
}

void sg_logger_log(int level, const char *fmt, ...) {
    if (level < current_level) return;

    pthread_mutex_lock(&log_mutex);

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);

    char buffer[4096];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    if (g_logger.console_enabled) {
        printf("[%s] [%s] %s\n", timestamp, sg_logger_level_string(level), buffer);
    }

    if (g_logger.file_enabled && g_logger.file) {
        fprintf(g_logger.file, "[%s] [%s] %s\n", timestamp, sg_logger_level_string(level), buffer);
        fflush(g_logger.file);
    }

    pthread_mutex_unlock(&log_mutex);
}