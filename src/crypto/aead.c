#include "aead.h"
#include "../util/logging.h"
#include <string.h>

int aead_encrypt(unsigned char *ciphertext, size_t *ciphertext_len,
                 const unsigned char *plaintext, size_t plaintext_len,
                 const unsigned char *key,
                 const unsigned char *nonce,
                 const unsigned char *aad, size_t aad_len) {
    unsigned long long clen;
    
    if (crypto_aead_chacha20poly1305_ietf_encrypt(
            ciphertext, &clen,
            plaintext, plaintext_len,
            aad, aad_len,
            NULL, // No secret nonce (we use public nonce)
            nonce,
            key) != 0) {
        log_error("AEAD encryption failed");
        return -1;
    }

    *ciphertext_len = (size_t)clen;
    return 0;
}

int aead_decrypt(unsigned char *plaintext, size_t *plaintext_len,
                 const unsigned char *ciphertext, size_t ciphertext_len,
                 const unsigned char *key,
                 const unsigned char *nonce,
                 const unsigned char *aad, size_t aad_len) {
    unsigned long long plen;

    if (crypto_aead_chacha20poly1305_ietf_decrypt(
            plaintext, &plen,
            NULL, // No secret nonce
            ciphertext, ciphertext_len,
            aad, aad_len,
            nonce,
            key) != 0) {
        log_error("AEAD decryption failed - invalid ciphertext or key");
        return -1;
    }

    *plaintext_len = (size_t)plen;
    return 0;
}

void aead_generate_nonce(unsigned char *nonce) {
    randombytes_buf(nonce, AEAD_NONCE_SIZE);
}

void aead_derive_key(unsigned char *key, const unsigned char *shared_secret, 
                     size_t shared_secret_len, const unsigned char *salt, 
                     const char *info) {
    // Use HKDF (via crypto_kdf_derive_from_key or manual HKDF)
    // For simplicity, use crypto_generichash as KDF
    unsigned char hash[crypto_generichash_BYTES_MAX];
    crypto_generichash_state state;

    crypto_generichash_init(&state, salt, salt ? crypto_generichash_KEYBYTES : 0, AEAD_KEY_SIZE);
    crypto_generichash_update(&state, shared_secret, shared_secret_len);
    if (info) {
        crypto_generichash_update(&state, (const unsigned char*)info, strlen(info));
    }
    crypto_generichash_final(&state, hash, AEAD_KEY_SIZE);
    
    memcpy(key, hash, AEAD_KEY_SIZE);
    sodium_memzero(hash, sizeof(hash));
}

