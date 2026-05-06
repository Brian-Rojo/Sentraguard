#define _GNU_SOURCE

#include "core/sg_config.h"
#include "core/sg_logger.h"
#include "metrics/sg_metrics.h"
#include "metrics/sg_features.h"
#include "ai/sg_neural_net.h"
#include "ai/sg_detector.h"
#include "api/sg_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>

static volatile int g_running = 1;

static void signal_handler(int signum) {
    (void)signum;
    g_running = 0;
}

static void print_banner(void) {
    printf("\n");
    printf("  SENTRAGUARD v%s - Lightweight AI Security Monitoring Agent\n", SG_VERSION);
    printf("  Build: %s | Architecture: %s\n", SG_BUILD,
#if defined(__x86_64__) || defined(_M_X64)
           "x86_64"
#elif defined(__aarch64__) || defined(_M_ARM64)
           "ARM64"
#else
           "Unknown"
#endif
    );
    printf("  ==============================================================\n\n");
}

static int ensure_directories(void) {
    char *dirs[] = {
        "/etc/sentraguard",
        "/var/lib/sentraguard",
        "/var/log",
        "/var/run",
        NULL
    };

    for (int i = 0; dirs[i]; i++) {
        struct stat st;
        if (stat(dirs[i], &st) != 0) {
            if (mkdir(dirs[i], 0755) != 0) {
                fprintf(stderr, "Warning: cannot create %s\n", dirs[i]);
            }
        }
    }

    return 0;
}

static int daemonize(void) {
    pid_t pid = fork();

    if (pid < 0) return -1;
    if (pid > 0) exit(0);

    if (setsid() < 0) return -1;

    signal(SIGHUP, SIG_IGN);

    pid = fork();
    if (pid < 0) return -1;
    if (pid > 0) exit(0);

    umask(0);
    chdir("/");

    for (int i = 0; i < 3; i++) {
        close(i);
        open("/dev/null", O_RDWR);
        dup(0);
        dup(0);
    }

    return 0;
}

static void usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n", prog);
    printf("Options:\n");
    printf("  -c <config>   Configuration file path\n");
    printf("  -d            Run as daemon\n");
    printf("  -v            Verbose output\n");
    printf("  -h            Show this help\n");
}

int main(int argc, char *argv[]) {
    char config_path[256] = {0};
    int daemon_mode = 0;
    int verbose = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0 && i + 1 < argc) {
            strncpy(config_path, argv[++i], sizeof(config_path) - 1);
        } else if (strcmp(argv[i], "-d") == 0) {
            daemon_mode = 1;
        } else if (strcmp(argv[i], "-v") == 0) {
            verbose = 1;
        } else if (strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        }
    }

    print_banner();

    ensure_directories();

    sg_config_set_defaults();

    if (config_path[0] != '\0') {
        sg_config_load(config_path);
    }

    if (verbose || g_config.verbose) {
        g_config.verbose = 1;
    }
    if (daemon_mode || g_config.daemon_mode) {
        g_config.daemon_mode = 1;
    }

    sg_logger_init(g_config.log_path, g_config.log_level);

    sg_logger_log(LOG_LEVEL_INFO, "SENTRAGUARD v%s starting...", SG_VERSION);
    sg_config_print();

    sg_metrics_init();
    sg_features_init();
    sg_neural_net_init();
    sg_neural_net_load_weights(g_config.weights_path);
    sg_detector_init();
    sg_api_init(g_config.api_host, g_config.api_port);

    if (g_config.daemon_mode) {
        sg_logger_log(LOG_LEVEL_INFO, "Daemonizing...");
        if (daemonize() != 0) {
            sg_logger_log(LOG_LEVEL_ERROR, "Failed to daemonize");
            return 1;
        }
        FILE *fp = fopen(g_config.pid_path, "w");
        if (fp) {
            fprintf(fp, "%d\n", getpid());
            fclose(fp);
        }
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    sg_api_start();

    sg_logger_log(LOG_LEVEL_INFO, "SENTRAGUARD is running. Press Ctrl+C to stop.");

    while (g_running) {
        SGSystemMetrics metrics;
        if (sg_metrics_collect(&metrics) == 0) {
            sg_detector_analyze(&metrics);

            if (g_config.verbose) {
                sg_metrics_print(&metrics);
            }
        }

        usleep(g_config.sample_interval_ms * 1000);
    }

    sg_logger_log(LOG_LEVEL_INFO, "SENTRAGUARD shutting down...");

    sg_api_stop();
    sg_logger_close();

    unlink(g_config.pid_path);

    sg_logger_log(LOG_LEVEL_INFO, "SENTRAGUARD stopped");

    return 0;
}