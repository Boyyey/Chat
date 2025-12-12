#ifndef MESSAGES_H
#define MESSAGES_H

#include <stddef.h>
#include <time.h>

typedef struct {
    char *from;
    char *to;
    time_t timestamp;
    unsigned char *ciphertext;
    size_t ciphertext_len;
    unsigned char *nonce;
    size_t nonce_len;
} stored_message_t;

int messages_init(const char *config_dir);
int messages_save(const stored_message_t *msg, const unsigned char *key);
int messages_load_all(stored_message_t **msgs, size_t *count, const unsigned char *key);
void messages_free(stored_message_t *msg, size_t count);

#endif // MESSAGES_H

