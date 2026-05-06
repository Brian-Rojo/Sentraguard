#ifndef SG_FEATURES_H
#define SG_FEATURES_H

#include "metrics/sg_metrics.h"

#define FEATURE_VECTOR_SIZE 12
#define HISTORY_SIZE 5

typedef struct {
    float values[FEATURE_VECTOR_SIZE];
    float history[HISTORY_SIZE][FEATURE_VECTOR_SIZE];
    int history_index;
    int history_count;
} SGFeatureVector;

typedef struct {
    float cpu_usage;
    float mem_usage;
    float load_normalized;
    float disk_activity;
    float net_activity;
    float proc_count_normalized;
    float cpu_delta;
    float mem_delta;
    float io_rate;
    float net_rate;
    float load_trend;
    float process_spawn_rate;
} SGNormalizedFeatures;

extern SGFeatureVector g_features;

int sg_features_init(void);
int sg_features_extract(const SGSystemMetrics *metrics, float *output);
void sg_features_normalize(float *features, int size);
void sg_features_update_history(const float *features);

#endif