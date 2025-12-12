#ifndef JSON_H
#define JSON_H

#include <stddef.h>

typedef struct json_obj {
    char *key;
    char *value;
    struct json_obj *next;
} json_obj_t;

json_obj_t* json_parse(const char *json_str);
char* json_get_string(json_obj_t *obj, const char *key);
int json_get_int(json_obj_t *obj, const char *key);
void json_free(json_obj_t *obj);
char* json_create_object(json_obj_t *fields, size_t count);

#endif // JSON_H

