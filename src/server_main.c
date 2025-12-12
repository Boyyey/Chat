#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <stdint.h>
#include "net/server.h"
#include "util/logging.h"

static server_t g_server;
static int g_running = 1;

void signal_handler(int sig) {
    (void)sig;
    g_running = 0;
    log_info("Shutting down server...");
}

int main(int argc, char *argv[]) {
    uint16_t port = 9000;

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = (uint16_t)atoi(argv[i + 1]);
            i++;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [--port PORT]\n", argv[0]);
            printf("  --port PORT    Server port (default: 9000)\n");
            return 0;
        }
    }

    log_set_level(LOG_INFO);
    log_info("Starting Lament E2EE Chat Server");

    if (server_init(&g_server, port) != 0) {
        log_error("Failed to initialize server");
        return 1;
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    #ifdef _WIN32
    signal(SIGBREAK, signal_handler);
    #endif

    g_server.running = g_running;
    server_run(&g_server);

    server_cleanup(&g_server);
    log_info("Server stopped");
    return 0;
}

