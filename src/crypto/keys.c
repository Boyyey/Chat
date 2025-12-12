#include "keys.h"
#include "../util/logging.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int keys_generate_identity(identity_keypair_t *kp) {
    if (sodium_init() < 0) {
        log_error("Failed to initialize libsodium");
        return -1;
    }
    
    crypto_sign_keypair(kp->public_key, kp->secret_key);
    log_info("Generated identity keypair");
    return 0;
}

int keys_save_identity(const identity_keypair_t *kp, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        log_error("Failed to open key file: %s", path);
        return -1;
    }

    // Simple save - in production, encrypt with user password
    size_t written = fwrite(kp->public_key, 1, ID_KEY_SIZE, f);
    written += fwrite(kp->secret_key, 1, ID_SECRET_SIZE, f);

    fclose(f);

    if (written != ID_KEY_SIZE + ID_SECRET_SIZE) {
        log_error("Failed to write all key data");
        return -1;
    }

    // Set permissions to 600 (owner read/write only)
    #ifdef _WIN32
    // Windows: use chmod if available or SetFileSecurity
    #else
    chmod(path, 0600);
    #endif

    log_info("Saved identity keypair to %s", path);
    return 0;
}

int keys_load_identity(identity_keypair_t *kp, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        log_error("Failed to open key file: %s", path);
        return -1;
    }

    size_t read_pub = fread(kp->public_key, 1, ID_KEY_SIZE, f);
    size_t read_sec = fread(kp->secret_key, 1, ID_SECRET_SIZE, f);

    fclose(f);

    if (read_pub != ID_KEY_SIZE || read_sec != ID_SECRET_SIZE) {
        log_error("Failed to read key data");
        return -1;
    }

    log_info("Loaded identity keypair from %s", path);
    return 0;
}

void keys_zero_identity(identity_keypair_t *kp) {
    sodium_memzero(kp->public_key, ID_KEY_SIZE);
    sodium_memzero(kp->secret_key, ID_SECRET_SIZE);
}

int keys_generate_ephemeral(ephemeral_keypair_t *kp) {
    if (sodium_init() < 0) {
        log_error("Failed to initialize libsodium");
        return -1;
    }

    crypto_kx_keypair(kp->public_key, kp->secret_key);
    return 0;
}

void keys_zero_ephemeral(ephemeral_keypair_t *kp) {
    sodium_memzero(kp->public_key, EPH_KEY_SIZE);
    sodium_memzero(kp->secret_key, EPH_SECRET_SIZE);
}

int keys_ed25519_to_x25519(unsigned char *x25519_pk, unsigned char *x25519_sk,
                           const unsigned char *ed25519_pk, const unsigned char *ed25519_sk) {
    if (crypto_sign_ed25519_pk_to_curve25519(x25519_pk, ed25519_pk) != 0) {
        return -1;
    }
    if (crypto_sign_ed25519_sk_to_curve25519(x25519_sk, ed25519_sk) != 0) {
        return -1;
    }
    return 0;
}

void keys_hex_encode(const unsigned char *bin, size_t bin_len, char *hex, size_t hex_len) {
    if (hex_len < bin_len * 2 + 1) return;
    
    for (size_t i = 0; i < bin_len; i++) {
        sprintf(hex + i * 2, "%02x", bin[i]);
    }
    hex[bin_len * 2] = '\0';
}

int keys_hex_decode(const char *hex, size_t hex_len, unsigned char *bin, size_t bin_len) {
    if (hex_len % 2 != 0 || bin_len < hex_len / 2) {
        return -1;
    }

    for (size_t i = 0; i < hex_len / 2; i++) {
        if (sscanf(hex + i * 2, "%2hhx", &bin[i]) != 1) {
            return -1;
        }
    }
    return 0;
}

