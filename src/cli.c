#include "cli.h"
#include "net/client_state.h"
#include "net/message.h"
#include "net/peer_session.h"
#include "util/logging.h"
#include "crypto/keys.h"
#include "storage/ks.h"
#include "storage/contacts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#define SOCKET int  // For compatibility
#else
#include <sys/select.h>
#include <unistd.h>
#define SOCKET int
#endif

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

int cli_init(cli_t *cli, const char *name) {
    cli->running = 1;
    cli->connected = 0;
    cli->client_state = NULL;
    
    if (name) {
        size_t len = strlen(name) + 10;
        cli->prompt = malloc(len);
        snprintf(cli->prompt, len, "%s> ", name);
        
        // Initialize client state
        cli->client_state = malloc(sizeof(client_state_t));
        if (!cli->client_state) {
            return -1;
        }
        if (client_state_init(cli->client_state, name) != 0) {
            free(cli->client_state);
            cli->client_state = NULL;
            return -1;
        }
    } else {
        cli->prompt = strdup("lament> ");
    }
    return 0;
}

void cli_print_help(void) {
    printf("\nLament E2EE Chat - Commands:\n");
    printf("  /help              - Show this help\n");
    printf("  /gen-keys          - Generate identity keys\n");
    printf("  /show-pubkey       - Display your public key\n");
    printf("  /connect <host:port> - Connect to server\n");
    printf("  /add contact <name> <pubkey> - Add a contact\n");
    printf("  /msg <name> <text> - Send encrypted message\n");
    printf("  /contacts          - List contacts\n");
    printf("  /quit              - Exit\n\n");
}

int cli_process_command(cli_t *cli, const char *line) {
    if (!line || strlen(line) == 0) return 0;

    char cmd[256];
    sscanf(line, "%255s", cmd);

    if (strcmp(cmd, "/help") == 0 || strcmp(cmd, "/h") == 0) {
        cli_print_help();
        return 0;
    }

    if (strcmp(cmd, "/quit") == 0 || strcmp(cmd, "/exit") == 0 || strcmp(cmd, "/q") == 0) {
        cli->running = 0;
        printf("Goodbye!\n");
        return 0;
    }

    if (strcmp(cmd, "/gen-keys") == 0) {
        identity_keypair_t kp;
        if (keys_generate_identity(&kp) != 0) {
            printf("Failed to generate keys\n");
            return -1;
        }

        const char *key_path = ks_get_key_path();
        if (keys_save_identity(&kp, key_path) != 0) {
            printf("Failed to save keys\n");
            keys_zero_identity(&kp);
            return -1;
        }

        char hex[65];
        keys_hex_encode(kp.public_key, ID_KEY_SIZE, hex, sizeof(hex));
        printf("Keys generated and saved to %s\n", key_path);
        printf("Your public key: %s\n", hex);

        keys_zero_identity(&kp);
        return 0;
    }

    if (strcmp(cmd, "/show-pubkey") == 0) {
        if (!ks_key_exists()) {
            printf("No keys found. Run /gen-keys first.\n");
            return -1;
        }

        unsigned char pubkey[ID_KEY_SIZE];
        if (ks_load_public_key(pubkey, sizeof(pubkey)) != 0) {
            printf("Failed to load public key\n");
            return -1;
        }

        char hex[65];
        keys_hex_encode(pubkey, ID_KEY_SIZE, hex, sizeof(hex));
        printf("Your public key: %s\n", hex);
        return 0;
    }

    if (strcmp(cmd, "/connect") == 0) {
        if (!cli->client_state) {
            printf("Error: Client state not initialized\n");
            return -1;
        }
        
        char host_port[256];
        if (sscanf(line, "%*s %255s", host_port) != 1) {
            printf("Usage: /connect <host:port>\n");
            return -1;
        }
        
        // Parse host:port
        char *colon = strchr(host_port, ':');
        if (!colon) {
            printf("Invalid format. Use host:port (e.g., localhost:9000)\n");
            return -1;
        }
        *colon = '\0';
        uint16_t port = (uint16_t)atoi(colon + 1);
        
        printf("Connecting to %s:%d...\n", host_port, port);
        
        if (client_state_connect(cli->client_state, host_port, port) != 0) {
            printf("Failed to connect to server\n");
            return -1;
        }
        
        printf("Connected! Performing handshake...\n");
        
        if (client_state_perform_handshake(cli->client_state) != 0) {
            printf("Handshake failed\n");
            client_state_cleanup(cli->client_state);
            return -1;
        }
        
        cli->connected = 1;
        printf("Handshake complete! Ready to send encrypted messages.\n");
        return 0;
    }

    if (strcmp(cmd, "/add") == 0) {
        char subcmd[64];
        char name[64];
        char pubkey[128];
        
        if (sscanf(line, "%*s %63s %63s %127s", subcmd, name, pubkey) != 3 ||
            strcmp(subcmd, "contact") != 0) {
            printf("Usage: /add contact <name> <pubkey_hex>\n");
            printf("Example: /add contact Alice a1b2c3d4...\n");
            return -1;
        }
        
        if (contacts_add(name, pubkey) == 0) {
            printf("Contact %s added successfully\n", name);
        } else {
            printf("Failed to add contact\n");
            return -1;
        }
        return 0;
    }

    if (strcmp(cmd, "/contacts") == 0) {
        contact_list_t list;
        if (contacts_list_all(&list) == 0) {
            if (list.count == 0) {
                printf("No contacts yet. Use /add contact to add one.\n");
            } else {
                printf("\nContacts:\n");
                for (size_t i = 0; i < list.count; i++) {
                    printf("  %s: %s\n", list.contacts[i].name, list.contacts[i].pubkey_hex);
                }
            }
        } else {
            printf("Failed to list contacts\n");
        }
        return 0;
    }

    if (strcmp(cmd, "/msg") == 0) {
        if (!cli->connected || !cli->client_state) {
            printf("Not connected. Use /connect first.\n");
            return -1;
        }
        
        char to[64];
        char text[2048];
        if (sscanf(line, "%*s %63s %2047[^\n]", to, text) != 2) {
            printf("Usage: /msg <recipient> <message>\n");
            return -1;
        }
        
        if (client_state_send_encrypted(cli->client_state, to, (const uint8_t*)text, strlen(text)) != 0) {
            printf("Failed to send message\n");
            return -1;
        }
        
        printf("Message sent to %s\n", to);
        return 0;
    }

    printf("Unknown command: %s\nType /help for available commands\n", cmd);
    return -1;
}

