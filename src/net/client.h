#ifndef CLIENT_H
#define CLIENT_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    int fd;
    char server_host[256];
    uint16_t server_port;
    int connected;
} client_t;

int client_init(client_t *cli);
int client_connect(client_t *cli, const char *host, uint16_t port);
int client_send(client_t *cli, const uint8_t *data, size_t len);
int client_recv(client_t *cli, uint8_t *buffer, size_t buffer_len, size_t *received);
void client_disconnect(client_t *cli);
void client_cleanup(client_t *cli);

#endif // CLIENT_H

