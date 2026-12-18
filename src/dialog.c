#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "vk_api.h"
#include "dialog.h"

#define HISTORY_TTL 10

static struct dialog g_dialogs[MAX_DIALOGS];
static int g_count = 0;

static void sanitize(char *s) {
    for (; *s != '\0'; ++s)
        if (*s == '/' || *s == ' ')
            *s = '_';
}

static void user_name(cJSON *profiles, long id, char *out, size_t out_len) {
    cJSON *p;
    cJSON_ArrayForEach(p, profiles) {
        cJSON *pid = cJSON_GetObjectItem(p, "id");
        if (cJSON_IsNumber(pid) && id == pid->valuedouble) {
            cJSON *first = cJSON_GetObjectItem(p, "first_name");
            cJSON *last  = cJSON_GetObjectItem(p, "last_name");
            snprintf(out, out_len, "%s %s",
                     cJSON_IsString(first) ? first->valuestring : "?",
                     cJSON_IsString(last)  ? last->valuestring  : "?");
            return;
        }
    }
    snprintf(out, out_len, "id%ld", id);
}

static char *fetch_history(long peer_id, size_t *out_len) {
    char params[64];
    snprintf(params, sizeof params, "peer_id=%ld&count=200&extended=1", peer_id);

    cJSON *resp = vk_call("messages.getHistory", params);
    if (resp == NULL)
        return NULL;

    cJSON *items    = cJSON_GetObjectItem(resp, "items");
    cJSON *profiles = cJSON_GetObjectItem(resp, "profiles");

    char  *text = NULL;
    size_t len  = 0;
    FILE  *out  = open_memstream(&text, &len);
    if (out == NULL) {
        cJSON_Delete(resp);
        return NULL;
    }

    int n = cJSON_GetArraySize(items);
    for (int i = n-1; i >= 0; --i) {
        cJSON *m    = cJSON_GetArrayItem(items, i);
        cJSON *from = cJSON_GetObjectItem(m, "from_id");
        cJSON *date = cJSON_GetObjectItem(m, "date");
        cJSON *body = cJSON_GetObjectItem(m, "text");

        char who[DIALOG_NAME_LEN];
        long from_id = cJSON_IsNumber(from) ? from->valuedouble : 0;
        if (from_id < 0)
            snprintf(who, sizeof who, "группа");
        else
            user_name(profiles, from_id, who, sizeof who);

        char when[32] = "?";
        if (cJSON_IsNumber(date)) {
            time_t t = (time_t) date->valuedouble;
            strftime(when, sizeof when, "%d.%m %H:%M", localtime(&t));
        }

        fprintf(out, "[%s] %s: %s", when, who,
                cJSON_IsString(body) ? body->valuestring : "");

        cJSON *att;
        cJSON_ArrayForEach(att, cJSON_GetObjectItem(m, "attachments")) {
            cJSON *atype = cJSON_GetObjectItem(att, "type");
            if (!cJSON_IsString(atype))
                continue;

            if (strcmp(atype->valuestring, "photo") == 0) {
                cJSON *sizes = cJSON_GetObjectItem(
                                   cJSON_GetObjectItem(att, "photo"), "sizes");
                const char *best_url = NULL;
                double best_w = -1;
                cJSON *s;
                cJSON_ArrayForEach(s, sizes) {
                    cJSON *w = cJSON_GetObjectItem(s, "width");
                    cJSON *u = cJSON_GetObjectItem(s, "url");
                    if (cJSON_IsNumber(w) && cJSON_IsString(u) && w->valuedouble > best_w) {
                        best_w   = w->valuedouble;
                        best_url = u->valuestring;
                    }
                }
                fprintf(out, " [фото] %s", best_url ? best_url : "?");
            } else {
                fprintf(out, " [%s]", atype->valuestring);
            }
        }
        fprintf(out, "\n");
    }

    fclose(out);
    cJSON_Delete(resp);
    *out_len = len;
    return text;
}

const char *dialogs_history(const char *name, size_t *len) {
    struct dialog *d = NULL;
    for (int i = 0; i < g_count; ++i)
        if (strcmp(g_dialogs[i].name, name) == 0) {
            d = &g_dialogs[i];
            break;
        }

    if (d == NULL)
        return NULL;

    time_t now = time(NULL);
    if (d->history == NULL || now - d->history_time > HISTORY_TTL) {
        size_t new_len;
        char *fresh = fetch_history(d->peer_id, &new_len);
        if (fresh != NULL) {
            free(d->history);
            d->history = fresh;
            d->history_len = new_len;
            d->history_time = now;
        }
    }

    *len = d->history_len;
    return d->history;
}

int dialogs_send(const char *name, const char *text)
{
    struct dialog *d = NULL;
    for (int i = 0; i < g_count; ++i)
        if (strcmp(g_dialogs[i].name, name) == 0) {
            d = &g_dialogs[i];
            break;
        }
    if (d == NULL)
        return -1;

    char *esc = vk_escape(text);
    if (esc == NULL)
        return -1;

    size_t plen = strlen(esc) + 64;
    char *params = malloc(plen);
    if (params == NULL) {
        free(esc);
        return -1;
    }

    snprintf(params, plen, "peer_id=%ld&random_id=%d&message=%s",
             d->peer_id, rand(), esc);

    cJSON *resp = vk_call("messages.send", params);
    free(esc);
    free(params);

    if (resp == NULL)
        return -1;
    cJSON_Delete(resp);

    d->history_time = 0;
    return 0;
}

int dialogs_load(void) {
    cJSON *resp = vk_call("messages.getConversations", "extended=1&count=200");
    if (resp == NULL)
        return -1;

    cJSON *items    = cJSON_GetObjectItem(resp, "items");
    cJSON *profiles = cJSON_GetObjectItem(resp, "profiles");
    g_count = 0;

    cJSON *it;
    cJSON_ArrayForEach(it, items) {
        if (g_count >= MAX_DIALOGS)
            break;

        cJSON *conv = cJSON_GetObjectItem(it, "conversation");
        cJSON *peer = cJSON_GetObjectItem(conv, "peer");
        cJSON *id   = cJSON_GetObjectItem(peer, "id");
        cJSON *type = cJSON_GetObjectItem(peer, "type");
        if (!cJSON_IsNumber(id) || !cJSON_IsString(type))
            continue;

        struct dialog *d = &g_dialogs[g_count];
        d->peer_id = id->valuedouble;

        if (strcmp(type->valuestring, "chat") == 0) {
            cJSON *title = cJSON_GetObjectItem(
                               cJSON_GetObjectItem(conv, "chat_settings"), "title");
            snprintf(d->name, sizeof d->name, "%s",
                     cJSON_IsString(title) ? title->valuestring : "chat");
        } else if (strcmp(type->valuestring, "user") == 0) {
            user_name(profiles, d->peer_id, d->name, sizeof d->name);
        } else {
            snprintf(d->name, sizeof d->name, "peer%ld", d->peer_id);
        }

        sanitize(d->name);
        g_count++;
    }

    cJSON_Delete(resp);
    return 0;
}

int dialogs_count(void) { return g_count; }

const struct dialog *dialogs_get(int i) {
    return (i >= 0 && i < g_count) ? &g_dialogs[i] : NULL;
}

const struct dialog *dialogs_find(const char *name) {
    for (int i = 0; i < g_count; ++i)
        if (strcmp(name, dialogs_get(i)->name) == 0)
            return &g_dialogs[i];
    return NULL;
}