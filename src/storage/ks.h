#ifndef KS_H
#define KS_H

#include <stddef.h>

// Key storage - manages user's identity keys
int ks_init(const char *config_dir);
int ks_key_exists(void);
int ks_load_public_key(unsigned char *pubkey, size_t pubkey_len);
const char* ks_get_key_path(void);
const char* ks_get_config_dir(void);

#endif // KS_H

