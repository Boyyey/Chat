#include "server.h"
#include "session.h"
#include "message.h"
#include "../crypto/handshake.h"
#include "../storage/ks.h"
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
#define SHUT_RDWR SD_BOTH
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <unistd.h>
#include <fcntl.h>
#endif

int server_init(server_t *srv, uint16_t port) {
    // Initialize key storage first
    if (ks_init(NULL) != 0) {
        log_error("Failed to initialize key storage");
        return -1;
    }
    memset(srv, 0, sizeof(server_t));
    srv->port = port;
    srv->client_capacity = 16;
    srv->clients = malloc(srv->client_capacity * sizeof(session_t));
    
    // Generate server identity keys (or load if exists)
    // Server needs keys to perform handshake with clients
    const char *key_path = ks_get_key_path();
    if (ks_key_exists()) {
        if (keys_load_identity(&srv->server_keys, key_path) != 0) {
            log_warn("Failed to load server keys, generating new ones");
            if (keys_generate_identity(&srv->server_keys) != 0) {
                log_error("Failed to generate server keys");
                return -1;
            }
            keys_save_identity(&srv->server_keys, key_path);
        }
    } else {
        if (keys_generate_identity(&srv->server_keys) != 0) {
            log_error("Failed to generate server keys");
            return -1;
        }
        keys_save_identity(&srv->server_keys, key_path);
    }

    #ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        log_error("WSAStartup failed");
        return -1;
    }
    #endif

    srv->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->listen_fd < 0) {
        log_error("Failed to create socket");
        return -1;
    }

    int opt = 1;
    #ifdef _WIN32
    setsockopt(srv->listen_fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
    #else
    setsockopt(srv->listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    #endif

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(srv->listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        log_error("Failed to bind to port %d: %s", port, strerror(errno));
        close(srv->listen_fd);
        return -1;
    }

    if (listen(srv->listen_fd, 10) < 0) {
        log_error("Failed to listen: %s", strerror(errno));
        close(srv->listen_fd);
        return -1;
    }

    log_info("Server listening on port %d", port);
    return 0;
}

// Unused - replaced by select-based handling in server_run
__attribute__((unused)) static void handle_client(server_t *srv, int client_fd) {
    session_t session;
    session_init(&session, client_fd);
    
    // Start server handshake
    if (session_start_handshake(&session, &srv->server_keys) != 0) {
        log_error("Failed to start server handshake");
        session_cleanup(&session);
        close(client_fd);
        return;
    }
    
    // Add session to server's client list
    if (srv->client_count >= srv->client_capacity) {
        srv->client_capacity *= 2;
        srv->clients = realloc(srv->clients, srv->client_capacity * sizeof(session_t));
    }
    srv->clients[srv->client_count++] = session;
    size_t client_idx = srv->client_count - 1;
    
    char buffer[8192];
    int handshake_done = 0;
    
    while (srv->running) {
        ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        
        if (n <= 0) {
            log_info("Client disconnected");
            break;
        }
        
        if (!handshake_done) {
            // Handle handshake MSG1 from client
            int result = session_process_handshake_msg(&srv->clients[client_idx], 
                                                       (const uint8_t*)buffer, n, 1);
            if (result == 1) {
                // Create and send MSG2
                unsigned char msg2[512];
                size_t msg2_len;
                if (handshake_create_msg2(&srv->clients[client_idx].handshake, 
                                         msg2, &msg2_len, sizeof(msg2)) == 0) {
                    if (handshake_derive_server_keys(&srv->clients[client_idx].handshake) == 0) {
                        send(client_fd, (const char*)msg2, (int)msg2_len, 0);
                        srv->clients[client_idx].handshake_complete = 1;
                        srv->clients[client_idx].session = &srv->clients[client_idx].handshake.session;
                        srv->clients[client_idx].authenticated = 1;
                        handshake_done = 1;
                        log_info("Handshake complete with client");
                        continue;
                    }
                }
                log_error("Failed to complete server handshake");
                break;
            } else if (result < 0) {
                log_error("Handshake failed");
                break;
            }
        } else {
            // Relay encrypted message - parse and route to specific recipient
            buffer[n] = '\0';
            
            message_envelope_t env;
            if (message_json_to_envelope((const char*)buffer, &env) == 0) {
                log_info("Routing message from %s to %s", env.from, env.to);
                // Route to recipient by user_id (name)
                int routed = 0;
                for (size_t i = 0; i < srv->client_count; i++) {
                    if (i != client_idx && srv->clients[i].authenticated && 
                        strcmp(srv->clients[i].user_id, env.to) == 0) {
                        send(srv->clients[i].fd, buffer, (int)n, 0);
                        routed = 1;
                        log_debug("Message routed successfully to %s", env.to);
                        break;
                    }
                }
                if (!routed) {
                    log_warn("Recipient %s not found or offline, message dropped", env.to);
                }
                message_envelope_free(&env);
            } else {
                log_warn("Failed to parse message envelope, broadcasting to all");
                // Fallback: broadcast to all (for backward compatibility)
                for (size_t i = 0; i < srv->client_count; i++) {
                    if (i != client_idx && srv->clients[i].fd >= 0 && srv->clients[i].authenticated) {
                        send(srv->clients[i].fd, buffer, (int)n, 0);
                    }
                }
            }
        }
    }
    
    // Remove from client list
    session_cleanup(&srv->clients[client_idx]);
    for (size_t i = client_idx; i < srv->client_count - 1; i++) {
        srv->clients[i] = srv->clients[i + 1];
    }
    srv->client_count--;
    
    close(client_fd);
}

int server_run(server_t *srv) {
    srv->running = 1;
    log_info("Server running...");

    while (srv->running) {
        fd_set readfds;
        struct timeval timeout;
        int max_fd = srv->listen_fd;
        
        FD_ZERO(&readfds);
        FD_SET(srv->listen_fd, &readfds);
        
        // Add all client sockets
        for (size_t i = 0; i < srv->client_count; i++) {
            if (srv->clients[i].fd >= 0) {
                FD_SET(srv->clients[i].fd, &readfds);
                if (srv->clients[i].fd > max_fd) {
                    max_fd = srv->clients[i].fd;
                }
            }
        }
        
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;
        
        #ifdef _WIN32
        int activity = select(0, &readfds, NULL, NULL, &timeout);
        #else
        int activity = select(max_fd + 1, &readfds, NULL, NULL, &timeout);
        #endif
        
        if (activity < 0 && srv->running) {
            log_error("Select error: %s", strerror(errno));
            continue;
        }
        
        // Check for new connections
        if (FD_ISSET(srv->listen_fd, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);
            
            int client_fd = accept(srv->listen_fd, (struct sockaddr*)&client_addr, &addr_len);
            if (client_fd >= 0) {
                log_info("New connection from %s:%d", 
                         inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
                
                // Initialize new client session
                session_t session;
                session_init(&session, client_fd);
                
                // Start server handshake
                if (session_start_handshake(&session, &srv->server_keys) == 0) {
                    // Add to client list
                    if (srv->client_count >= srv->client_capacity) {
                        srv->client_capacity = srv->client_capacity ? srv->client_capacity * 2 : 8;
                        srv->clients = realloc(srv->clients, srv->client_capacity * sizeof(session_t));
                    }
                    srv->clients[srv->client_count++] = session;
                } else {
                    log_error("Failed to start handshake for new client");
                    close(client_fd);
                }
            }
        }
        
        // Check for data from existing clients
        for (size_t i = 0; i < srv->client_count; i++) {
            if (srv->clients[i].fd >= 0 && FD_ISSET(srv->clients[i].fd, &readfds)) {
                char buffer[8192];
                ssize_t n = recv(srv->clients[i].fd, buffer, sizeof(buffer) - 1, 0);
                
                if (n <= 0) {
                    // Client disconnected
                    log_info("Client disconnected");
                    session_cleanup(&srv->clients[i]);
                    close(srv->clients[i].fd);
                    
                    // Remove from list
                    for (size_t j = i; j < srv->client_count - 1; j++) {
                        srv->clients[j] = srv->clients[j + 1];
                    }
                    srv->client_count--;
                    i--;  // Adjust index after removal
                    continue;
                }
                
                buffer[n] = '\0';
                
                // Check for registration message first
                buffer[n] = '\0';
                if (strncmp((const char*)buffer, "REGISTER:", 9) == 0) {
                    // Extract username from "REGISTER:username\n"
                    char *username = (char*)buffer + 9;
                    // Remove newline if present
                    char *newline = strchr(username, '\n');
                    if (newline) *newline = '\0';
                    
                    strncpy(srv->clients[i].user_id, username, sizeof(srv->clients[i].user_id) - 1);
                    srv->clients[i].user_id[sizeof(srv->clients[i].user_id) - 1] = '\0';
                    log_info("Registered client: %s", srv->clients[i].user_id);
                    continue;
                }
                
                // Process handshake or message
                if (!srv->clients[i].handshake_complete) {
                    // Handle handshake MSG1 from client
                    int result = session_process_handshake_msg(&srv->clients[i], 
                                                               (const uint8_t*)buffer, n, 1);
                    if (result == 1) {
                        // Create and send MSG2
                        unsigned char msg2[512];
                        size_t msg2_len;
                        if (handshake_create_msg2(&srv->clients[i].handshake, 
                                                 msg2, &msg2_len, sizeof(msg2)) == 0) {
                            if (handshake_derive_server_keys(&srv->clients[i].handshake) == 0) {
                                send(srv->clients[i].fd, (const char*)msg2, (int)msg2_len, 0);
                                srv->clients[i].handshake_complete = 1;
                                srv->clients[i].session = &srv->clients[i].handshake.session;
                                srv->clients[i].authenticated = 1;
                                log_info("Handshake complete with client");
                            }
                        }
                    } else if (result < 0) {
                        log_error("Handshake failed");
                        session_cleanup(&srv->clients[i]);
                        close(srv->clients[i].fd);
                        
                        // Remove from list
                        for (size_t j = i; j < srv->client_count - 1; j++) {
                            srv->clients[j] = srv->clients[j + 1];
                        }
                        srv->client_count--;
                        i--;
                    }
                } else {
                    // Relay encrypted message
                    message_envelope_t env;
                    if (message_json_to_envelope((const char*)buffer, &env) == 0) {
                        // Set user_id from first message if not set
                        if (srv->clients[i].user_id[0] == '\0') {
                            strncpy(srv->clients[i].user_id, env.from, sizeof(srv->clients[i].user_id) - 1);
                            srv->clients[i].user_id[sizeof(srv->clients[i].user_id) - 1] = '\0';
                            log_info("Registered client: %s", srv->clients[i].user_id);
                        }
                        
                        log_info("Routing message from %s to %s", env.from, env.to);
                        // Route to recipient by user_id (name)
                        int routed = 0;
                        for (size_t j = 0; j < srv->client_count; j++) {
                            if (j != i && srv->clients[j].authenticated && 
                                strcmp(srv->clients[j].user_id, env.to) == 0) {
                                send(srv->clients[j].fd, buffer, (int)n, 0);
                                routed = 1;
                                log_debug("Message routed successfully to %s", env.to);
                                break;
                            }
                        }
                        if (!routed) {
                            log_warn("Recipient %s not found or offline, message dropped", env.to);
                        }
                        message_envelope_free(&env);
                    } else {
                        log_warn("Failed to parse message envelope");
                    }
                }
            }
        }
    }

    return 0;
}

int server_broadcast(server_t *srv, const char *from, const uint8_t *data, size_t data_len) {
    // Broadcast encrypted message to all connected clients (except sender)
    for (size_t i = 0; i < srv->client_count; i++) {
        if (srv->clients[i].authenticated && strcmp(srv->clients[i].user_id, from) != 0) {
            send(srv->clients[i].fd, (const char*)data, (int)data_len, 0);
        }
    }
    return 0;
}

void server_cleanup(server_t *srv) {
    srv->running = 0;
    if (srv->listen_fd >= 0) {
        close(srv->listen_fd);
    }
    for (size_t i = 0; i < srv->client_count; i++) {
        session_cleanup(&srv->clients[i]);
        if (srv->clients[i].fd >= 0) {
            close(srv->clients[i].fd);
        }
    }
    free(srv->clients);
    keys_zero_identity(&srv->server_keys);
    #ifdef _WIN32
    WSACleanup();
    #endif
}

int server_send_to_client(server_t *srv, const char *to, const uint8_t *data, size_t data_len) {
    for (size_t i = 0; i < srv->client_count; i++) {
        if (srv->clients[i].authenticated && strcmp(srv->clients[i].user_id, to) == 0) {
            return send(srv->clients[i].fd, (const char*)data, (int)data_len, 0) >= 0 ? 0 : -1;
        }
    }
    log_warn("Client not found: %s", to);
    return -1;
}

