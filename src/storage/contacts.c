#include "contacts.h"
#include "../util/logging.h"
#include "../crypto/keys.h"
#include "ks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char contacts_file[512] = {0};
static contact_list_t g_contacts = {0};

static void load_contacts(void) {
    FILE *f = fopen(contacts_file, "r");
    if (!f) {
        return;  // No contacts file yet
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        // Format: name|pubkey_hex
        char *newline = strchr(line, '\n');
        if (newline) *newline = '\0';

        char *pipe = strchr(line, '|');
        if (!pipe) continue;
        *pipe = '\0';

        char *name = line;
        char *pubkey = pipe + 1;

        if (strlen(name) >= CONTACT_NAME_MAX || strlen(pubkey) >= CONTACT_PUBKEY_MAX) {
            continue;
        }

        // Add to in-memory list
        if (g_contacts.count >= g_contacts.capacity) {
            g_contacts.capacity = g_contacts.capacity ? g_contacts.capacity * 2 : 8;
            g_contacts.contacts = realloc(g_contacts.contacts, 
                                         g_contacts.capacity * sizeof(contact_t));
        }

        contact_t *c = &g_contacts.contacts[g_contacts.count++];
        strncpy(c->name, name, CONTACT_NAME_MAX - 1);
        c->name[CONTACT_NAME_MAX - 1] = '\0';
        strncpy(c->pubkey_hex, pubkey, CONTACT_PUBKEY_MAX - 1);
        c->pubkey_hex[CONTACT_PUBKEY_MAX - 1] = '\0';
    }

    fclose(f);
}

static void save_contacts(void) {
    FILE *f = fopen(contacts_file, "w");
    if (!f) {
        log_error("Failed to save contacts");
        return;
    }

    for (size_t i = 0; i < g_contacts.count; i++) {
        fprintf(f, "%s|%s\n", g_contacts.contacts[i].name, 
                g_contacts.contacts[i].pubkey_hex);
    }

    fclose(f);
}

int contacts_init(void) {
    const char *config_dir = ks_get_config_dir();
    snprintf(contacts_file, sizeof(contacts_file), "%s/contacts.txt", config_dir);
    
    load_contacts();
    return 0;
}

int contacts_add(const char *name, const char *pubkey_hex) {
    // Check if already exists
    contact_t *existing = NULL;
    if (contacts_find(name, &existing) == 0) {
        // Update existing
        strncpy(existing->pubkey_hex, pubkey_hex, CONTACT_PUBKEY_MAX - 1);
        existing->pubkey_hex[CONTACT_PUBKEY_MAX - 1] = '\0';
    } else {
        // Add new
        if (g_contacts.count >= g_contacts.capacity) {
            g_contacts.capacity = g_contacts.capacity ? g_contacts.capacity * 2 : 8;
            g_contacts.contacts = realloc(g_contacts.contacts, 
                                         g_contacts.capacity * sizeof(contact_t));
        }

        contact_t *c = &g_contacts.contacts[g_contacts.count++];
        strncpy(c->name, name, CONTACT_NAME_MAX - 1);
        c->name[CONTACT_NAME_MAX - 1] = '\0';
        strncpy(c->pubkey_hex, pubkey_hex, CONTACT_PUBKEY_MAX - 1);
        c->pubkey_hex[CONTACT_PUBKEY_MAX - 1] = '\0';
    }

    save_contacts();
    return 0;
}

int contacts_find(const char *name, contact_t **contact) {
    for (size_t i = 0; i < g_contacts.count; i++) {
        if (strcmp(g_contacts.contacts[i].name, name) == 0) {
            *contact = &g_contacts.contacts[i];
            return 0;
        }
    }
    return -1;
}

int contacts_list_all(contact_list_t *list) {
    list->contacts = g_contacts.contacts;
    list->count = g_contacts.count;
    list->capacity = g_contacts.capacity;
    return 0;
}

int contacts_get_pubkey(const char *name, unsigned char *pubkey, size_t pubkey_len) {
    contact_t *contact = NULL;
    if (contacts_find(name, &contact) != 0) {
        return -1;
    }

    if (pubkey_len < ID_KEY_SIZE) {
        return -1;
    }

    return keys_hex_decode(contact->pubkey_hex, strlen(contact->pubkey_hex), 
                          pubkey, pubkey_len);
}

void contacts_free_list(contact_list_t *list) {
    // Don't free - contacts are managed internally
    (void)list;
}

const char* contacts_get_storage_path(void) {
    return contacts_file;
}

