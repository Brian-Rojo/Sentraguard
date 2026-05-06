#ifndef SG_LOGGER_H
#define SG_LOGGER_H

#include "sg_config.h"
#include <stdio.h>
#include <time.h>

typedef struct {
    FILE *file;
    int console_enabled;
    int file_enabled;
} SGLogger;

extern SGLogger g_logger;

int sg_logger_init(const char *log_path, int level);
void sg_logger_close(void);
void sg_logger_log(int level, const char *fmt, ...);
const char *sg_logger_level_string(int level);

#endif