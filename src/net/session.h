#ifndef SESSION_H
#define SESSION_H

#include "../crypto/handshake.h"
#include "../crypto/keys.h"
#include <stdint.h>

typedef struct {
    int fd;
    char user_id[64];
    uint8_t id_pubkey[ID_KEY_SIZE];
    int authenticated;
    handshake_state_t handshake;
    int handshake_complete;
    session_keys_t *session;  // Points to handshake.session after completion
} session_t;

// Session management
int session_init(session_t *sess, int fd);
void session_cleanup(session_t *sess);
int session_start_handshake(session_t *sess, const identity_keypair_t *id_keys);
int session_process_handshake_msg(session_t *sess, const uint8_t *msg, size_t msg_len, int is_server);

#endif // SESSION_H