int cli_run(cli_t *cli) {
    char line[1024];
    
    printf("\n=== Lament E2EE Chat ===\n");
    cli_print_help();

    while (cli->running) {
        printf("%s", cli->prompt);
        fflush(stdout);

        // Blocking read from stdin (simpler and more reliable)
        if (!fgets(line, sizeof(line), stdin)) {
            break;
        }

        // Remove newline
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
        }

        cli_process_command(cli, line);
        
        // After processing command, check for incoming messages (non-blocking)
        if (cli->connected && cli->client_state && cli->client_state->net_client.fd >= 0) {
            uint8_t recv_buffer[8192];
            size_t received;
            
            // Try to receive message (non-blocking check)
            fd_set readfds;
            struct timeval timeout;
            FD_ZERO(&readfds);
            FD_SET((SOCKET)cli->client_state->net_client.fd, &readfds);
            timeout.tv_sec = 0;
            timeout.tv_usec = 0;  // Non-blocking
            
            #ifdef _WIN32
            if (select(0, &readfds, NULL, NULL, &timeout) > 0) {
            #else
            if (select(cli->client_state->net_client.fd + 1, &readfds, NULL, NULL, &timeout) > 0) {
            #endif
                if (client_state_receive_message(cli->client_state, recv_buffer, sizeof(recv_buffer) - 1, &received) == 0) {
                    recv_buffer[received] = '\0';
                    
                    // Try to parse as message envelope
                    message_envelope_t env;
                    if (message_json_to_envelope((const char*)recv_buffer, &env) == 0) {
                        // Decrypt message - look up sender's public key from contacts
                        uint8_t plaintext[2048];
                        size_t plaintext_len;
                        
                        unsigned char sender_pubkey[ID_KEY_SIZE];
                        int has_contact_key = 0;
                        
                        // Try to get sender's public key from contacts
                        if (contacts_get_pubkey(env.from, sender_pubkey, sizeof(sender_pubkey)) == 0) {
                            has_contact_key = 1;
                            log_debug("Found sender %s in contacts", env.from);
                        } else {
                            log_warn("Sender %s not in contacts - signature verification will fail", env.from);
                            log_warn("Add contact with: /add contact %s <their_public_key>", env.from);
                            // Still try to decrypt (might work if it's from server or key is wrong)
                            // Use a dummy key - verification will fail but we'll see the error
                            memset(sender_pubkey, 0, ID_KEY_SIZE);
                        }
                        
                        // Get or create peer session for client-to-client decryption
                        peer_session_t *peer_sess = NULL;
                        if (has_contact_key) {
                            peer_sess = client_state_get_peer_session(cli->client_state, env.from, sender_pubkey);
                            if (peer_sess) {
                                log_debug("Using client-to-client session key for decryption from %s", env.from);
                            }
                        }
                        
                        // Use peer session key if available, otherwise try server session key
                        const uint8_t *decryption_key = peer_sess ? peer_sess->session_key : 
                                                        (cli->client_state->session.session ? 
                                                         cli->client_state->session.session->rx_key : NULL);
                        
                        if (!decryption_key) {
                            log_error("No session key available for decryption");
                            printf("\n[%s]: <Cannot decrypt - no session key>\n", env.from);
                            printf("%s", cli->prompt);
                            fflush(stdout);
                            message_envelope_free(&env);
                            continue;
                        }
                        
                        int decrypt_result = message_decrypt(&env, plaintext, &plaintext_len, sizeof(plaintext),
                                           decryption_key,
                                           has_contact_key ? sender_pubkey : NULL);
                        
                        if (decrypt_result == 0) {
                            plaintext[plaintext_len] = '\0';
                            printf("\n[%s]: %s\n", env.from, (char*)plaintext);
                            printf("%s", cli->prompt);  // Re-print prompt
                            fflush(stdout);
                        } else {
                            if (!has_contact_key) {
                                printf("\n[%s]: <Message received but cannot decrypt - add contact first>\n", env.from);
                                printf("Add contact with: /add contact %s <their_public_key>\n", env.from);
                            } else {
                                log_error("Failed to decrypt received message from %s (session key mismatch?)", env.from);
                            }
                            printf("%s", cli->prompt);
                            fflush(stdout);
                        }
                        
                        message_envelope_free(&env);
                    } else {
                        // Might be a handshake message or other protocol message
                        log_debug("Received non-message data");
                    }
                }
            }
        }
    }

    return 0;
}

void cli_cleanup(cli_t *cli) {
    if (cli->client_state) {
        client_state_cleanup(cli->client_state);
        free(cli->client_state);
        cli->client_state = NULL;
    }
    free(cli->prompt);
}

