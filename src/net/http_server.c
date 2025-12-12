#include "http_server.h"
#include "../util/logging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
static inline void close_socket(int fd) { closesocket((SOCKET)fd); }
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#define close_socket close
#endif

#include <sys/stat.h>
#include <errno.h>

#define MAX_CLIENTS 32
#define BUFFER_SIZE 8192
#define MAX_PATH_LEN 512

typedef struct {
    int fd;
    bool is_sse;  // Server-Sent Events connection
} client_connection_t;

struct http_server {
    int listen_fd;
    uint16_t port;
    char static_dir[256];
    http_api_handler_t api_handler;
    void *api_user_data;
    bool running;
    client_connection_t clients[MAX_CLIENTS];
    size_t client_count;
};

static int make_socket_non_blocking(int fd) {
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(fd, FIONBIO, &mode);
#else
    int flags = fcntl(fd, F_GETFL, 0);
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
}

static int read_file_content(const char *filepath, char **content, size_t *size) {
    FILE *f = fopen(filepath, "rb");
    if (!f) return -1;
    
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    *content = malloc(len + 1);
    if (!*content) {
        fclose(f);
        return -1;
    }
    
    size_t read = fread(*content, 1, len, f);
    fclose(f);
    
    if (read != (size_t)len) {
        free(*content);
        return -1;
    }
    
    (*content)[len] = '\0';
    *size = len;
    return 0;
}

static const char* get_mime_type(const char *filename) {
    const char *ext = strrchr(filename, '.');
    if (!ext) return "text/plain";
    
    if (strcmp(ext, ".html") == 0) return "text/html";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".json") == 0) return "application/json";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".svg") == 0) return "image/svg+xml";
    return "application/octet-stream";
}

static void send_response(int fd, int status, const char *status_text, 
                         const char *content_type, const char *body, size_t body_len) {
    if (fd < 0) return;
    
    char header[1024];
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Connection: close\r\n"
        "\r\n",
        status, status_text, content_type ? content_type : "text/plain", body_len);
    
    if (header_len < 0 || header_len >= (int)sizeof(header)) {
        return;
    }
    
#ifdef _WIN32
    send((SOCKET)fd, header, header_len, 0);
    if (body && body_len > 0) {
        send((SOCKET)fd, body, (int)body_len, 0);
    }
#else
    send(fd, header, header_len, 0);
    if (body && body_len > 0) {
        send(fd, body, body_len, 0);
    }
#endif
}

static void send_sse_response(int fd) {
    if (fd < 0) return;
    const char *header = 
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/event-stream\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: keep-alive\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "\r\n";
#ifdef _WIN32
    send((SOCKET)fd, header, (int)strlen(header), 0);
#else
    send(fd, header, strlen(header), 0);
#endif
}

static void handle_static_file(http_server_t *srv, int fd, const char *path) {
    if (!srv || fd < 0 || !path) {
        return;
    }
    
    char filepath[MAX_PATH_LEN];
    // Default to index.html for root
    if (strcmp(path, "/") == 0) {
        snprintf(filepath, sizeof(filepath), "%s/index.html", srv->static_dir);
    } else {
        snprintf(filepath, sizeof(filepath), "%s%s", srv->static_dir, path);
    }
    
    // Ensure filepath is null-terminated
    filepath[sizeof(filepath) - 1] = '\0';
    
    char *content;
    size_t size;
    if (read_file_content(filepath, &content, &size) == 0) {
        send_response(fd, 200, "OK", get_mime_type(filepath), content, size);
        free(content);
    } else {
        const char *not_found = "404 Not Found";
        send_response(fd, 404, "Not Found", "text/plain", not_found, strlen(not_found));
    }
}

static void handle_api_request(http_server_t *srv, int fd, const char *method, 
                               const char *path, const char *body, size_t body_len) {
    if (!srv || fd < 0) {
        return;
    }
    
    if (srv->api_handler) {
        char response[16384];
        size_t response_len = sizeof(response);
        
        int result = srv->api_handler(method, path, body ? body : "", body_len, response, &response_len, srv->api_user_data);
        
        if (result == 0) {
            send_response(fd, 200, "OK", "application/json", response, response_len);
        } else {
            const char *error = "{\"error\":\"Internal server error\"}";
            send_response(fd, 500, "Internal Server Error", "application/json", error, strlen(error));
        }
    } else {
        const char *error = "{\"error\":\"API handler not set\"}";
        send_response(fd, 500, "Internal Server Error", "application/json", error, strlen(error));
    }
}

