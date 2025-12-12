#ifndef PEER_SESSION_H
#define PEER_SESSION_H

#include "../crypto/keys.h"
#include "../crypto/aead.h"
#include <stddef.h>

typedef struct {
    unsigned char session_key[AEAD_KEY_SIZE];
    unsigned char nonce[AEAD_NONCE_SIZE];
    uint64_t nonce_counter;
    int initialized;
} peer_session_t;

// Derive shared session key with a peer using their identity public key
int peer_session_init(peer_session_t *sess, 
                     const identity_keypair_t *our_keys,
                     const unsigned char *peer_id_pub);

void peer_session_cleanup(peer_session_t *sess);

#endif // PEER_SESSION_H

