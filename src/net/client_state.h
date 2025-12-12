#ifndef CLIENT_STATE_H
#define CLIENT_STATE_H

#include "client.h"
#include "session.h"
#include "peer_session.h"
#include "../crypto/keys.h"
#include <stdint.h>

#define MAX_PEER_SESSIONS 32

typedef struct {
    char peer_name[64];
    peer_session_t session;
} peer_session_entry_t;

typedef struct {
    client_t net_client;
    session_t session;  // Server session
    identity_keypair_t id_keys;
    int handshake_complete;
    char user_name[64];
    peer_session_entry_t peer_sessions[MAX_PEER_SESSIONS];  // Client-to-client sessions
    size_t peer_session_count;
} client_state_t;

// Client state management
int client_state_init(client_state_t *state, const char *user_name);
int client_state_connect(client_state_t *state, const char *host, uint16_t port);
int client_state_perform_handshake(client_state_t *state);
int client_state_send_encrypted(client_state_t *state, const char *to, const uint8_t *plaintext, size_t plaintext_len);
int client_state_receive_message(client_state_t *state, uint8_t *buffer, size_t buffer_len, size_t *received);
peer_session_t* client_state_get_peer_session(client_state_t *state, const char *peer_name, const unsigned char *peer_pubkey);
void client_state_cleanup(client_state_t *state);

#endif // CLIENT_STATE_H

