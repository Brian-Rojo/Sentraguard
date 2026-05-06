#ifndef SG_CONFIG_H
#define SG_CONFIG_H

#define SG_VERSION "1.0.0"
#define SG_BUILD "production"

#define NETWORK_INPUT_SIZE  12
#define NETWORK_HIDDEN_SIZE 16
#define NETWORK_OUTPUT_SIZE 1

#define DEFAULT_ANOMALY_THRESHOLD 0.75f
#define DEFAULT_SAMPLE_INTERVAL_MS 2000
#define DEFAULT_LOG_LEVEL 1

#define DEFAULT_LOG_PATH "/var/log/sentraguard.log"
#define DEFAULT_CONFIG_PATH "/etc/sentraguard/config.json"
#define DEFAULT_WEIGHTS_PATH "/var/lib/sentraguard/weights.bin"
#define DEFAULT_PID_PATH "/var/run/sentraguard.pid"

#define DEFAULT_API_PORT 8080
#define DEFAULT_API_HOST "127.0.0.1"
#define MAX_CONNECTIONS 10

#define MAX_ALERTS 500

enum {
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_ALERT
};

typedef struct {
    float anomaly_threshold;
    int sample_interval_ms;
    int log_level;
    char log_path[256];
    char config_path[256];
    char weights_path[256];
    char pid_path[256];
    char api_host[64];
    int api_port;
    int daemon_mode;
    int verbose;
} SGConfig;

extern SGConfig g_config;

int sg_config_load(const char *path);
int sg_config_save(const char *path);
void sg_config_set_defaults(void);
void sg_config_print(void);

#endif