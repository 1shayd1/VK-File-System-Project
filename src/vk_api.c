#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "vk_api.h"

struct buffer {
    char *data;
    size_t len;
};

static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    struct buffer *buf = userdata;
    size_t chunk = size * nmemb;

    char *grown = realloc(buf->data, buf->len + chunk + 1);

    if (grown == NULL) {
        return 0;
    }
    buf->data = grown;

    memcpy(buf->data + buf->len, ptr, chunk);
    buf->len += chunk;

    buf->data[buf->len] = '\0';

    return chunk;
}