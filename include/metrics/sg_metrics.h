#ifndef SG_METRICS_H
#define SG_METRICS_H

#include <stdint.h>

typedef struct {
    float cpu_user;
    float cpu_system;
    float cpu_idle;
    float cpu_iowait;
    float cpu_steal;

    uint64_t mem_total;
    uint64_t mem_free;
    uint64_t mem_available;
    uint64_t mem_used;
    uint64_t mem_cached;
    float mem_usage_percent;

    float load_1min;
    float load_5min;
    float load_15min;

    int process_count;

    uint64_t disk_read_bytes;
    uint64_t disk_write_bytes;
    uint64_t disk_read_ops;
    uint64_t disk_write_ops;

    uint64_t net_rx_bytes;
    uint64_t net_tx_bytes;
    uint64_t net_rx_packets;
    uint64_t net_tx_packets;

    uint64_t timestamp;
} SGSystemMetrics;

typedef struct {
    SGSystemMetrics current;
    SGSystemMetrics previous;
    int initialized;
} SGMetricsCollector;

extern SGMetricsCollector g_metrics;

int sg_metrics_init(void);
int sg_metrics_collect(SGSystemMetrics *metrics);
void sg_metrics_compute_delta(SGSystemMetrics *curr, SGSystemMetrics *prev);
void sg_metrics_print(const SGSystemMetrics *m);
const char *sg_metrics_to_json(const SGSystemMetrics *m);

#endif