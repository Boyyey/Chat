#include "gui_api.h"
#include "net/client_state.h"
#include "net/message.h"
#include "storage/contacts.h"
#include "util/json.h"
#include "util/base64.h"
#include "util/logging.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static int api_status(const char *method, const char *path, const char *body, size_t body_len,
                     char *response, size_t *response_len, void *user_data) {
    (void)method; (void)path; (void)body; (void)body_len;
    
    if (!user_data || !response || !response_len || *response_len == 0) {
        return -1;
    }
    
    gui_api_context_t *ctx = (gui_api_context_t*)user_data;
    if (!ctx) {
        return -1;
    }
    
    client_state_t *state = ctx->client_state;
    
    int connected = (state && state->handshake_complete) ? 1 : 0;
    const char *username = state ? state->user_name : "";
    
    int len = snprintf(response, *response_len,
        "{\"connected\":%d,\"username\":\"%s\"}",
        connected, username ? username : "");
    
    if (len < 0 || (size_t)len >= *response_len) {
        return -1;
    }
    *response_len = len;
    return 0;
}

static int api_connect(const char *method, const char *path, const char *body, size_t body_len,
                      char *response, size_t *response_len, void *user_data) {
    (void)path; (void)body_len;
    
    if (strcmp(method, "POST") != 0) {
        return -1;
    }
    
    gui_api_context_t *ctx = (gui_api_context_t*)user_data;
    client_state_t *state = ctx->client_state;
    
    if (!state) {
        strcpy(response, "{\"error\":\"Client state not initialized\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    // Parse JSON: {"host":"localhost","port":9000}
    char host[256] = {0};
    int port = 9000;
    
    // Simple JSON parsing
    const char *host_ptr = strstr(body, "\"host\"");
    if (host_ptr) {
        const char *quote1 = strchr(host_ptr, '"');
        if (quote1) {
            quote1++;
            const char *quote2 = strchr(quote1, '"');
            if (quote2) {
                size_t len = quote2 - quote1;
                if (len < sizeof(host)) {
                    strncpy(host, quote1, len);
                }
            }
        }
    }
    
    const char *port_ptr = strstr(body, "\"port\"");
    if (port_ptr) {
        sscanf(port_ptr, "\"port\":%d", &port);
    }
    
    if (host[0] == '\0') {
        strcpy(host, "localhost");
    }
    
    if (client_state_connect(state, host, (uint16_t)port) != 0) {
        strcpy(response, "{\"error\":\"Failed to connect\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    if (client_state_perform_handshake(state) != 0) {
        strcpy(response, "{\"error\":\"Handshake failed\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    strcpy(response, "{\"success\":true}");
    *response_len = strlen(response);
    return 0;
}

static int api_send_message(const char *method, const char *path, const char *body, size_t body_len,
                           char *response, size_t *response_len, void *user_data) {
    (void)path; (void)body_len;
    
    if (!response || !response_len || *response_len == 0) {
        return -1;
    }
    
    if (strcmp(method, "POST") != 0) {
        strcpy(response, "{\"error\":\"Method not allowed\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    if (!user_data) {
        strcpy(response, "{\"error\":\"Invalid context\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    gui_api_context_t *ctx = (gui_api_context_t*)user_data;
    if (!ctx) {
        strcpy(response, "{\"error\":\"Invalid context\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    client_state_t *state = ctx->client_state;
    
    if (!state || !state->handshake_complete) {
        strcpy(response, "{\"error\":\"Not connected\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    if (!body) {
        strcpy(response, "{\"error\":\"No message body\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    // Parse JSON: {"to":"username","text":"message"}
    char to[64] = {0};
    char text[2048] = {0};
    
    // Better JSON parsing - look for "to":"value"
    const char *to_ptr = strstr(body, "\"to\"");
    if (to_ptr) {
        const char *colon = strchr(to_ptr, ':');
        if (colon) {
            const char *quote1 = strchr(colon, '"');
            if (quote1) {
                quote1++;  // Skip opening quote
                const char *quote2 = strchr(quote1, '"');
                if (quote2) {
                    size_t len = quote2 - quote1;
                    if (len > 0 && len < sizeof(to)) {
                        strncpy(to, quote1, len);
                        to[len] = '\0';
                    }
                }
            }
        }
    }
    
    const char *text_ptr = strstr(body, "\"text\"");
    if (text_ptr) {
        const char *colon = strchr(text_ptr, ':');
        if (colon) {
            const char *quote1 = strchr(colon, '"');
            if (quote1) {
                quote1++;  // Skip opening quote
                const char *quote2 = strchr(quote1, '"');
                if (quote2) {
                    size_t len = quote2 - quote1;
                    if (len > 0 && len < sizeof(text)) {
                        strncpy(text, quote1, len);
                        text[len] = '\0';
                    }
                }
            }
        }
    }
    
    if (to[0] == '\0' || text[0] == '\0') {
        snprintf(response, *response_len, "{\"error\":\"Invalid message format: to='%s', text='%s'\"}", to, text);
        *response_len = strlen(response);
        return -1;
    }
    
    // Log the send attempt
    log_info("GUI API: Attempting to send message to '%s': '%s'", to, text);
    
    int send_result = client_state_send_encrypted(state, to, (const uint8_t*)text, strlen(text));
    if (send_result != 0) {
        log_error("GUI API: client_state_send_encrypted failed with code %d for recipient '%s'", send_result, to);
        snprintf(response, *response_len, "{\"error\":\"Failed to send message: code %d\"}", send_result);
        *response_len = strlen(response);
        return -1;
    }
    
    log_info("GUI API: Message sent successfully to '%s'", to);
    
    strcpy(response, "{\"success\":true}");
    *response_len = strlen(response);
    return 0;
}

static int api_contacts(const char *method, const char *path, const char *body, size_t body_len,
                       char *response, size_t *response_len, void *user_data) {
    (void)method; (void)path; (void)body; (void)body_len; (void)user_data;
    
    contact_list_t list;
    if (contacts_list_all(&list) != 0) {
        strcpy(response, "{\"error\":\"Failed to load contacts\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    char *buf = response;
    size_t remaining = *response_len;
    int len = snprintf(buf, remaining, "{\"contacts\":[");
    if (len < 0 || (size_t)len >= remaining) {
        contacts_free_list(&list);
        return -1;
    }
    buf += len;
    remaining -= len;
    
    for (size_t i = 0; i < list.count; i++) {
        len = snprintf(buf, remaining, "%s{\"name\":\"%s\",\"pubkey\":\"%s\"}",
                      i > 0 ? "," : "", list.contacts[i].name, list.contacts[i].pubkey_hex);
        if (len < 0 || (size_t)len >= remaining) {
            contacts_free_list(&list);
            return -1;
        }
        buf += len;
        remaining -= len;
    }
    
    len = snprintf(buf, remaining, "]}");
    if (len < 0 || (size_t)len >= remaining) {
        contacts_free_list(&list);
        return -1;
    }
    *response_len = (size_t)(buf - response) + len;
    
    contacts_free_list(&list);
    return 0;
}

static int api_add_contact(const char *method, const char *path, const char *body, size_t body_len,
                          char *response, size_t *response_len, void *user_data) {
    (void)path; (void)body_len; (void)user_data;
    
    if (strcmp(method, "POST") != 0) {
        return -1;
    }
    
    // Parse JSON: {"name":"username","pubkey":"hex..."}
    char name[64] = {0};
    char pubkey[65] = {0};
    
    const char *name_ptr = strstr(body, "\"name\"");
    if (name_ptr) {
        const char *quote1 = strchr(name_ptr, '"');
        if (quote1) {
            quote1 = strchr(quote1 + 1, '"');
            if (quote1) {
                quote1++;
                const char *quote2 = strchr(quote1, '"');
                if (quote2) {
                    size_t len = quote2 - quote1;
                    if (len < sizeof(name)) {
                        strncpy(name, quote1, len);
                    }
                }
            }
        }
    }
    
    const char *pubkey_ptr = strstr(body, "\"pubkey\"");
    if (pubkey_ptr) {
        const char *quote1 = strchr(pubkey_ptr, '"');
        if (quote1) {
            quote1 = strchr(quote1 + 1, '"');
            if (quote1) {
                quote1++;
                const char *quote2 = strchr(quote1, '"');
                if (quote2) {
                    size_t len = quote2 - quote1;
                    if (len < sizeof(pubkey)) {
                        strncpy(pubkey, quote1, len);
                    }
                }
            }
        }
    }
    
    if (name[0] == '\0' || pubkey[0] == '\0') {
        strcpy(response, "{\"error\":\"Invalid contact format\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    if (contacts_add(name, pubkey) != 0) {
        strcpy(response, "{\"error\":\"Failed to add contact\"}");
        *response_len = strlen(response);
        return -1;
    }
    
    strcpy(response, "{\"success\":true}");
    *response_len = strlen(response);
    return 0;
}

static int api_messages(const char *method, const char *path, const char *body, size_t body_len,
                       char *response, size_t *response_len, void *user_data) {
    (void)method; (void)path; (void)body; (void)body_len;
    
    gui_api_context_t *ctx = (gui_api_context_t*)user_data;
    
    // Return stored messages as JSON array
    char *buf = response;
    size_t remaining = *response_len;
    int len = snprintf(buf, remaining, "{\"messages\":[");
    if (len < 0 || (size_t)len >= remaining) return -1;
    buf += len;
    remaining -= len;
    
    for (size_t i = 0; i < ctx->message_count; i++) {
        len = snprintf(buf, remaining, "%s%s", i > 0 ? "," : "", ctx->received_messages[i]);
        if (len < 0 || (size_t)len >= remaining) return -1;
        buf += len;
        remaining -= len;
    }
    
    len = snprintf(buf, remaining, "]}");
    if (len < 0 || (size_t)len >= remaining) return -1;
    *response_len = (size_t)(buf - response) + len;
    
    return 0;
}

int gui_api_handle_request(const char *method, const char *path, const char *body, size_t body_len,
                          char *response, size_t *response_len, void *user_data) {
    if (strcmp(path, "/api/status") == 0) {
        return api_status(method, path, body, body_len, response, response_len, user_data);
    } else if (strcmp(path, "/api/connect") == 0) {
        return api_connect(method, path, body, body_len, response, response_len, user_data);
    } else if (strcmp(path, "/api/send") == 0) {
        return api_send_message(method, path, body, body_len, response, response_len, user_data);
    } else if (strcmp(path, "/api/contacts") == 0) {
        return api_contacts(method, path, body, body_len, response, response_len, user_data);
    } else if (strcmp(path, "/api/contacts/add") == 0) {
        return api_add_contact(method, path, body, body_len, response, response_len, user_data);
    } else if (strcmp(path, "/api/messages") == 0) {
        return api_messages(method, path, body, body_len, response, response_len, user_data);
    }
    
    strcpy(response, "{\"error\":\"Not found\"}");
    *response_len = strlen(response);
    return -1;
}

int gui_api_store_message(gui_api_context_t *ctx, const char *from, const char *text) {
    if (!ctx || ctx->message_count >= 100) {
        if (ctx) {
            // Ring buffer: overwrite oldest
            ctx->message_index = (ctx->message_index + 1) % 100;
            ctx->message_count = 100;
        }
        return -1;
    }
    
    size_t idx = ctx->message_count < 100 ? ctx->message_count++ : ctx->message_index;
    snprintf(ctx->received_messages[idx], sizeof(ctx->received_messages[idx]),
            "{\"from\":\"%s\",\"text\":\"%s\",\"timestamp\":%llu}",
            from, text, (unsigned long long)message_get_timestamp());
    
    if (ctx->message_count >= 100) {
        ctx->message_index = (ctx->message_index + 1) % 100;
    }
    
    return 0;
}

