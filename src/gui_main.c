#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sodium.h>
#include <signal.h>
#include "gui_api.h"
#include "net/http_server.h"
#include "net/client_state.h"
#include "net/message.h"
#include "crypto/keys.h"
#include "storage/ks.h"
#include "storage/contacts.h"
#include "util/logging.h"
#include "util/base64.h"

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <io.h>
#include <sys/stat.h>
#define stat _stat
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#else
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>
#endif

static http_server_t *g_http_server = NULL;
static client_state_t *g_client_state = NULL;
static gui_api_context_t *g_gui_ctx = NULL;
static int g_running = 1;

#ifdef _WIN32
static DWORD WINAPI message_receiver_thread(LPVOID param) {
#else
static void* message_receiver_thread(void *param) {
#endif
    client_state_t *state = (client_state_t*)param;
    
    while (g_running) {
        // Wait for connection and handshake before trying to receive messages
        if (!state || !state->handshake_complete || !state->net_client.connected || state->net_client.fd < 0) {
#ifdef _WIN32
            Sleep(500);
#else
            usleep(500000);  // 500ms
#endif
            continue;
        }
        
        // Use select to check if data is available (non-blocking)
        fd_set readfds;
        struct timeval timeout;
        FD_ZERO(&readfds);
        FD_SET((unsigned int)state->net_client.fd, &readfds);
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;  // 100ms
        
#ifdef _WIN32
        int activity = select(0, &readfds, NULL, NULL, &timeout);
#else
        int activity = select(state->net_client.fd + 1, &readfds, NULL, NULL, &timeout);
#endif
        
        if (activity <= 0) {
#ifdef _WIN32
            Sleep(100);
#else
            usleep(100000);  // 100ms
#endif
            continue;
        }
        
        uint8_t buffer[8192];
        size_t received;
        
        if (client_state_receive_message(state, buffer, sizeof(buffer) - 1, &received) == 0 && received > 0) {
            buffer[received] = '\0';
            
            message_envelope_t env;
            if (message_json_to_envelope((const char*)buffer, &env) == 0) {
                // Try to decrypt message
                uint8_t plaintext[2048];
                size_t plaintext_len;
                
                unsigned char sender_pubkey[ID_KEY_SIZE];
                int has_contact_key = 0;
                
                if (contacts_get_pubkey(env.from, sender_pubkey, sizeof(sender_pubkey)) == 0) {
                    has_contact_key = 1;
                }
                
                peer_session_t *peer_sess = NULL;
                if (has_contact_key) {
                    peer_sess = client_state_get_peer_session(state, env.from, sender_pubkey);
                }
                
                const uint8_t *decryption_key = peer_sess ? peer_sess->session_key : 
                    (state->session.session ? state->session.session->rx_key : NULL);
                
                if (decryption_key) {
                    int decrypt_result = message_decrypt(&env, plaintext, &plaintext_len, sizeof(plaintext),
                                                        decryption_key,
                                                        has_contact_key ? sender_pubkey : NULL);
                    
                    if (decrypt_result == 0) {
                        plaintext[plaintext_len] = '\0';
                        
                        // Store message for GUI
                        if (g_gui_ctx) {
                            gui_api_store_message(g_gui_ctx, env.from, (const char*)plaintext);
                        }
                        
                        log_info("Received message from %s: %s", env.from, (char*)plaintext);
                    }
                }
                
                message_envelope_free(&env);
            }
        }
        
#ifdef _WIN32
        Sleep(100);
#else
        usleep(100000);  // 100ms
#endif
    }
    
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

void signal_handler(int sig) {
    (void)sig;
    g_running = 0;
    log_info("Shutting down GUI client...");
    if (g_http_server) {
        http_server_stop(g_http_server);
    }
}

int main(int argc, char *argv[]) {
    if (sodium_init() < 0) {
        fprintf(stderr, "Failed to initialize libsodium\n");
        return 1;
    }

    log_set_level(LOG_DEBUG);  // Enable debug logging to see what's happening
    log_info("Starting Lament E2EE Chat GUI Client");

    // Parse arguments
    uint16_t http_port = 8080;
    const char *user_name = "User";
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            http_port = (uint16_t)atoi(argv[i + 1]);
            i++;
        } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            user_name = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [--port PORT] [--name NAME]\n", argv[0]);
            printf("  --port PORT    HTTP server port (default: 8080)\n");
            printf("  --name NAME    Your name (default: User)\n");
            return 0;
        }
    }

    // Initialize key storage
    if (ks_init(NULL) != 0) {
        log_error("Failed to initialize key storage");
        return 1;
    }
    
    // Initialize contacts
    if (contacts_init() != 0) {
        log_error("Failed to initialize contacts");
        return 1;
    }

    // Check if keys exist
    if (!ks_key_exists()) {
        printf("No identity keys found. Generating new keys...\n");
        identity_keypair_t kp;
        if (keys_generate_identity(&kp) != 0) {
            log_error("Failed to generate keys");
            return 1;
        }

        const char *key_path = ks_get_key_path();
        if (keys_save_identity(&kp, key_path) != 0) {
            log_error("Failed to save keys");
            keys_zero_identity(&kp);
            return 1;
        }

        char hex[65];
        keys_hex_encode(kp.public_key, ID_KEY_SIZE, hex, sizeof(hex));
        printf("Keys generated: %s\n", hex);
        keys_zero_identity(&kp);
    }

    // Initialize client state
    g_client_state = malloc(sizeof(client_state_t));
    if (!g_client_state) {
        log_error("Failed to allocate client state");
        return 1;
    }
    
    if (client_state_init(g_client_state, user_name) != 0) {
        log_error("Failed to initialize client state");
        free(g_client_state);
        return 1;
    }

    // Initialize GUI context
    g_gui_ctx = calloc(1, sizeof(gui_api_context_t));
    if (!g_gui_ctx) {
        log_error("Failed to allocate GUI context");
        client_state_cleanup(g_client_state);
        free(g_client_state);
        return 1;
    }
    g_gui_ctx->client_state = g_client_state;

    // Initialize HTTP server
    char gui_dir[512];
    // Use relative path - GUI should be in gui/ directory relative to executable
    strcpy(gui_dir, "./gui");
    
    // Try to find GUI directory (might be in parent if running from bin/)
