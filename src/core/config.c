#define _GNU_SOURCE

#include "core/sg_config.h"
#include "core/sg_logger.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

SGConfig g_config;

void sg_config_set_defaults(void) {
    g_config.anomaly_threshold = DEFAULT_ANOMALY_THRESHOLD;
    g_config.sample_interval_ms = DEFAULT_SAMPLE_INTERVAL_MS;
    g_config.log_level = DEFAULT_LOG_LEVEL;
    strcpy(g_config.log_path, DEFAULT_LOG_PATH);
    strcpy(g_config.config_path, DEFAULT_CONFIG_PATH);
    strcpy(g_config.weights_path, DEFAULT_WEIGHTS_PATH);
    strcpy(g_config.pid_path, DEFAULT_PID_PATH);
    strcpy(g_config.api_host, DEFAULT_API_HOST);
    g_config.api_port = DEFAULT_API_PORT;
    g_config.daemon_mode = 0;
    g_config.verbose = 0;
}

static int parse_log_level(const char *level) {
    if (strcmp(level, "DEBUG") == 0) return LOG_LEVEL_DEBUG;
    if (strcmp(level, "INFO") == 0) return LOG_LEVEL_INFO;
    if (strcmp(level, "WARN") == 0) return LOG_LEVEL_WARN;
    if (strcmp(level, "ERROR") == 0) return LOG_LEVEL_ERROR;
    if (strcmp(level, "ALERT") == 0) return LOG_LEVEL_ALERT;
    return LOG_LEVEL_INFO;
}

int sg_config_load(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        sg_logger_log(LOG_LEVEL_WARN, "Could not open config: %s, using defaults", path);
        return -1;
    }

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '{' || line[0] == '}') continue;

        char key[64], value[256];
        if (sscanf(line, "%63[^=]=%255s", key, value) == 2) {
            if (strcmp(key, "anomaly_threshold") == 0) {
                g_config.anomaly_threshold = atof(value);
            } else if (strcmp(key, "sample_interval_ms") == 0) {
                g_config.sample_interval_ms = atoi(value);
            } else if (strcmp(key, "log_level") == 0) {
                g_config.log_level = parse_log_level(value);
            } else if (strcmp(key, "log_path") == 0) {
                strncpy(g_config.log_path, value, 255);
            } else if (strcmp(key, "weights_path") == 0) {
                strncpy(g_config.weights_path, value, 255);
            } else if (strcmp(key, "api_host") == 0) {
                strncpy(g_config.api_host, value, 63);
            } else if (strcmp(key, "api_port") == 0) {
                g_config.api_port = atoi(value);
            } else if (strcmp(key, "daemon_mode") == 0) {
                g_config.daemon_mode = atoi(value);
            } else if (strcmp(key, "verbose") == 0) {
                g_config.verbose = atoi(value);
            }
        }
    }

    fclose(fp);
    return 0;
}

int sg_config_save(const char *path) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        sg_logger_log(LOG_LEVEL_ERROR, "Could not save config: %s", path);
        return -1;
    }

    fprintf(fp, "{\n");
    fprintf(fp, "  \"anomaly_threshold\": %.2f,\n", g_config.anomaly_threshold);
    fprintf(fp, "  \"sample_interval_ms\": %d,\n", g_config.sample_interval_ms);
    fprintf(fp, "  \"log_level\": \"%s\",\n", sg_logger_level_string(g_config.log_level));
    fprintf(fp, "  \"log_path\": \"%s\",\n", g_config.log_path);
    fprintf(fp, "  \"weights_path\": \"%s\",\n", g_config.weights_path);
    fprintf(fp, "  \"api_host\": \"%s\",\n", g_config.api_host);
    fprintf(fp, "  \"api_port\": %d,\n", g_config.api_port);
    fprintf(fp, "  \"daemon_mode\": %d,\n", g_config.daemon_mode);
    fprintf(fp, "  \"verbose\": %d\n", g_config.verbose);
    fprintf(fp, "}\n");

    fclose(fp);
    return 0;
}

void sg_config_print(void) {
    sg_logger_log(LOG_LEVEL_INFO, "=== SENTRAGUARD Configuration ===");
    sg_logger_log(LOG_LEVEL_INFO, "Anomaly Threshold: %.2f", g_config.anomaly_threshold);
    sg_logger_log(LOG_LEVEL_INFO, "Sample Interval: %d ms", g_config.sample_interval_ms);
    sg_logger_log(LOG_LEVEL_INFO, "Log Level: %s", sg_logger_level_string(g_config.log_level));
    sg_logger_log(LOG_LEVEL_INFO, "Log Path: %s", g_config.log_path);
    sg_logger_log(LOG_LEVEL_INFO, "Weights: %s", g_config.weights_path);
    sg_logger_log(LOG_LEVEL_INFO, "API: %s:%d", g_config.api_host, g_config.api_port);
}