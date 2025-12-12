#ifndef HANDSHAKE_H
#define HANDSHAKE_H

#include "keys.h"
#include "aead.h"
#include <stddef.h>

#define SESSION_KEY_SIZE AEAD_KEY_SIZE

typedef struct {
    unsigned char rx_key[SESSION_KEY_SIZE];
    unsigned char tx_key[SESSION_KEY_SIZE];
    unsigned char rx_nonce[AEAD_NONCE_SIZE];
    unsigned char tx_nonce[AEAD_NONCE_SIZE];
    unsigned long long rx_nonce_counter;
    unsigned long long tx_nonce_counter;
} session_keys_t;

typedef struct {
    identity_keypair_t id_keys;
    ephemeral_keypair_t eph_keys;
    unsigned char peer_id_pub[ID_KEY_SIZE];
    unsigned char peer_eph_pub[EPH_KEY_SIZE];
    session_keys_t session;
    int initialized;
    int peer_eph_received;  // Flag to indicate if we received peer ephemeral key
} handshake_state_t;

// Initialize handshake state
int handshake_init(handshake_state_t *state, const identity_keypair_t *id_keys);

// Create handshake message 1 (client -> server)
int handshake_create_msg1(handshake_state_t *state, 
                         unsigned char *msg, size_t *msg_len,
                         size_t max_len);

// Process handshake message 1 (server side)
int handshake_process_msg1(handshake_state_t *state,
                           const unsigned char *peer_id_pub,
                           const unsigned char *msg, size_t msg_len);

// Create handshake message 2 (server -> client)
int handshake_create_msg2(handshake_state_t *state,
                         unsigned char *msg, size_t *msg_len,
                         size_t max_len);

// Process handshake message 2 (client side)
int handshake_process_msg2(handshake_state_t *state,
                           const unsigned char *msg, size_t msg_len);

// Derive session keys after msg2 is created (server side)
int handshake_derive_server_keys(handshake_state_t *state);

// Cleanup
void handshake_cleanup(handshake_state_t *state);

#endif // HANDSHAKE_H

