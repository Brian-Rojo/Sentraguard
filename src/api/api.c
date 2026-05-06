#define _GNU_SOURCE

#include "api/sg_api.h"
#include "core/sg_config.h"
#include "core/sg_logger.h"
#include "metrics/sg_metrics.h"
#include "ai/sg_detector.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <time.h>

SGAPIServer g_api;
static pthread_t api_thread;

static const char *http_response_200 = "HTTP/1.1 200 OK\r\n";
static const char *http_response_404 = "HTTP/1.1 404 Not Found\r\n";
static const char *http_content_type_json = "Content-Type: application/json\r\n";
static const char *http_cors = "Access-Control-Allow-Origin: *\r\n";

static int send_response(int client_fd, const char *status, const char *body) {
    char header[512];
    int header_len = snprintf(header, sizeof(header),
        "%s%s%sContent-Length: %zu\r\n\r\n",
        status, http_content_type_json, http_cors, strlen(body));

    write(client_fd, header, header_len);
    write(client_fd, body, strlen(body));
    return 0;
}

static void *api_worker(void *arg) {
    int client_fd = *(int *)arg;
    free(arg);

    char buffer[4096];
    ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);

    if (bytes_read <= 0) {
        close(client_fd);
        return NULL;
    }
    buffer[bytes_read] = '\0';

    char method[16], path[128];
    if (sscanf(buffer, "%15s %127s", method, path) != 2) {
        close(client_fd);
        return NULL;
    }

    if (strcmp(method, "GET") != 0) {
        close(client_fd);
        return NULL;
    }

    char response[16384] = {0};

    if (strcmp(path, "/status") == 0) {
        sg_api_get_status_json(response, sizeof(response));
        send_response(client_fd, http_response_200, response);
    } else if (strcmp(path, "/metrics") == 0) {
        sg_api_get_metrics_json(response, sizeof(response));
        send_response(client_fd, http_response_200, response);
    } else if (strcmp(path, "/alerts") == 0) {
        sg_api_get_alerts_json(response, sizeof(response));
        send_response(client_fd, http_response_200, response);
    } else if (strcmp(path, "/health") == 0) {
        snprintf(response, sizeof(response), "{\"status\":\"ok\",\"timestamp\":%ld}", (long)time(NULL));
        send_response(client_fd, http_response_200, response);
    } else {
        snprintf(response, sizeof(response), "{\"error\":\"Not Found\",\"path\":\"%s\"}", path);
        send_response(client_fd, http_response_404, response);
    }

    close(client_fd);
    return NULL;
}

static void *api_server_loop(void *arg) {
    (void)arg;

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(g_api.host);
    server_addr.sin_port = htons(g_api.port);

    g_api.server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (g_api.server_socket < 0) {
        sg_logger_log(LOG_LEVEL_ERROR, "Failed to create API socket");
        return NULL;
    }

    int opt = 1;
    setsockopt(g_api.server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(g_api.server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        sg_logger_log(LOG_LEVEL_ERROR, "Failed to bind API on %s:%d", g_api.host, g_api.port);
        close(g_api.server_socket);
        g_api.server_socket = -1;
        return NULL;
    }

    if (listen(g_api.server_socket, MAX_CONNECTIONS) < 0) {
        sg_logger_log(LOG_LEVEL_ERROR, "Failed to listen on API socket");
        close(g_api.server_socket);
        g_api.server_socket = -1;
        return NULL;
    }

    sg_logger_log(LOG_LEVEL_INFO, "API server listening on http://%s:%d", g_api.host, g_api.port);

    while (g_api.running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(g_api.server_socket, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            if (g_api.running) {
                sg_logger_log(LOG_LEVEL_ERROR, "Failed to accept connection");
            }
            continue;
        }

        int *client_arg = malloc(sizeof(int));
        *client_arg = client_fd;

        pthread_t worker;
        pthread_create(&worker, NULL, api_worker, client_arg);
        pthread_detach(worker);
    }

    return NULL;
}

int sg_api_init(const char *host, unsigned short port) {
    memset(&g_api, 0, sizeof(SGAPIServer));
    strncpy(g_api.host, host, sizeof(g_api.host) - 1);
    g_api.port = port;
    g_api.running = 0;
    g_api.server_socket = -1;
    return 0;
}

int sg_api_start(void) {
    if (g_api.running) return 0;

    g_api.running = 1;
    pthread_create(&api_thread, NULL, api_server_loop, NULL);
    return 0;
}

void sg_api_stop(void) {
    if (!g_api.running) return;

    g_api.running = 0;

    if (g_api.server_socket >= 0) {
        close(g_api.server_socket);
        g_api.server_socket = -1;
    }

    pthread_cancel(api_thread);
    sg_logger_log(LOG_LEVEL_INFO, "API server stopped");
}

int sg_api_get_status_json(char *buffer, int size) {
    time_t now = time(NULL);
    return snprintf(buffer, size,
        "{\"service\":\"SENTRAGUARD\",\"version\":\"%s\",\"status\":\"running\","
        "\"timestamp\":%ld,\"anomaly_threshold\":%.2f,\"last_anomaly_score\":%.4f,"
        "\"alert_count\":%d,\"api_port\":%d}",
        SG_VERSION, (long)now,
        g_config.anomaly_threshold,
        sg_detector_get_last_score(),
        sg_detector_get_alert_count(),
        g_api.port
    );
}

int sg_api_get_metrics_json(char *buffer, int size) {
    return snprintf(buffer, size, "%s", sg_metrics_to_json(&g_metrics.current));
}

int sg_api_get_alerts_json(char *buffer, int size) {
    return snprintf(buffer, size, "%s", sg_detector_get_alerts_json());
}