#include "sig.h"
#include "../util/logging.h"

int sig_sign(unsigned char *sig, size_t *sig_len,
             const unsigned char *message, size_t message_len,
             const unsigned char *secret_key) {
    unsigned long long siglen;

    if (crypto_sign_detached(sig, &siglen, message, message_len, secret_key) != 0) {
        log_error("Signature generation failed");
        return -1;
    }

    *sig_len = (size_t)siglen;
    return 0;
}

int sig_verify(const unsigned char *sig, size_t sig_len,
               const unsigned char *message, size_t message_len,
               const unsigned char *public_key) {
    if (sig_len != SIG_SIZE) {
        log_error("Invalid signature length");
        return -1;
    }

    if (crypto_sign_verify_detached(sig, message, message_len, public_key) != 0) {
        log_error("Signature verification failed");
        return -1;
    }

    return 0;
}