#ifdef _WIN32
    struct _stat st;
    if (_stat(gui_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
#else
    struct stat st;
    if (stat(gui_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
#endif
        // Try parent directory
        strcpy(gui_dir, "../gui");
    }

    if (http_server_init(&g_http_server, http_port, gui_dir) != 0) {
        log_error("Failed to initialize HTTP server");
        free(g_gui_ctx);
        client_state_cleanup(g_client_state);
        free(g_client_state);
        return 1;
    }

    // Set API handler
    http_server_set_api_handler(g_http_server, gui_api_handle_request, g_gui_ctx);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
#ifdef _WIN32
    signal(SIGBREAK, signal_handler);
#endif

    // Start message receiver thread
#ifdef _WIN32
    HANDLE thread = NULL;
    thread = CreateThread(NULL, 0, message_receiver_thread, g_client_state, 0, NULL);
    if (!thread) {
        log_error("Failed to create receiver thread");
    }
#else
    pthread_t thread;
    if (pthread_create(&thread, NULL, message_receiver_thread, g_client_state) != 0) {
        log_error("Failed to create receiver thread");
        thread = (pthread_t)0;
    } else {
        pthread_detach(thread);
    }
#endif

    printf("\n========================================\n");
    printf("  Lament E2EE Chat GUI\n");
    printf("  Open your browser and go to:\n");
    printf("  http://localhost:%d\n", http_port);
    printf("========================================\n\n");

    // Run HTTP server (blocking)
    http_server_run(g_http_server);

    // Cleanup
    g_running = 0;
    
#ifdef _WIN32
    if (thread) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
#else
    pthread_join(thread, NULL);
#endif

    http_server_cleanup(g_http_server);
    free(g_gui_ctx);
    client_state_cleanup(g_client_state);
    free(g_client_state);
    
    log_info("GUI client stopped");
    return 0;
}

