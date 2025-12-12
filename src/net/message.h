#ifndef MESSAGE_H
#define MESSAGE_H

#include <stdint.h>
#include <stddef.h>
#include "../crypto/keys.h"

#define MSG_VERSION 1
#define MAX_USER_ID_LEN 64
#define MAX_MESSAGE_LEN 4096

typedef enum {
    MSG_TYPE_HANDSHAKE_1,
    MSG_TYPE_HANDSHAKE_2,
    MSG_TYPE_ENCRYPTED,
    MSG_TYPE_PLAINTEXT  // For testing/debugging only
} message_type_t;

typedef struct {
    uint8_t version;
    message_type_t type;
    char from[MAX_USER_ID_LEN];
    char to[MAX_USER_ID_LEN];
    uint64_t timestamp;
    char kid[32];  // Key ID / session ID
    uint8_t nonce[12];  // 12 bytes for ChaCha20-Poly1305
    size_t ciphertext_len;
    uint8_t *ciphertext;
    uint8_t signature[64];  // Ed25519 signature
} message_envelope_t;

// Message serialization
int message_envelope_to_json(const message_envelope_t *env, char *json_buf, size_t json_buf_len);
int message_json_to_envelope(const char *json, message_envelope_t *env);
void message_envelope_free(message_envelope_t *env);

// Message creation helpers
int message_create_encrypted(message_envelope_t *env,
                            const char *from, const char *to,
                            const uint8_t *plaintext, size_t plaintext_len,
                            const uint8_t *session_key,
                            const identity_keypair_t *id_keys);

int message_decrypt(message_envelope_t *env,
                   uint8_t *plaintext, size_t *plaintext_len, size_t max_len,
                   const uint8_t *session_key,
                   const unsigned char *peer_id_pub);

// Get current timestamp
uint64_t message_get_timestamp(void);

#endif // MESSAGE_H

