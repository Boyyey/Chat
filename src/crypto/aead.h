#ifndef AEAD_H
#define AEAD_H

#include <sodium.h>
#include <stddef.h>

#define AEAD_KEY_SIZE crypto_aead_chacha20poly1305_ietf_KEYBYTES
#define AEAD_NONCE_SIZE crypto_aead_chacha20poly1305_ietf_NPUBBYTES
#define AEAD_TAG_SIZE crypto_aead_chacha20poly1305_ietf_ABYTES

int aead_encrypt(unsigned char *ciphertext, size_t *ciphertext_len,
                 const unsigned char *plaintext, size_t plaintext_len,
                 const unsigned char *key,
                 const unsigned char *nonce,
                 const unsigned char *aad, size_t aad_len);

int aead_decrypt(unsigned char *plaintext, size_t *plaintext_len,
                 const unsigned char *ciphertext, size_t ciphertext_len,
                 const unsigned char *key,
                 const unsigned char *nonce,
                 const unsigned char *aad, size_t aad_len);

void aead_generate_nonce(unsigned char *nonce);
void aead_derive_key(unsigned char *key, const unsigned char *shared_secret, 
                     size_t shared_secret_len, const unsigned char *salt, 
                     const char *info);

#endif // AEAD_H

