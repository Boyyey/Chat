#include "peer_session.h"
#include "../util/logging.h"
#include "../crypto/keys.h"
#include "../crypto/aead.h"
#include <sodium.h>
#include <string.h>

int peer_session_init(peer_session_t *sess, 
                     const identity_keypair_t *our_keys,
                     const unsigned char *peer_id_pub) {
    memset(sess, 0, sizeof(peer_session_t));
    
    // Convert Ed25519 identity keys to X25519 for key exchange
    unsigned char our_x25519_sk[EPH_KEY_SIZE];
    unsigned char peer_x25519_pk[EPH_KEY_SIZE];
    
    // Convert peer's public key (Ed25519 -> X25519)
    if (crypto_sign_ed25519_pk_to_curve25519(peer_x25519_pk, peer_id_pub) != 0) {
        log_error("Failed to convert peer public key to X25519");
        return -1;
    }
    
    // Convert our secret key (Ed25519 -> X25519)
    if (crypto_sign_ed25519_sk_to_curve25519(our_x25519_sk, our_keys->secret_key) != 0) {
        log_error("Failed to convert our secret key to X25519");
        return -1;
    }
    
    // Compute shared secret: X25519(our_sk, peer_pk)
    unsigned char shared_secret[EPH_KEY_SIZE];
    if (crypto_scalarmult(shared_secret, our_x25519_sk, peer_x25519_pk) != 0) {
        log_error("Failed to compute shared secret with peer");
        sodium_memzero(our_x25519_sk, sizeof(our_x25519_sk));
        return -1;
    }
    
    // Derive session key using HKDF
    unsigned char salt[32] = {0};
    aead_derive_key(sess->session_key, shared_secret, sizeof(shared_secret), salt, "peer_session");
    
    // Initialize nonce
    randombytes_buf(sess->nonce, AEAD_NONCE_SIZE);
    sess->nonce_counter = 0;
    sess->initialized = 1;
    
    sodium_memzero(shared_secret, sizeof(shared_secret));
    sodium_memzero(our_x25519_sk, sizeof(our_x25519_sk));
    
    log_debug("Peer session key derived");
    return 0;
}

void peer_session_cleanup(peer_session_t *sess) {
    sodium_memzero(sess, sizeof(peer_session_t));
}

