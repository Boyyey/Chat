#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sodium.h>
#include "cli.h"
#include "crypto/keys.h"
#include "storage/ks.h"
#include "storage/contacts.h"
#include "util/logging.h"

int main(int argc, char *argv[]) {
    if (sodium_init() < 0) {
        fprintf(stderr, "Failed to initialize libsodium\n");
        return 1;
    }

    log_set_level(LOG_INFO);
    log_info("Starting Lament E2EE Chat Client");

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

    // Parse command line arguments
    const char *name = NULL;
    const char *server = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            name = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--server") == 0 && i + 1 < argc) {
            server = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "gen-keys") == 0) {
            // Quick key generation
            identity_keypair_t kp;
            if (keys_generate_identity(&kp) != 0) {
                fprintf(stderr, "Failed to generate keys\n");
                return 1;
            }

            const char *key_path = ks_get_key_path();
            if (keys_save_identity(&kp, key_path) != 0) {
                fprintf(stderr, "Failed to save keys\n");
                keys_zero_identity(&kp);
                return 1;
            }

            char hex[65];
            keys_hex_encode(kp.public_key, ID_KEY_SIZE, hex, sizeof(hex));
            printf("Keys generated and saved to %s\n", key_path);
            printf("Your public key: %s\n", hex);

            keys_zero_identity(&kp);
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [OPTIONS] [COMMAND]\n", argv[0]);
            printf("Commands:\n");
            printf("  gen-keys              Generate identity keys\n");
            printf("Options:\n");
            printf("  --name NAME           Your name\n");
            printf("  --server HOST:PORT    Connect to server\n");
            return 0;
        }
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

    // Initialize CLI
    cli_t cli;
    if (cli_init(&cli, name) != 0) {
        log_error("Failed to initialize CLI");
        return 1;
    }

    // If server provided, connect
    if (server) {
        printf("Connecting to server: %s\n", server);
        // TODO: Implement connection logic
        printf("(Connection logic will be implemented)\n");
    }

    // Run CLI
    cli_run(&cli);

    cli_cleanup(&cli);
    log_info("Client stopped");
    return 0;
}

