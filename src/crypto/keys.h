#ifndef KEYS_H
#define KEYS_H

#include <sodium.h>
#include <stddef.h>

#define ID_KEY_SIZE crypto_sign_PUBLICKEYBYTES
#define ID_SECRET_SIZE crypto_sign_SECRETKEYBYTES
#define EPH_KEY_SIZE crypto_kx_PUBLICKEYBYTES
#define EPH_SECRET_SIZE crypto_kx_SECRETKEYBYTES

typedef struct {
    unsigned char public_key[ID_KEY_SIZE];
    unsigned char secret_key[ID_SECRET_SIZE];
} identity_keypair_t;

typedef struct {
    unsigned char public_key[EPH_KEY_SIZE];
    unsigned char secret_key[EPH_SECRET_SIZE];
} ephemeral_keypair_t;

// Identity keys (Ed25519)
int keys_generate_identity(identity_keypair_t *kp);
int keys_save_identity(const identity_keypair_t *kp, const char *path);
int keys_load_identity(identity_keypair_t *kp, const char *path);
void keys_zero_identity(identity_keypair_t *kp);

// Ephemeral keys (X25519)
int keys_generate_ephemeral(ephemeral_keypair_t *kp);
void keys_zero_ephemeral(ephemeral_keypair_t *kp);

// Key conversion (Ed25519 -> X25519 for hybrid handshake)
int keys_ed25519_to_x25519(unsigned char *x25519_pk, unsigned char *x25519_sk,
                           const unsigned char *ed25519_pk, const unsigned char *ed25519_sk);

// Hex encoding/decoding
void keys_hex_encode(const unsigned char *bin, size_t bin_len, char *hex, size_t hex_len);
int keys_hex_decode(const char *hex, size_t hex_len, unsigned char *bin, size_t bin_len);

#endif // KEYS_H

