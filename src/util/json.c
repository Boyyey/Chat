#include "json.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

json_obj_t* json_parse(const char *json_str) {
    // Simple JSON parser - handles basic key-value pairs
    // For production, use a proper JSON library like cJSON
    json_obj_t *head = NULL, *tail = NULL;
    const char *p = json_str;

    // Skip whitespace and opening brace
    while (*p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '{')) p++;

    while (*p && *p != '}') {
        // Skip whitespace
        while (*p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == ',')) p++;
        if (*p == '}') break;

        // Parse key
        if (*p != '"') break;
        p++; // skip opening quote
        const char *key_start = p;
        while (*p && *p != '"') p++;
        if (*p != '"') break;
        size_t key_len = p - key_start;
        p++; // skip closing quote

        // Skip colon
        while (*p && (*p == ' ' || *p == ':')) p++;

        // Parse value
        const char *val_start = p;
        size_t val_len = 0;
        if (*p == '"') {
            // String value
            p++;
            val_start = p;
            while (*p && *p != '"') {
                if (*p == '\\') p++; // skip escape
                p++;
            }
            val_len = p - val_start;
            if (*p == '"') p++;
        } else {
            // Number or other
            while (*p && *p != ',' && *p != '}' && *p != ' ') {
                p++;
                val_len++;
            }
        }

        // Create object
        json_obj_t *obj = (json_obj_t*)malloc(sizeof(json_obj_t));
        obj->key = (char*)malloc(key_len + 1);
        memcpy(obj->key, key_start, key_len);
        obj->key[key_len] = '\0';

        obj->value = (char*)malloc(val_len + 1);
        memcpy(obj->value, val_start, val_len);
        obj->value[val_len] = '\0';

        obj->next = NULL;

        if (!head) head = obj;
        else tail->next = obj;
        tail = obj;

        // Skip whitespace
        while (*p && (*p == ' ' || *p == '\t' || *p == '\n')) p++;
    }

    return head;
}

char* json_get_string(json_obj_t *obj, const char *key) {
    json_obj_t *cur = obj;
    while (cur) {
        if (strcmp(cur->key, key) == 0) {
            return cur->value;
        }
        cur = cur->next;
    }
    return NULL;
}

int json_get_int(json_obj_t *obj, const char *key) {
    char *val = json_get_string(obj, key);
    if (!val) return 0;
    return atoi(val);
}

void json_free(json_obj_t *obj) {
    json_obj_t *cur = obj;
    while (cur) {
        json_obj_t *next = cur->next;
        free(cur->key);
        free(cur->value);
        free(cur);
        cur = next;
    }
}

char* json_create_object(json_obj_t *fields, size_t count) {
    // Simple JSON object creation
    size_t size = 256;
    char *json = (char*)malloc(size);
    strcpy(json, "{");

    for (size_t i = 0; i < count; i++) {
        char buf[512];
        snprintf(buf, sizeof(buf), "\"%s\":\"%s\"", fields[i].key, fields[i].value);
        if (i > 0) strcat(json, ",");
        strcat(json, buf);
    }

    strcat(json, "}");
    return json;
}

