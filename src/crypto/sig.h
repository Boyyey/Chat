#ifndef SIG_H
#define SIG_H

#include <sodium.h>
#include <stddef.h>

#define SIG_SIZE crypto_sign_BYTES

int sig_sign(unsigned char *sig, size_t *sig_len,
             const unsigned char *message, size_t message_len,
             const unsigned char *secret_key);

int sig_verify(const unsigned char *sig, size_t sig_len,
               const unsigned char *message, size_t message_len,
               const unsigned char *public_key);

#endif // SIG_H

