#include "handshake.h"
#include "sig.h"
#include "../util/logging.h"
#include <string.h>
#include <sodium.h>

// Simplified Noise-XX-like handshake
// MSG1: A_ID_pub | A_EK_pub | sig
// MSG2: B_ID_pub | B_EK_pub | sig
// Then derive session keys from shared secret

int handshake_init(handshake_state_t *state, const identity_keypair_t *id_keys) {
    memset(state, 0, sizeof(handshake_state_t));
    
    memcpy(&state->id_keys, id_keys, sizeof(identity_keypair_t));
    
    if (keys_generate_ephemeral(&state->eph_keys) != 0) {
        return -1;
    }
    
    state->initialized = 1;
    state->peer_eph_received = 0;
    return 0;
}

int handshake_create_msg1(handshake_state_t *state, 
                         unsigned char *msg, size_t *msg_len,
                         size_t max_len) {
    if (!state->initialized) {
        log_error("Handshake not initialized");
        return -1;
    }

    size_t offset = 0;
    
    // A_ID_pub (32 bytes)
    if (offset + ID_KEY_SIZE > max_len) return -1;
    memcpy(msg + offset, state->id_keys.public_key, ID_KEY_SIZE);
    offset += ID_KEY_SIZE;
    
    // A_EK_pub (32 bytes)
    if (offset + EPH_KEY_SIZE > max_len) return -1;
    memcpy(msg + offset, state->eph_keys.public_key, EPH_KEY_SIZE);
    offset += EPH_KEY_SIZE;
    
    // Sign: ID_pub || EK_pub
    unsigned char sig[SIG_SIZE];
    size_t sig_len;
    if (sig_sign(sig, &sig_len, msg, offset, state->id_keys.secret_key) != 0) {
        return -1;
    }
    
    if (offset + sig_len > max_len) return -1;
    memcpy(msg + offset, sig, sig_len);
    offset += sig_len;
    
    *msg_len = offset;
    log_debug("Created handshake message 1 (%zu bytes)", *msg_len);
    return 0;
}

int handshake_process_msg1(handshake_state_t *state,
                           const unsigned char *peer_id_pub,
                           const unsigned char *msg, size_t msg_len) {
    if (msg_len < ID_KEY_SIZE + EPH_KEY_SIZE + SIG_SIZE) {
        log_error("Handshake message 1 too short");
        return -1;
    }

    size_t offset = 0;
    
    // Verify peer ID matches (if provided)
    if (peer_id_pub && memcmp(msg + offset, peer_id_pub, ID_KEY_SIZE) != 0) {
        log_warn("Peer ID mismatch");
    }
    offset += ID_KEY_SIZE;
    
    // Extract peer ephemeral key
    memcpy(state->peer_eph_pub, msg + offset, EPH_KEY_SIZE);
    offset += EPH_KEY_SIZE;
    
    // Verify signature
    size_t signed_len = ID_KEY_SIZE + EPH_KEY_SIZE;
    if (sig_verify(msg + offset, SIG_SIZE, msg, signed_len, msg) != 0) {
        log_error("Handshake message 1 signature invalid");
        return -1;
    }
    
    // Store peer ID and ephemeral key
    memcpy(state->peer_id_pub, msg, ID_KEY_SIZE);
    state->peer_eph_received = 1;
    
    log_debug("Processed handshake message 1");
    return 0;
}

int handshake_create_msg2(handshake_state_t *state,
                         unsigned char *msg, size_t *msg_len,
                         size_t max_len) {
    if (!state->initialized) {
        return -1;
    }

    size_t offset = 0;
    
    // B_ID_pub
    if (offset + ID_KEY_SIZE > max_len) return -1;
    memcpy(msg + offset, state->id_keys.public_key, ID_KEY_SIZE);
    offset += ID_KEY_SIZE;
    
    // B_EK_pub
    if (offset + EPH_KEY_SIZE > max_len) return -1;
    memcpy(msg + offset, state->eph_keys.public_key, EPH_KEY_SIZE);
    offset += EPH_KEY_SIZE;
    
    // Sign
    unsigned char sig[SIG_SIZE];
    size_t sig_len;
    if (sig_sign(sig, &sig_len, msg, offset, state->id_keys.secret_key) != 0) {
        return -1;
    }
    
    if (offset + sig_len > max_len) return -1;
    memcpy(msg + offset, sig, sig_len);
    offset += sig_len;
    
    *msg_len = offset;
    log_debug("Created handshake message 2 (%zu bytes)", *msg_len);
    return 0;
}

