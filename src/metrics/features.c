#define _GNU_SOURCE

#include "metrics/sg_features.h"
#include <string.h>
#include <math.h>

static float previous_cpu = 0.0f;
static float previous_mem = 0.0f;
static int previous_procs = 0;
static float previous_load = 0.0f;

SGFeatureVector g_features;

static float clamp(float value, float min_val, float max_val) {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

int sg_features_init(void) {
    memset(&g_features, 0, sizeof(SGFeatureVector));
    g_features.history_index = 0;
    g_features.history_count = 0;
    return 0;
}

int sg_features_extract(const SGSystemMetrics *metrics, float *output) {
    if (!metrics || !output) return -1;

    float cpu_usage = clamp((100.0f - metrics->cpu_idle) / 100.0f, 0.0f, 1.0f);
    float mem_usage = clamp(metrics->mem_usage_percent / 100.0f, 0.0f, 1.0f);
    float load_normalized = clamp(metrics->load_1min / 10.0f, 0.0f, 1.0f);

    float max_disk = 100.0f * 1024.0f * 1024.0f;
    float disk_activity = clamp((float)(metrics->disk_read_bytes + metrics->disk_write_bytes) / max_disk, 0.0f, 1.0f);

    float max_net = 50.0f * 1024.0f * 1024.0f;
    float net_activity = clamp((float)(metrics->net_rx_bytes + metrics->net_tx_bytes) / max_net, 0.0f, 1.0f);

    float proc_normalized = clamp((float)metrics->process_count / 500.0f, 0.0f, 1.0f);

    float cpu_delta = fabsf(cpu_usage - previous_cpu);
    previous_cpu = cpu_usage;

    float mem_delta = fabsf(mem_usage - previous_mem);
    previous_mem = mem_usage;

    float load_trend = clamp(metrics->load_1min - previous_load, -1.0f, 1.0f) / 2.0f;
    previous_load = metrics->load_1min;

    float process_spawn_rate = clamp((float)(metrics->process_count - previous_procs) / 10.0f, -1.0f, 1.0f);
    previous_procs = metrics->process_count;

    output[0] = cpu_usage;
    output[1] = mem_usage;
    output[2] = load_normalized;
    output[3] = disk_activity;
    output[4] = net_activity;
    output[5] = proc_normalized;
    output[6] = cpu_delta;
    output[7] = mem_delta;
    output[8] = disk_activity;
    output[9] = net_activity;
    output[10] = load_trend;
    output[11] = process_spawn_rate;

    sg_features_update_history(output);

    return 0;
}

void sg_features_normalize(float *features, int size) {
    for (int i = 0; i < size; i++) {
        if (features[i] < 0.0f) features[i] = 0.0f;
        if (features[i] > 1.0f) features[i] = 1.0f;
    }
}

void sg_features_update_history(const float *features) {
    if (!features) return;

    int idx = g_features.history_index;
    for (int i = 0; i < FEATURE_VECTOR_SIZE; i++) {
        g_features.history[idx][i] = features[i];
    }

    g_features.history_index = (g_features.history_index + 1) % HISTORY_SIZE;
    if (g_features.history_count < HISTORY_SIZE) {
        g_features.history_count++;
    }
}