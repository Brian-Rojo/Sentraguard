#ifndef SG_DETECTOR_H
#define SG_DETECTOR_H

#include "metrics/sg_metrics.h"
#include "core/sg_config.h"

#define MAX_ALERTS 500

typedef enum {
    SEVERITY_INFO = 0,
    SEVERITY_WARNING,
    SEVERITY_CRITICAL
} SGAlertSeverity;

typedef struct {
    uint64_t timestamp;
    float anomaly_score;
    SGAlertSeverity severity;
    char description[256];
    int features_used;
} SGAlert;

typedef struct {
    SGAlert alerts[MAX_ALERTS];
    int alert_count;
    int alert_index;
    float last_score;
    int consecutive_anomalies;
} SGDetectorState;

extern SGDetectorState g_detector;

int sg_detector_init(void);
int sg_detector_analyze(const SGSystemMetrics *metrics);
float sg_detector_get_last_score(void);
const char *sg_detector_get_alerts_json(void);
int sg_detector_get_alert_count(void);
void sg_detector_clear_alerts(void);

const char *sg_detector_severity_string(SGAlertSeverity sev);

#endif