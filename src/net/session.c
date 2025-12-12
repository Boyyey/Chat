#include "session.h"
#include "../util/logging.h"
#include <string.h>

int session_init(session_t *sess, int fd) {
    memset(sess, 0, sizeof(session_t));
    sess->fd = fd;
    sess->authenticated = 0;
    sess->handshake_complete = 0;
    sess->session = NULL;
    return 0;
}

void session_cleanup(session_t *sess) {
    if (sess->handshake.initialized) {
        handshake_cleanup(&sess->handshake);
    }
    memset(sess, 0, sizeof(session_t));
}

int session_start_handshake(session_t *sess, const identity_keypair_t *id_keys) {
    if (handshake_init(&sess->handshake, id_keys) != 0) {
        log_error("Failed to initialize handshake");
        return -1;
    }
    return 0;
}

int session_process_handshake_msg(session_t *sess, const uint8_t *msg, size_t msg_len, int is_server) {
    if (!sess->handshake.initialized) {
        log_error("Handshake not initialized");
        return -1;
    }
    
    if (is_server) {
        // Server: receive MSG1, send MSG2, derive keys
        if (!sess->handshake.peer_eph_received) {
            // Process MSG1
            if (handshake_process_msg1(&sess->handshake, NULL, msg, msg_len) != 0) {
                log_error("Failed to process handshake MSG1");
                return -1;
            }
            
            // Create and send MSG2
            // This should be done by caller, return success to indicate ready for MSG2
            return 1;  // Signal that MSG2 should be created
        }
    } else {
        // Client: send MSG1, receive MSG2, derive keys
        if (!sess->handshake.peer_eph_received) {
            // We've sent MSG1, now expecting MSG2
            // Process MSG2
            if (handshake_process_msg2(&sess->handshake, msg, msg_len) != 0) {
                log_error("Failed to process handshake MSG2");
                return -1;
            }
            
            sess->handshake_complete = 1;
            sess->session = &sess->handshake.session;
            log_info("Handshake complete on client side");
            return 0;
        } else {
            // Already received MSG2, shouldn't get another handshake message
            log_error("Unexpected handshake message (handshake already complete)");
            return -1;
        }
    }
    
    return 0;
}