int handshake_process_msg2(handshake_state_t *state,
                           const unsigned char *msg, size_t msg_len) {
    if (msg_len < ID_KEY_SIZE + EPH_KEY_SIZE + SIG_SIZE) {
        return -1;
    }

    size_t offset = 0;
    
    memcpy(state->peer_id_pub, msg + offset, ID_KEY_SIZE);
    offset += ID_KEY_SIZE;
    
    memcpy(state->peer_eph_pub, msg + offset, EPH_KEY_SIZE);
    offset += EPH_KEY_SIZE;
    
    // Verify signature
    size_t signed_len = ID_KEY_SIZE + EPH_KEY_SIZE;
    if (sig_verify(msg + offset, SIG_SIZE, msg, signed_len, state->peer_id_pub) != 0) {
        log_error("Handshake message 2 signature invalid");
        return -1;
    }
    
    // Derive shared secret: X25519(our_eph_sk, peer_eph_pub)
    unsigned char shared_secret[EPH_KEY_SIZE];
    if (crypto_scalarmult(shared_secret, state->eph_keys.secret_key, state->peer_eph_pub) != 0) {
        log_error("Failed to compute shared secret");
        return -1;
    }
    
    // Derive session keys using HKDF
    unsigned char salt[32] = {0}; // Use zero salt for simplicity
    aead_derive_key(state->session.tx_key, shared_secret, sizeof(shared_secret), salt, "tx");
    aead_derive_key(state->session.rx_key, shared_secret, sizeof(shared_secret), salt, "rx");
    
    // Initialize nonces
    randombytes_buf(state->session.tx_nonce, AEAD_NONCE_SIZE);
    randombytes_buf(state->session.rx_nonce, AEAD_NONCE_SIZE);
    state->session.tx_nonce_counter = 0;
    state->session.rx_nonce_counter = 0;
    
    sodium_memzero(shared_secret, sizeof(shared_secret));
    state->peer_eph_received = 1;
    
    log_info("Handshake complete, session keys derived");
    return 0;
}

int handshake_derive_server_keys(handshake_state_t *state) {
    if (!state->initialized || !state->peer_eph_received) {
        log_error("Cannot derive keys: handshake not ready");
        return -1;
    }

    // Derive shared secret: X25519(our_eph_sk, peer_eph_pub)
    unsigned char shared_secret[EPH_KEY_SIZE];
    if (crypto_scalarmult(shared_secret, state->eph_keys.secret_key, state->peer_eph_pub) != 0) {
        log_error("Failed to compute shared secret");
        return -1;
    }

    // Derive session keys using HKDF
    unsigned char salt[32] = {0};
    aead_derive_key(state->session.rx_key, shared_secret, sizeof(shared_secret), salt, "tx");  // Server rx = client tx
    aead_derive_key(state->session.tx_key, shared_secret, sizeof(shared_secret), salt, "rx");  // Server tx = client rx

    // Initialize nonces
    randombytes_buf(state->session.tx_nonce, AEAD_NONCE_SIZE);
    randombytes_buf(state->session.rx_nonce, AEAD_NONCE_SIZE);
    state->session.tx_nonce_counter = 0;
    state->session.rx_nonce_counter = 0;

    sodium_memzero(shared_secret, sizeof(shared_secret));

    log_info("Server session keys derived");
    return 0;
}

void handshake_cleanup(handshake_state_t *state) {
    keys_zero_identity(&state->id_keys);
    keys_zero_ephemeral(&state->eph_keys);
    sodium_memzero(state->peer_id_pub, ID_KEY_SIZE);
    sodium_memzero(state->peer_eph_pub, EPH_KEY_SIZE);
    sodium_memzero(&state->session, sizeof(session_keys_t));
    state->initialized = 0;
    state->peer_eph_received = 0;
}

