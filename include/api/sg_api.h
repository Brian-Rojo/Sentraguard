#ifndef SG_API_H
#define SG_API_H

typedef struct {
    int server_socket;
    int running;
    unsigned short port;
    char host[64];
} SGAPIServer;

extern SGAPIServer g_api;

int sg_api_init(const char *host, unsigned short port);
int sg_api_start(void);
void sg_api_stop(void);
int sg_api_get_status_json(char *buffer, int size);
int sg_api_get_metrics_json(char *buffer, int size);
int sg_api_get_alerts_json(char *buffer, int size);

#define api_init sg_api_init
#define api_start sg_api_start
#define api_stop sg_api_stop

#endif