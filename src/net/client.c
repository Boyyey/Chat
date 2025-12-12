#include "client.h"
#include "../util/logging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#define close closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#endif

int client_init(client_t *cli) {
    memset(cli, 0, sizeof(client_t));
    cli->fd = -1;

    #ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        log_error("WSAStartup failed");
        return -1;
    }
    #endif

    return 0;
}

int client_connect(client_t *cli, const char *host, uint16_t port) {
    strncpy(cli->server_host, host, sizeof(cli->server_host) - 1);
    cli->server_port = port;

    cli->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (cli->fd < 0) {
        log_error("Failed to create socket");
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    // Resolve hostname
    struct hostent *he = gethostbyname(host);
    if (!he) {
        log_error("Failed to resolve hostname: %s", host);
        close(cli->fd);
        return -1;
    }
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    if (connect(cli->fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        log_error("Failed to connect to %s:%d: %s", host, port, strerror(errno));
        close(cli->fd);
        cli->fd = -1;
        return -1;
    }

    cli->connected = 1;
    log_info("Connected to %s:%d", host, port);
    return 0;
}

int client_send(client_t *cli, const uint8_t *data, size_t len) {
    if (!cli->connected || cli->fd < 0) {
        return -1;
    }

    ssize_t sent = send(cli->fd, (const char*)data, (int)len, 0);
    if (sent < 0) {
        log_error("Send failed: %s", strerror(errno));
        return -1;
    }

    return (int)sent;
}

int client_recv(client_t *cli, uint8_t *buffer, size_t buffer_len, size_t *received) {
    if (!cli->connected || cli->fd < 0) {
        return -1;
    }

    ssize_t n = recv(cli->fd, (char*)buffer, (int)buffer_len, 0);
    if (n < 0) {
        log_error("Recv failed: %s", strerror(errno));
        return -1;
    }
    if (n == 0) {
        log_info("Connection closed by server");
        client_disconnect(cli);
        return -1;
    }

    *received = (size_t)n;
    return 0;
}

void client_disconnect(client_t *cli) {
    if (cli->fd >= 0) {
        close(cli->fd);
        cli->fd = -1;
    }
    cli->connected = 0;
}

void client_cleanup(client_t *cli) {
    client_disconnect(cli);
    #ifdef _WIN32
    WSACleanup();
    #endif
}

