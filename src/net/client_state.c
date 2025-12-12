#include "client_state.h"
#include "message.h"
#include "../storage/ks.h"
#include "../storage/contacts.h"
#include "../util/logging.h"
#include <string.h>
#include <stdlib.h>

int client_state_init(client_state_t *state, const char *user_name) {
    memset(state, 0, sizeof(client_state_t));
    
    if (client_init(&state->net_client) != 0) {
        return -1;
    }
    
    if (user_name) {
        strncpy(state->user_name, user_name, sizeof(state->user_name) - 1);
    }
    
    // Load identity keys
    const char *key_path = ks_get_key_path();
    if (keys_load_identity(&state->id_keys, key_path) != 0) {
        log_error("Failed to load identity keys from %s", key_path);
        return -1;
    }
    
    state->handshake_complete = 0;
    state->peer_session_count = 0;
    return 0;
}

int client_state_connect(client_state_t *state, const char *host, uint16_t port) {
    if (client_connect(&state->net_client, host, port) != 0) {
        return -1;
    }
    
    // Initialize session
    session_init(&state->session, state->net_client.fd);
    
    return 0;
}

int client_state_perform_handshake(client_state_t *state) {
    if (session_start_handshake(&state->session, &state->id_keys) != 0) {
        log_error("Failed to start handshake");
        return -1;
    }
    
    // Create and send MSG1
    unsigned char msg1[512];
    size_t msg1_len;
    
    if (handshake_create_msg1(&state->session.handshake, msg1, &msg1_len, sizeof(msg1)) != 0) {
        log_error("Failed to create handshake MSG1");
        return -1;
    }
    
    if (client_send(&state->net_client, msg1, msg1_len) != (int)msg1_len) {
        log_error("Failed to send handshake MSG1");
        return -1;
    }
    
    log_debug("Sent handshake MSG1 (%zu bytes)", msg1_len);
    
    // Receive MSG2
    unsigned char msg2[512];
    size_t msg2_received;
    
    if (client_recv(&state->net_client, msg2, sizeof(msg2), &msg2_received) != 0) {
        log_error("Failed to receive handshake MSG2");
        return -1;
    }
    
    log_debug("Received handshake MSG2 (%zu bytes)", msg2_received);
    
    // Process MSG2
    if (session_process_handshake_msg(&state->session, msg2, msg2_received, 0) != 0) {
        log_error("Failed to process handshake MSG2");
        return -1;
    }
    
    state->handshake_complete = 1;
    log_info("Handshake complete!");
    
    // Send user name to server to register
    if (state->user_name[0] != '\0') {
        // Send a simple registration message: "REGISTER:username"
        char reg_msg[128];
        snprintf(reg_msg, sizeof(reg_msg), "REGISTER:%s\n", state->user_name);
        client_send(&state->net_client, (const uint8_t*)reg_msg, strlen(reg_msg));
        log_debug("Sent registration: %s", state->user_name);
    }
    
    return 0;
}

// Get or create peer session
peer_session_t* client_state_get_peer_session(client_state_t *state, const char *peer_name, const unsigned char *peer_pubkey) {
    // Check if session exists
    for (size_t i = 0; i < state->peer_session_count; i++) {
        if (strcmp(state->peer_sessions[i].peer_name, peer_name) == 0) {
            return &state->peer_sessions[i].session;
        }
    }
    
    // Create new session
    if (state->peer_session_count >= MAX_PEER_SESSIONS) {
        log_error("Too many peer sessions");
        return NULL;
    }
    
    peer_session_entry_t *entry = &state->peer_sessions[state->peer_session_count++];
    strncpy(entry->peer_name, peer_name, sizeof(entry->peer_name) - 1);
    entry->peer_name[sizeof(entry->peer_name) - 1] = '\0';
    
    if (peer_session_init(&entry->session, &state->id_keys, peer_pubkey) != 0) {
        state->peer_session_count--;  // Rollback
        return NULL;
    }
    
    return &entry->session;
}

int client_state_send_encrypted(client_state_t *state, const char *to, const uint8_t *plaintext, size_t plaintext_len) {
    if (!state->handshake_complete || !state->session.session) {
        log_error("Handshake not complete, cannot send encrypted message");
        return -1;
    }
    
    // Get peer's public key and derive client-to-client session key
    unsigned char peer_pubkey[ID_KEY_SIZE];
    peer_session_t *peer_sess = NULL;
    
    // Try to get peer session (client-to-client key)
    if (contacts_get_pubkey(to, peer_pubkey, sizeof(peer_pubkey)) == 0) {
        peer_sess = client_state_get_peer_session(state, to, peer_pubkey);
        if (peer_sess) {
            log_debug("Using client-to-client session key for %s", to);
        } else {
            log_warn("Failed to create peer session for %s, using server session key", to);
        }
    } else {
        log_warn("Contact %s not found in contacts, using server session key", to);
    }
    
    // Use peer session key if available, otherwise fall back to server session key
    if (!state->session.session || !state->session.session->tx_key) {
        log_error("No session key available for encryption");
        return -1;
    }
    
    const uint8_t *encryption_key = peer_sess ? peer_sess->session_key : state->session.session->tx_key;
    
    message_envelope_t env;
    if (message_create_encrypted(&env, state->user_name, to, plaintext, plaintext_len,
                                 encryption_key, &state->id_keys) != 0) {
        log_error("Failed to create encrypted message");
        return -1;
    }
    
    // Serialize to JSON
    char json_buf[8192];
    if (message_envelope_to_json(&env, json_buf, sizeof(json_buf)) != 0) {
        log_error("Failed to serialize message");
        message_envelope_free(&env);
        return -1;
    }
    
    // Send
    size_t json_len = strlen(json_buf);
    if (client_send(&state->net_client, (const uint8_t*)json_buf, json_len) != (int)json_len) {
        log_error("Failed to send message");
        message_envelope_free(&env);
        return -1;
    }
    
    message_envelope_free(&env);
    log_debug("Sent encrypted message to %s", to);
    return 0;
}

int client_state_receive_message(client_state_t *state, uint8_t *buffer, size_t buffer_len, size_t *received) {
    return client_recv(&state->net_client, buffer, buffer_len, received);
}

void client_state_cleanup(client_state_t *state) {
    // Cleanup peer sessions
    for (size_t i = 0; i < state->peer_session_count; i++) {
        peer_session_cleanup(&state->peer_sessions[i].session);
    }
    
    session_cleanup(&state->session);
    client_cleanup(&state->net_client);
    keys_zero_identity(&state->id_keys);
    memset(state, 0, sizeof(client_state_t));
}

