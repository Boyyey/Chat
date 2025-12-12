#include "ks.h"
#include "../crypto/keys.h"
#include "../util/logging.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#endif


static char config_dir[512] = {0};
static char key_path[512] = {0};

int ks_init(const char *user_config_dir) {
    if (user_config_dir) {
        strncpy(config_dir, user_config_dir, sizeof(config_dir) - 1);
    } else {
        // Default: ~/.lament
        #ifdef _WIN32
        char *home = getenv("USERPROFILE");
        if (!home) home = getenv("HOME");
        if (home) {
            snprintf(config_dir, sizeof(config_dir), "%s\\.lament", home);
        } else {
            strcpy(config_dir, ".lament");
        }
        #else
        const char *home = getenv("HOME");
        if (!home) {
            struct passwd *pw = getpwuid(getuid());
            home = pw ? pw->pw_dir : ".";
        }
        snprintf(config_dir, sizeof(config_dir), "%s/.lament", home);
        #endif
    }

    // Create directory if it doesn't exist
    #ifdef _WIN32
    CreateDirectoryA(config_dir, NULL);
    #else
    mkdir(config_dir, 0700);
    #endif

    snprintf(key_path, sizeof(key_path), "%s/id_private.key", config_dir);
    
    log_debug("Key storage initialized: %s", config_dir);
    return 0;
}

int ks_key_exists(void) {
    FILE *f = fopen(key_path, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

int ks_load_public_key(unsigned char *pubkey, size_t pubkey_len) {
    identity_keypair_t kp;
    if (keys_load_identity(&kp, key_path) != 0) {
        return -1;
    }
    
    if (pubkey_len < ID_KEY_SIZE) {
        keys_zero_identity(&kp);
        return -1;
    }
    
    memcpy(pubkey, kp.public_key, ID_KEY_SIZE);
    keys_zero_identity(&kp);
    return 0;
}

const char* ks_get_key_path(void) {
    return key_path;
}

const char* ks_get_config_dir(void) {
    return config_dir;
}

