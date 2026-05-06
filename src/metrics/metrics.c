#define _GNU_SOURCE

#include "metrics/sg_metrics.h"
#include "core/sg_logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <time.h>

SGMetricsCollector g_metrics;

static int count_processes(void) {
    DIR *proc = opendir("/proc");
    if (!proc) return 0;

    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(proc)) != NULL) {
        if (entry->d_type == 4) {
            int pid = atoi(entry->d_name);
            if (pid > 0) count++;
        }
    }
    closedir(proc);
    return count;
}

static int parse_cpu_line(char *line, float *user, float *nice, float *system_val,
                          float *idle, float *iowait, float *steal) {
    char cpu[32];
    int matches = sscanf(line, "%s %f %f %f %f %f %f",
                         cpu, user, nice, system_val, idle, iowait, steal);
    return (matches >= 5) ? 0 : -1;
}

int sg_metrics_init(void) {
    memset(&g_metrics, 0, sizeof(SGMetricsCollector));
    g_metrics.initialized = 1;
    sg_logger_log(LOG_LEVEL_INFO, "Metrics collector initialized");
    return 0;
}

int sg_metrics_collect(SGSystemMetrics *metrics) {
    if (!metrics) return -1;

    memset(metrics, 0, sizeof(SGSystemMetrics));
    metrics->timestamp = time(NULL);

    FILE *fp;

    fp = fopen("/proc/stat", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "cpu ", 4) == 0) {
                float user = 0, nice = 0, system_val = 0, idle = 0, iowait = 0, steal = 0;
                if (parse_cpu_line(line, &user, &nice, &system_val, &idle, &iowait, &steal) == 0) {
                    metrics->cpu_user = user;
                    metrics->cpu_system = system_val;
                    metrics->cpu_idle = idle;
                    metrics->cpu_iowait = iowait;
                    metrics->cpu_steal = steal;
                }
                break;
            }
        }
        fclose(fp);
    }

    fp = fopen("/proc/meminfo", "r");
    if (fp) {
        char line[128];
        uint64_t mem_total = 0, mem_free = 0, mem_available = 0, mem_cached = 0;

        while (fgets(line, sizeof(line), fp)) {
            sscanf(line, "MemTotal: %lu kB", &mem_total);
            sscanf(line, "MemFree: %lu kB", &mem_free);
            sscanf(line, "MemAvailable: %lu kB", &mem_available);
            sscanf(line, "Cached: %lu kB", &mem_cached);
        }

        metrics->mem_total = mem_total * 1024;
        metrics->mem_free = mem_free * 1024;
        metrics->mem_available = mem_available * 1024;
        metrics->mem_cached = mem_cached * 1024;
        metrics->mem_used = metrics->mem_total - metrics->mem_available;

        if (metrics->mem_total > 0) {
            metrics->mem_usage_percent = (float)(metrics->mem_used * 100) / (float)metrics->mem_total;
        }
        fclose(fp);
    }

    fp = fopen("/proc/loadavg", "r");
    if (fp) {
        fscanf(fp, "%f %f %f", &metrics->load_1min, &metrics->load_5min, &metrics->load_15min);
        fclose(fp);
    }

    metrics->process_count = count_processes();

    fp = fopen("/proc/diskstats", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            uint64_t maj, min, rdc, rds, rd_bytes, wrc, wds, wr_bytes;
            if (sscanf(line, "%lu %lu %*s %lu %lu %lu %lu %lu %lu",
                       &maj, &min, &rdc, &rds, &rd_bytes, &wrc, &wds, &wr_bytes) == 8) {
                metrics->disk_read_bytes += rd_bytes;
                metrics->disk_write_bytes += wr_bytes;
                metrics->disk_read_ops += rdc;
                metrics->disk_write_ops += wrc;
            }
        }
        fclose(fp);
    }

    fp = fopen("/proc/net/dev", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "  Inter-", 9) == 0 || strncmp(line, "  face", 6) == 0) continue;

            char iface[32];
            uint64_t rx_bytes, tx_bytes, rx_packets, tx_packets;
            if (sscanf(line, " %[^:]: %lu %lu %*u %*u %*u %*u %*u %*u %lu %lu",
                       iface, &rx_bytes, &rx_packets, &tx_bytes, &tx_packets) == 4) {
                if (strcmp(iface, "lo") != 0) {
                    metrics->net_rx_bytes += rx_bytes;
                    metrics->net_tx_bytes += tx_bytes;
                    metrics->net_rx_packets += rx_packets;
                    metrics->net_tx_packets += tx_packets;
                }
            }
        }
        fclose(fp);
    }

    if (g_metrics.initialized) {
        sg_metrics_compute_delta(metrics, &g_metrics.previous);
    }

    g_metrics.previous = *metrics;
    g_metrics.initialized = 1;

    return 0;
}

void sg_metrics_compute_delta(SGSystemMetrics *curr, SGSystemMetrics *prev) {
    if (!curr || !prev) return;

    curr->disk_read_bytes = (curr->disk_read_bytes >= prev->disk_read_bytes) ?
                            (curr->disk_read_bytes - prev->disk_read_bytes) : 0;
    curr->disk_write_bytes = (curr->disk_write_bytes >= prev->disk_write_bytes) ?
                             (curr->disk_write_bytes - prev->disk_write_bytes) : 0;
    curr->net_rx_bytes = (curr->net_rx_bytes >= prev->net_rx_bytes) ?
                         (curr->net_rx_bytes - prev->net_rx_bytes) : 0;
    curr->net_tx_bytes = (curr->net_tx_bytes >= prev->net_tx_bytes) ?
                         (curr->net_tx_bytes - prev->net_tx_bytes) : 0;
}

void sg_metrics_print(const SGSystemMetrics *m) {
    if (!m) return;
    sg_logger_log(LOG_LEVEL_DEBUG,
        "CPU: %.1f%% | MEM: %.1f%% | Load: %.2f | Procs: %d | DISK: R=%lu W=%lu | NET: RX=%lu TX=%lu",
        100.0f - m->cpu_idle, m->mem_usage_percent, m->load_1min, m->process_count,
        m->disk_read_bytes, m->disk_write_bytes, m->net_rx_bytes, m->net_tx_bytes);
}

const char *sg_metrics_to_json(const SGSystemMetrics *m) {
    static char json[2048];
    snprintf(json, sizeof(json),
        "{\"timestamp\":%lu,\"cpu\":{\"user\":%.2f,\"system\":%.2f,\"idle\":%.2f},"
        "\"memory\":{\"total\":%lu,\"used\":%lu,\"available\":%lu,\"percent\":%.2f},"
        "\"load\":{\"1min\":%.2f,\"5min\":%.2f,\"15min\":%.2f},"
        "\"processes\":%d,\"disk\":{\"read_bytes\":%lu,\"write_bytes\":%lu},"
        "\"network\":{\"rx_bytes\":%lu,\"tx_bytes\":%lu}}",
        (unsigned long)m->timestamp,
        m->cpu_user, m->cpu_system, m->cpu_idle,
        m->mem_total, m->mem_used, m->mem_available, m->mem_usage_percent,
        m->load_1min, m->load_5min, m->load_15min,
        m->process_count, m->disk_read_bytes, m->disk_write_bytes,
        m->net_rx_bytes, m->net_tx_bytes
    );
    return json;
}