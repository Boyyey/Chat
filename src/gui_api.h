#ifndef GUI_API_H
#define GUI_API_H

#include "net/http_server.h"
#include "net/client_state.h"
#include <stddef.h>

typedef struct {
    client_state_t *client_state;
    char received_messages[100][4096];
    size_t message_count;
    size_t message_index;
} gui_api_context_t;

int gui_api_handle_request(const char *method, const char *path, const char *body, size_t body_len,
                          char *response, size_t *response_len, void *user_data);
int gui_api_store_message(gui_api_context_t *ctx, const char *from, const char *text);

#endif // GUI_API_H

