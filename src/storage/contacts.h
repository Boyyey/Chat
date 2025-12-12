#ifndef CONTACTS_H
#define CONTACTS_H

#include <stddef.h>

#define CONTACT_NAME_MAX 64
#define CONTACT_PUBKEY_MAX 65  // 32 bytes hex = 64 chars + null

typedef struct {
    char name[CONTACT_NAME_MAX];
    char pubkey_hex[CONTACT_PUBKEY_MAX];  // Hex-encoded public key
} contact_t;

typedef struct {
    contact_t *contacts;
    size_t count;
    size_t capacity;
} contact_list_t;

int contacts_init(void);
int contacts_add(const char *name, const char *pubkey_hex);
int contacts_find(const char *name, contact_t **contact);
int contacts_list_all(contact_list_t *list);
int contacts_get_pubkey(const char *name, unsigned char *pubkey, size_t pubkey_len);
void contacts_free_list(contact_list_t *list);
const char* contacts_get_storage_path(void);

#endif // CONTACTS_H