static void parse_request(char *buffer, char *method, size_t method_len_unused,
                         char *path, size_t path_len_unused, char **body, size_t *body_len) {
    (void)method_len_unused;
    (void)path_len_unused;
    *body = NULL;
    *body_len = 0;
    
    char *line = strtok(buffer, "\r\n");
    if (!line) return;
    
    // Parse request line: METHOD PATH HTTP/1.1
    sscanf(line, "%255s %255s", method, path);
    
    // Find body (after \r\n\r\n)
    char *body_start = strstr(buffer, "\r\n\r\n");
    if (body_start) {
        *body = body_start + 4;
        *body_len = strlen(*body);
    }
}

int http_server_init(http_server_t **server, uint16_t port, const char *static_dir) {
    *server = calloc(1, sizeof(http_server_t));
    if (!*server) return -1;
    
    (*server)->port = port;
    (*server)->client_count = 0;
    (*server)->running = false;
    strncpy((*server)->static_dir, static_dir, sizeof((*server)->static_dir) - 1);
    (*server)->static_dir[sizeof((*server)->static_dir) - 1] = '\0';
    
    // Initialize all client FDs to -1
    for (size_t i = 0; i < MAX_CLIENTS; i++) {
        (*server)->clients[i].fd = -1;
        (*server)->clients[i].is_sse = false;
    }
    
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        free(*server);
        return -1;
    }
#endif
    
#ifdef _WIN32
    SOCKET listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock == INVALID_SOCKET) {
        free(*server);
        WSACleanup();
        return -1;
    }
    (*server)->listen_fd = (int)listen_sock;
#else
    (*server)->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if ((*server)->listen_fd < 0) {
        free(*server);
        return -1;
    }
