#include "message.h"
#include "../crypto/aead.h"
#include "../crypto/sig.h"
#include "../util/base64.h"
#include "../util/json.h"
#include "../util/logging.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>

int message_envelope_to_json(const message_envelope_t *env, char *json_buf, size_t json_buf_len) {
    char nonce_b64[32];
    char ciphertext_b64[8192];
    char sig_b64[128];
    
    // Encode binary data to base64
    base64_encode(env->nonce, sizeof(env->nonce), nonce_b64, sizeof(nonce_b64));
    base64_encode(env->ciphertext, env->ciphertext_len, ciphertext_b64, sizeof(ciphertext_b64));
    base64_encode(env->signature, sizeof(env->signature), sig_b64, sizeof(sig_b64));
    
    int len = snprintf(json_buf, json_buf_len,
        "{"
        "\"version\":%u,"
        "\"type\":%u,"
        "\"from\":\"%s\","
        "\"to\":\"%s\","
        "\"timestamp\":%llu,"
        "\"kid\":\"%s\","
        "\"nonce\":\"%s\","
        "\"ciphertext\":\"%s\","
        "\"sig\":\"%s\""
        "}",
        env->version,
        (unsigned int)env->type,
        env->from,
        env->to,
        (unsigned long long)env->timestamp,
        env->kid,
        nonce_b64,
        ciphertext_b64,
        sig_b64);
    
    if (len < 0 || (size_t)len >= json_buf_len) {
        log_error("JSON buffer too small");
        return -1;
    }
    
    return 0;
}

int message_json_to_envelope(const char *json, message_envelope_t *env) {
    json_obj_t *obj = json_parse(json);
    if (!obj) {
        log_error("Failed to parse message JSON");
        return -1;
    }
    
    memset(env, 0, sizeof(message_envelope_t));
    
    env->version = (uint8_t)json_get_int(obj, "version");
    env->type = (message_type_t)json_get_int(obj, "type");
    
    const char *from = json_get_string(obj, "from");
    const char *to = json_get_string(obj, "to");
    const char *kid = json_get_string(obj, "kid");
    const char *nonce_b64 = json_get_string(obj, "nonce");
    const char *ciphertext_b64 = json_get_string(obj, "ciphertext");
    const char *sig_b64 = json_get_string(obj, "sig");
    
    if (!from || !to || !nonce_b64 || !ciphertext_b64 || !sig_b64) {
        log_error("Missing required fields in message JSON");
        json_free(obj);
        return -1;
    }
    
    strncpy(env->from, from, MAX_USER_ID_LEN - 1);
    strncpy(env->to, to, MAX_USER_ID_LEN - 1);
    if (kid) strncpy(env->kid, kid, sizeof(env->kid) - 1);
    
    env->timestamp = (uint64_t)json_get_int(obj, "timestamp");
    
    // Decode base64
    if (base64_decode(nonce_b64, strlen(nonce_b64), env->nonce, sizeof(env->nonce)) != sizeof(env->nonce)) {
        log_error("Failed to decode nonce");
        json_free(obj);
        return -1;
    }
    
    // Estimate ciphertext size (base64 is ~4/3 of original)
    size_t ciphertext_est = (strlen(ciphertext_b64) * 3) / 4 + 1;
    env->ciphertext = malloc(ciphertext_est);
    if (!env->ciphertext) {
        log_error("Failed to allocate ciphertext buffer");
        json_free(obj);
        return -1;
    }
    
    env->ciphertext_len = base64_decode(ciphertext_b64, strlen(ciphertext_b64), 
                                       env->ciphertext, ciphertext_est);
    if (env->ciphertext_len == 0) {
        log_error("Failed to decode ciphertext");
        free(env->ciphertext);
        env->ciphertext = NULL;
        json_free(obj);
        return -1;
    }
    
    // Trim whitespace from base64 string
    size_t sig_b64_len = strlen(sig_b64);
    while (sig_b64_len > 0 && (sig_b64[sig_b64_len - 1] == ' ' || sig_b64[sig_b64_len - 1] == '\n' || sig_b64[sig_b64_len - 1] == '\r')) {
        sig_b64_len--;
    }
    
    size_t sig_decoded = base64_decode(sig_b64, sig_b64_len, env->signature, sizeof(env->signature));
    if (sig_decoded != SIG_SIZE) {
        log_error("Failed to decode signature: expected %d bytes, got %zu (base64 len: %zu)", 
                  SIG_SIZE, sig_decoded, sig_b64_len);
        free(env->ciphertext);
        env->ciphertext = NULL;
        json_free(obj);
        return -1;
    }
    
    json_free(obj);
    return 0;
}

void message_envelope_free(message_envelope_t *env) {
    if (env->ciphertext) {
        free(env->ciphertext);
        env->ciphertext = NULL;
    }
    env->ciphertext_len = 0;
}

