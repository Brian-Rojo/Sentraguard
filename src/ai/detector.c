#define _GNU_SOURCE

#include "ai/sg_detector.h"
#include "metrics/sg_features.h"
#include "ai/sg_neural_net.h"
#include "core/sg_logger.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>

SGDetectorState g_detector;

int sg_detector_init(void) {
    memset(&g_detector, 0, sizeof(SGDetectorState));
    g_detector.alert_count = 0;
    g_detector.alert_index = 0;
    g_detector.last_score = 0.0f;
    g_detector.consecutive_anomalies = 0;
    return 0;
}

const char *sg_detector_severity_string(SGAlertSeverity sev) {
    switch (sev) {
        case SEVERITY_INFO:    return "INFO";
        case SEVERITY_WARNING: return "WARNING";
        case SEVERITY_CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

static void add_alert(float score, SGAlertSeverity severity, const char *desc) {
    int idx = g_detector.alert_index;

    g_detector.alerts[idx].timestamp = time(NULL);
    g_detector.alerts[idx].anomaly_score = score;
    g_detector.alerts[idx].severity = severity;
    strncpy(g_detector.alerts[idx].description, desc, 255);
    g_detector.alerts[idx].description[255] = '\0';
    g_detector.alerts[idx].features_used = FEATURE_VECTOR_SIZE;

    g_detector.alert_index = (g_detector.alert_index + 1) % MAX_ALERTS;
    if (g_detector.alert_count < MAX_ALERTS) {
        g_detector.alert_count++;
    }

    int log_level = (severity == SEVERITY_CRITICAL) ? LOG_LEVEL_ALERT :
                    (severity == SEVERITY_WARNING) ? LOG_LEVEL_WARN : LOG_LEVEL_INFO;
    sg_logger_log(log_level, "ALERT [%.2f]: %s", score, desc);
}

int sg_detector_analyze(const SGSystemMetrics *metrics) {
    if (!metrics) return -1;

    static float features[FEATURE_VECTOR_SIZE];

    if (sg_features_extract(metrics, features) != 0) {
        sg_logger_log(LOG_LEVEL_ERROR, "Failed to extract features");
        return -1;
    }

    sg_features_normalize(features, FEATURE_VECTOR_SIZE);

    float output[OUTPUT_SIZE];
    if (sg_neural_net_forward(features, output) != 0) {
        sg_logger_log(LOG_LEVEL_ERROR, "Neural network forward pass failed");
        return -1;
    }

    g_detector.last_score = output[0];

    float threshold = g_config.anomaly_threshold;
    SGAlertSeverity severity = SEVERITY_INFO;
    char description[256] = {0};

    snprintf(description, sizeof(description),
        "Anomaly: %.2f (threshold: %.2f) | CPU: %.1f%% MEM: %.1f%% LOAD: %.2f PROCS: %d",
        output[0], threshold,
        metrics->cpu_user, metrics->mem_usage_percent,
        metrics->load_1min, metrics->process_count);

    if (output[0] >= threshold) {
        if (output[0] >= 0.9f) {
            severity = SEVERITY_CRITICAL;
            g_detector.consecutive_anomalies++;
        } else if (output[0] >= threshold + 0.1f) {
            severity = SEVERITY_WARNING;
            g_detector.consecutive_anomalies++;
        } else {
            severity = SEVERITY_INFO;
        }
        add_alert(output[0], severity, description);
    } else {
        if (g_detector.consecutive_anomalies > 0) {
            sg_logger_log(LOG_LEVEL_INFO, "Anomaly cleared after %d detections", g_detector.consecutive_anomalies);
        }
        g_detector.consecutive_anomalies = 0;
    }

    if (g_config.verbose) {
        sg_logger_log(LOG_LEVEL_DEBUG, "Anomaly score: %.4f (threshold: %.2f)", output[0], threshold);
    }

    return (output[0] >= threshold) ? 1 : 0;
}

float sg_detector_get_last_score(void) {
    return g_detector.last_score;
}

int sg_detector_get_alert_count(void) {
    return g_detector.alert_count;
}

void sg_detector_clear_alerts(void) {
    g_detector.alert_count = 0;
    g_detector.alert_index = 0;
    g_detector.consecutive_anomalies = 0;
    sg_logger_log(LOG_LEVEL_INFO, "Alert history cleared");
}

const char *sg_detector_get_alerts_json(void) {
    static char json[8192];
    int offset = 0;

    offset += snprintf(json + offset, sizeof(json) - offset, "{\"alerts\":[");

    int count = (g_detector.alert_count < MAX_ALERTS) ? g_detector.alert_count : MAX_ALERTS;
    int start_idx = (g_detector.alert_count >= MAX_ALERTS) ? g_detector.alert_index : 0;

    for (int i = 0; i < count; i++) {
        int idx = (start_idx + i) % MAX_ALERTS;
        const SGAlert *a = &g_detector.alerts[idx];

        offset += snprintf(json + offset, sizeof(json) - offset,
            "%s{\"timestamp\":%lu,\"score\":%.4f,\"severity\":\"%s\",\"description\":\"%s\"}",
            (i > 0) ? "," : "",
            (unsigned long)a->timestamp,
            a->anomaly_score,
            sg_detector_severity_string(a->severity),
            a->description);
    }

    offset += snprintf(json + offset, sizeof(json) - offset,
        "],\"count\":%d,\"last_score\":%.4f}", count, g_detector.last_score);

    return json;
}