#endif
    
    int reuse = 1;
    setsockopt((*server)->listen_fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
    
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    
    if (bind((*server)->listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        log_error("Failed to bind HTTP server to port %d: %s", port, strerror(errno));
        close_socket((*server)->listen_fd);
        free(*server);
        return -1;
    }
    
    if (listen((*server)->listen_fd, 5) < 0) {
        close_socket((*server)->listen_fd);
        free(*server);
        return -1;
    }
    
    make_socket_non_blocking((*server)->listen_fd);
    
    log_info("HTTP server initialized on port %d, serving from %s", port, static_dir);
    return 0;
}

int http_server_set_api_handler(http_server_t *server, http_api_handler_t handler, void *user_data) {
    if (!server) return -1;
    server->api_handler = handler;
    server->api_user_data = user_data;
    return 0;
}

int http_server_send_event(http_server_t *server, int client_fd, const char *event, const char *data) {
    if (!server) return -1;
    
    // Find the client
    for (size_t i = 0; i < server->client_count; i++) {
        if (server->clients[i].fd == client_fd && server->clients[i].is_sse) {
            char event_msg[4096];
            int len = snprintf(event_msg, sizeof(event_msg), "event: %s\ndata: %s\n\n", event, data);
#ifdef _WIN32
            send((SOCKET)client_fd, event_msg, len, 0);
#else
            send(client_fd, event_msg, len, 0);
#endif
            return 0;
        }
    }
    return -1;
}

int http_server_run(http_server_t *server) {
    if (!server) return -1;
    
    server->running = true;
    log_info("HTTP server running on port %d", server->port);
    
    while (server->running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET((unsigned int)server->listen_fd, &readfds);
        int max_fd = server->listen_fd;
        
        for (size_t i = 0; i < server->client_count; i++) {
            if (server->clients[i].fd >= 0) {
                FD_SET((unsigned int)server->clients[i].fd, &readfds);
                if (server->clients[i].fd > max_fd) max_fd = server->clients[i].fd;
            }
        }
        
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;  // 100ms
        
#ifdef _WIN32
        int activity = select(0, &readfds, NULL, NULL, &timeout);
#else
        int activity = select(max_fd + 1, &readfds, NULL, NULL, &timeout);
#endif
        
        if (activity < 0 && errno != EINTR) {
            log_error("select() error");
            break;
        }
        
        // Accept new connections
        if (FD_ISSET(server->listen_fd, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);
#ifdef _WIN32
            SOCKET client_sock = accept((SOCKET)server->listen_fd, (struct sockaddr*)&client_addr, &addr_len);
            int client_fd = (int)client_sock;
            if (client_sock != INVALID_SOCKET && client_fd >= 0 && server->client_count < MAX_CLIENTS) {
#else
            int client_fd = accept(server->listen_fd, (struct sockaddr*)&client_addr, &addr_len);
            if (client_fd >= 0 && server->client_count < MAX_CLIENTS) {
#endif
                make_socket_non_blocking(client_fd);
                server->clients[server->client_count].fd = client_fd;
                server->clients[server->client_count].is_sse = false;
                server->client_count++;
#ifdef _WIN32
            } else if (client_sock != INVALID_SOCKET && client_fd >= 0) {
#else
            } else if (client_fd >= 0) {
#endif
                close_socket(client_fd);
            }
        }
        
        // Handle client requests
        for (size_t i = 0; i < server->client_count; i++) {
            if (server->clients[i].fd >= 0 && FD_ISSET(server->clients[i].fd, &readfds)) {
                char buffer[BUFFER_SIZE];
#ifdef _WIN32
                int n = recv((SOCKET)server->clients[i].fd, buffer, (int)(sizeof(buffer) - 1), 0);
#else
                ssize_t n = recv(server->clients[i].fd, buffer, sizeof(buffer) - 1, 0);
#endif
                
                if (n <= 0) {
                    close_socket(server->clients[i].fd);
                    server->clients[i].fd = -1;
                    continue;
                }
                
                buffer[n] = '\0';
                
                char method[256] = {0};
                char path[256] = {0};
                char *body = NULL;
                size_t body_len = 0;
                
                // Ensure buffer is null-terminated and has content
                if (n > 0 && n < sizeof(buffer)) {
                    parse_request(buffer, method, sizeof(method), path, sizeof(path), &body, &body_len);
                } else {
                    // Invalid request, close connection
                    close_socket(server->clients[i].fd);
                    server->clients[i].fd = -1;
                    continue;
                }
                
                // Handle OPTIONS (CORS preflight)
                if (strcmp(method, "OPTIONS") == 0) {
                    const char *cors = 
                        "HTTP/1.1 200 OK\r\n"
                        "Access-Control-Allow-Origin: *\r\n"
                        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                        "Access-Control-Allow-Headers: Content-Type\r\n"
                        "\r\n";
#ifdef _WIN32
                    send((SOCKET)server->clients[i].fd, cors, (int)strlen(cors), 0);
#else
                    send(server->clients[i].fd, cors, strlen(cors), 0);
#endif
                    close_socket(server->clients[i].fd);
                    server->clients[i].fd = -1;
                    continue;
                }
                
                // Handle SSE endpoint
                if (strcmp(path, "/api/events") == 0 && strcmp(method, "GET") == 0) {
                    send_sse_response(server->clients[i].fd);
                    server->clients[i].is_sse = true;
                    // Keep connection open for SSE
                    continue;
                }
                
                // Handle API requests
                if (strncmp(path, "/api/", 5) == 0) {
                    handle_api_request(server, server->clients[i].fd, method, path, body, body_len);
                    close_socket(server->clients[i].fd);
                    server->clients[i].fd = -1;
                } else {
                    // Serve static files
                    handle_static_file(server, server->clients[i].fd, path);
                    close_socket(server->clients[i].fd);
                    server->clients[i].fd = -1;
                }
            }
        }
        
        // Clean up closed connections
        size_t write_idx = 0;
        for (size_t i = 0; i < server->client_count; i++) {
            if (server->clients[i].fd >= 0) {
                server->clients[write_idx++] = server->clients[i];
            }
        }
        server->client_count = write_idx;
    }
    
    return 0;
}

void http_server_stop(http_server_t *server) {
    if (server) {
        server->running = false;
    }
}

void http_server_cleanup(http_server_t *server) {
    if (!server) return;
    
    for (size_t i = 0; i < server->client_count; i++) {
        if (server->clients[i].fd >= 0) {
            close_socket(server->clients[i].fd);
        }
    }
    
    if (server->listen_fd >= 0) {
        close_socket(server->listen_fd);
    }
    
    free(server);
    
#ifdef _WIN32
    WSACleanup();
#endif
}

uint16_t http_server_get_port(http_server_t *server) {
    return server ? server->port : 0;
}

