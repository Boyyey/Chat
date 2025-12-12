#include "messages.h"
#include "../crypto/aead.h"
#include "../util/logging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char msg_file[512] = {0};

int messages_init(const char *config_dir) {
    snprintf(msg_file, sizeof(msg_file), "%s/messages.enc", config_dir);
    return 0;
}

int messages_save(const stored_message_t *msg, const unsigned char *key) {
    (void)key;  // Will be used for encryption in future
    // Simple implementation: append encrypted message to file
    // In production, use SQLite or better storage format
    
    FILE *f = fopen(msg_file, "ab");
    if (!f) {
        log_error("Failed to open message store");
        return -1;
    }

    // Format: len(from) | from | len(to) | to | timestamp | nonce_len | nonce | ciphertext_len | ciphertext
    size_t from_len = strlen(msg->from);
    size_t to_len = strlen(msg->to);

    fwrite(&from_len, sizeof(size_t), 1, f);
    fwrite(msg->from, 1, from_len, f);
    fwrite(&to_len, sizeof(size_t), 1, f);
    fwrite(msg->to, 1, to_len, f);
    fwrite(&msg->timestamp, sizeof(time_t), 1, f);
    fwrite(&msg->nonce_len, sizeof(size_t), 1, f);
    fwrite(msg->nonce, 1, msg->nonce_len, f);
    fwrite(&msg->ciphertext_len, sizeof(size_t), 1, f);
    fwrite(msg->ciphertext, 1, msg->ciphertext_len, f);

    fclose(f);
    return 0;
}

int messages_load_all(stored_message_t **msgs, size_t *count, const unsigned char *key) {
    (void)key;  // Will be used for decryption in future
    FILE *f = fopen(msg_file, "rb");
    if (!f) {
        *count = 0;
        *msgs = NULL;
        return 0; // No messages yet
    }

    // Simple: read all messages (in production, use proper indexing)
    stored_message_t *all_msgs = NULL;
    size_t msg_count = 0;
    size_t capacity = 16;

    all_msgs = malloc(capacity * sizeof(stored_message_t));

    while (!feof(f)) {
        if (msg_count >= capacity) {
            capacity *= 2;
            all_msgs = realloc(all_msgs, capacity * sizeof(stored_message_t));
        }

        stored_message_t *msg = &all_msgs[msg_count];
        size_t from_len, to_len;

        if (fread(&from_len, sizeof(size_t), 1, f) != 1) break;
        msg->from = malloc(from_len + 1);
        if (fread(msg->from, 1, from_len, f) != from_len) break;
        msg->from[from_len] = '\0';

        if (fread(&to_len, sizeof(size_t), 1, f) != 1) break;
        msg->to = malloc(to_len + 1);
        if (fread(msg->to, 1, to_len, f) != to_len) break;
        msg->to[to_len] = '\0';

        if (fread(&msg->timestamp, sizeof(time_t), 1, f) != 1) break;
        if (fread(&msg->nonce_len, sizeof(size_t), 1, f) != 1) break;
        msg->nonce = malloc(msg->nonce_len);
        if (fread(msg->nonce, 1, msg->nonce_len, f) != msg->nonce_len) break;

        if (fread(&msg->ciphertext_len, sizeof(size_t), 1, f) != 1) break;
        msg->ciphertext = malloc(msg->ciphertext_len);
        if (fread(msg->ciphertext, 1, msg->ciphertext_len, f) != msg->ciphertext_len) break;

        msg_count++;
    }

    fclose(f);
    *msgs = all_msgs;
    *count = msg_count;
    return 0;
}

void messages_free(stored_message_t *msg, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free(msg[i].from);
        free(msg[i].to);
        free(msg[i].nonce);
        free(msg[i].ciphertext);
    }
    free(msg);
}

