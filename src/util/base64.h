#ifndef BASE64_H
#define BASE64_H

#include <stddef.h>

size_t base64_encode(const unsigned char *input, size_t input_len, char *output, size_t output_len);
size_t base64_decode(const char *input, size_t input_len, unsigned char *output, size_t output_len);

#endif // BASE64_H