int message_create_encrypted(message_envelope_t *env,
                            const char *from, const char *to,
                            const uint8_t *plaintext, size_t plaintext_len,
                            const uint8_t *session_key,
                            const identity_keypair_t *id_keys) {
    memset(env, 0, sizeof(message_envelope_t));
    
    env->version = MSG_VERSION;
    env->type = MSG_TYPE_ENCRYPTED;
    strncpy(env->from, from, MAX_USER_ID_LEN - 1);
    strncpy(env->to, to, MAX_USER_ID_LEN - 1);
    env->timestamp = message_get_timestamp();
    snprintf(env->kid, sizeof(env->kid), "session");  // Simple key ID for now
    
    // Generate nonce
    aead_generate_nonce(env->nonce);
    
    // Allocate ciphertext buffer (plaintext + tag)
    env->ciphertext_len = plaintext_len + AEAD_TAG_SIZE;
    env->ciphertext = malloc(env->ciphertext_len);
    if (!env->ciphertext) {
        log_error("Failed to allocate ciphertext buffer");
        return -1;
    }
    
    // Encrypt plaintext
    size_t encrypted_len;
    if (aead_encrypt(env->ciphertext, &encrypted_len,
                     plaintext, plaintext_len,
                     session_key,
                     env->nonce,
                     (const uint8_t*)env->from, strlen(env->from)) != 0) {
        log_error("Failed to encrypt message");
        free(env->ciphertext);
        env->ciphertext = NULL;
        return -1;
    }
    
    env->ciphertext_len = encrypted_len;
    
    // Create signature over header + ciphertext
    // Header: version|type|from|to|timestamp|kid|nonce
    size_t header_len = 1 + 1 + strlen(env->from) + strlen(env->to) + 8 + strlen(env->kid) + sizeof(env->nonce);
    uint8_t *header_and_cipher = malloc(header_len + env->ciphertext_len);
    if (!header_and_cipher) {
        log_error("Failed to allocate signature buffer");
        free(env->ciphertext);
        env->ciphertext = NULL;
        return -1;
    }
    
    // Build header (simplified - in production use proper serialization)
    size_t offset = 0;
    header_and_cipher[offset++] = env->version;
    header_and_cipher[offset++] = (uint8_t)env->type;
    memcpy(header_and_cipher + offset, env->from, strlen(env->from));
    offset += strlen(env->from);
    memcpy(header_and_cipher + offset, env->to, strlen(env->to));
    offset += strlen(env->to);
    memcpy(header_and_cipher + offset, &env->timestamp, 8);
    offset += 8;
    memcpy(header_and_cipher + offset, env->kid, strlen(env->kid));
    offset += strlen(env->kid);
    memcpy(header_and_cipher + offset, env->nonce, sizeof(env->nonce));
    offset += sizeof(env->nonce);
    memcpy(header_and_cipher + offset, env->ciphertext, env->ciphertext_len);
    offset += env->ciphertext_len;
    
    // Sign
    size_t sig_len;
    if (sig_sign(env->signature, &sig_len,
                 header_and_cipher, offset,
                 id_keys->secret_key) != 0) {
        log_error("Failed to sign message");
        free(header_and_cipher);
        free(env->ciphertext);
        env->ciphertext = NULL;
        return -1;
    }
    
    sodium_memzero(header_and_cipher, offset);
    free(header_and_cipher);
    
    return 0;
}

int message_decrypt(message_envelope_t *env,
                   uint8_t *plaintext, size_t *plaintext_len, size_t max_len,
                   const uint8_t *session_key,
                   const unsigned char *peer_id_pub) {
    // Verify signature first
    size_t header_len = 1 + 1 + strlen(env->from) + strlen(env->to) + 8 + strlen(env->kid) + sizeof(env->nonce);
    uint8_t *header_and_cipher = malloc(header_len + env->ciphertext_len);
    if (!header_and_cipher) {
        log_error("Failed to allocate verification buffer");
        return -1;
    }
    
    size_t offset = 0;
    header_and_cipher[offset++] = env->version;
    header_and_cipher[offset++] = (uint8_t)env->type;
    memcpy(header_and_cipher + offset, env->from, strlen(env->from));
    offset += strlen(env->from);
    memcpy(header_and_cipher + offset, env->to, strlen(env->to));
    offset += strlen(env->to);
    memcpy(header_and_cipher + offset, &env->timestamp, 8);
    offset += 8;
    memcpy(header_and_cipher + offset, env->kid, strlen(env->kid));
    offset += strlen(env->kid);
    memcpy(header_and_cipher + offset, env->nonce, sizeof(env->nonce));
    offset += sizeof(env->nonce);
    memcpy(header_and_cipher + offset, env->ciphertext, env->ciphertext_len);
    offset += env->ciphertext_len;
    
    // Verify signature if peer_id_pub is provided
    if (peer_id_pub) {
        if (sig_verify(env->signature, sizeof(env->signature),
                       header_and_cipher, offset,
                       peer_id_pub) != 0) {
            log_error("Message signature verification failed");
            free(header_and_cipher);
            return -1;
        }
        log_debug("Signature verified successfully");
    } else {
        log_warn("Skipping signature verification (no peer public key)");
    }
    
    free(header_and_cipher);
    
    // Decrypt
    if (aead_decrypt(plaintext, plaintext_len,
                     env->ciphertext, env->ciphertext_len,
                     session_key,
                     env->nonce,
                     (const uint8_t*)env->from, strlen(env->from)) != 0) {
        log_error("Failed to decrypt message");
        return -1;
    }
    
    if (*plaintext_len > max_len) {
        log_error("Plaintext too large for buffer");
        return -1;
    }
    
    return 0;
}

uint64_t message_get_timestamp(void) {
    return (uint64_t)time(NULL);
}

