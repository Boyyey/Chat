#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct http_server http_server_t;

// Callback for handling API requests
typedef int (*http_api_handler_t)(const char *method, const char *path, 
                                   const char *body, size_t body_len,
                                   char *response, size_t *response_len,
                                   void *user_data);

int http_server_init(http_server_t **server, uint16_t port, const char *static_dir);
int http_server_set_api_handler(http_server_t *server, http_api_handler_t handler, void *user_data);
int http_server_run(http_server_t *server);
void http_server_stop(http_server_t *server);
void http_server_cleanup(http_server_t *server);
uint16_t http_server_get_port(http_server_t *server);

// SSE (Server-Sent Events) for real-time updates
int http_server_send_event(http_server_t *server, int client_fd, const char *event, const char *data);

#endif // HTTP_SERVER_H

