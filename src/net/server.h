#ifndef SERVER_H
#define SERVER_H

#include "session.h"
#include <stdint.h>

typedef struct {
    int listen_fd;
    uint16_t port;
    int running;
    session_t *clients;
    size_t client_count;
    size_t client_capacity;
    identity_keypair_t server_keys;  // Server's identity keys
} server_t;

int server_init(server_t *srv, uint16_t port);
int server_run(server_t *srv);
void server_cleanup(server_t *srv);
int server_broadcast(server_t *srv, const char *from, const uint8_t *data, size_t data_len);
int server_send_to_client(server_t *srv, const char *to, const uint8_t *data, size_t data_len);

#endif // SERVER_H

