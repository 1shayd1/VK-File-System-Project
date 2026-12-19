#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <stdio.h>
#include "vk_api.h"

static char *g_token = NULL;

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

int vk_init(const char *token_path) {
    FILE *f = fopen(token_path, "r");
    if (f == NULL)
        return -1;

    char line[512];
    if (fgets(line, sizeof line, f) == NULL) {
        fclose(f);
        return -1;
    }
    fclose(f);

    line[strcspn(line, "\n")] = '\0';

    g_token = strdup(line);
    if (g_token == NULL)
        return -1;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    return 0;
}

cJSON *vk_call(const char *method_name, const char *params) {
    CURL *curl = curl_easy_init();
    if (curl == NULL)
        return NULL;

    char url[256];
    snprintf(url, sizeof url, "https://api.vk.ru/method/%s", method_name);

    char *tok = curl_easy_escape(curl, g_token, 0);
    size_t body_len = strlen(params) + strlen(tok) + 64;

    char *body = malloc(body_len);
    if (body == NULL) {
        curl_free(tok);
        curl_easy_cleanup(curl);
        return NULL;
    }

    snprintf(body, body_len, "%s%sv=5.199&access_token=%s",
             params, params[0] ? "&" : "", tok);
    curl_free(tok);

    struct buffer buf = { NULL, 0 };
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    free(body);

    if (rc != CURLE_OK) {
        fprintf(stderr, "vk_call(%s): %s\n", method_name, curl_easy_strerror(rc));
        free(buf.data);
        return NULL;
    }

    cJSON *root = cJSON_Parse(buf.data);
    free(buf.data);
    if (root == NULL) {
        fprintf(stderr, "vk_call(%s): ответ не JSON\n", method_name);
        return NULL;
    }

    cJSON *err = cJSON_GetObjectItem(root, "error");
    if (err != NULL) {
        cJSON *code = cJSON_GetObjectItem(err, "error_code");
        cJSON *msg  = cJSON_GetObjectItem(err, "error_msg");
        fprintf(stderr, "vk_call(%s): ошибка %d: %s\n", method_name,
                code ? code->valueint : -1, msg ? msg->valuestring : "?");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON *resp = cJSON_DetachItemFromObject(root, "response");
    cJSON_Delete(root);
    return resp;
}

char *vk_escape(const char *s) {
    CURL *c = curl_easy_init();
    if (c == NULL)
        return NULL;

    char *esc = curl_easy_escape(c, s, 0);
    char *res = esc ? strdup(esc) : NULL;

    curl_free(esc);
    curl_easy_cleanup(c);
    return res;
}

char *vk_download(const char *url, size_t *len) {
    CURL *curl = curl_easy_init();
    if (curl == NULL)
        return NULL;

    struct buffer buf = { NULL, 0 };
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK) {
        fprintf(stderr, "vk_download: %s\n", curl_easy_strerror(rc));
        free(buf.data);
        return NULL;
    }

    *len = buf.len;
    return buf.data;
}


cJSON *vk_upload(const char *url, const char *field, const char *filename,
                 const char *data, size_t len) {
    CURL *curl = curl_easy_init();
    if (curl == NULL)
        return NULL;

    curl_mime *mime = curl_mime_init(curl);
    curl_mimepart *part = curl_mime_addpart(mime);
    curl_mime_name(part, field);
    curl_mime_filename(part, filename);
    curl_mime_data(part, data, len);

    struct buffer buf = { NULL, 0 };
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);

    CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    curl_mime_free(mime);

    if (rc != CURLE_OK) {
        fprintf(stderr, "vk_upload: %s\n", curl_easy_strerror(rc));
        free(buf.data);
        return NULL;
    }

    cJSON *root = cJSON_Parse(buf.data);
    free(buf.data);
    return root;
}

void vk_cleanup(void) {
    free(g_token);
    g_token = NULL;
    curl_global_cleanup();
}