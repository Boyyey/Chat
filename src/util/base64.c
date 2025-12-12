#include "base64.h"
#include <string.h>

static const char base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t base64_encode(const unsigned char *input, size_t input_len, char *output, size_t output_len) {
    size_t i = 0, j = 0;
    size_t out_len = ((input_len + 2) / 3) * 4;
    
    if (output_len < out_len + 1) {
        return 0;
    }

    for (i = 0; i < input_len - 2; i += 3) {
        output[j++] = base64_chars[(input[i] >> 2) & 0x3F];
        output[j++] = base64_chars[((input[i] & 0x3) << 4) | ((input[i + 1] & 0xF0) >> 4)];
        output[j++] = base64_chars[((input[i + 1] & 0xF) << 2) | ((input[i + 2] & 0xC0) >> 6)];
        output[j++] = base64_chars[input[i + 2] & 0x3F];
    }

    if (i < input_len) {
        output[j++] = base64_chars[(input[i] >> 2) & 0x3F];
        if (i == (input_len - 1)) {
            output[j++] = base64_chars[((input[i] & 0x3) << 4)];
            output[j++] = '=';
        } else {
            output[j++] = base64_chars[((input[i] & 0x3) << 4) | ((input[i + 1] & 0xF0) >> 4)];
            output[j++] = base64_chars[((input[i + 1] & 0xF) << 2)];
        }
        output[j++] = '=';
    }

    output[j] = '\0';
    return j;
}

static int base64_char_value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

size_t base64_decode(const char *input, size_t input_len, unsigned char *output, size_t output_len) {
    size_t i = 0, j = 0;
    // Calculate max possible output (accounting for padding)
    // Base64: 4 chars -> 3 bytes, but with padding it can be less
    size_t max_out_len = (input_len * 3) / 4;
    // Account for padding: if input ends with '=', reduce expected output
    size_t padding = 0;
    if (input_len > 0 && input[input_len - 1] == '=') padding++;
    if (input_len > 1 && input[input_len - 2] == '=') padding++;
    size_t expected_out = max_out_len - padding;

    // Allow buffer to be at least the expected size (with padding)
    if (output_len < expected_out) {
        return 0;
    }

    while (i < input_len) {
        int val1 = base64_char_value(input[i++]);
        int val2 = (i < input_len) ? base64_char_value(input[i++]) : -1;
        int val3 = (i < input_len) ? base64_char_value(input[i++]) : -1;
        int val4 = (i < input_len) ? base64_char_value(input[i++]) : -1;

        if (val1 < 0 || val2 < 0) break;

        output[j++] = (val1 << 2) | ((val2 & 0x30) >> 4);

        if (val3 >= 0 && input[i - 2] != '=') {
            output[j++] = ((val2 & 0xF) << 4) | ((val3 & 0x3C) >> 2);
        }

        if (val4 >= 0 && input[i - 1] != '=') {
            output[j++] = ((val3 & 0x3) << 6) | val4;
        }
    }

    return j;
}

