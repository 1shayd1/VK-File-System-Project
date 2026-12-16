#include <stdio.h>
#include <string.h>
#include "vk_api.h"
#include "dialog.h"

static struct dialog g_dialogs[MAX_DIALOGS];
static int g_count = 0;

//Заменяем плохие символы в названии диалога
static void sanitize(char *s) {
    for (; *s != '\0'; s++)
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
    for (int i = 0; i < g_count; i++)
        if (strcmp(name, dialogs_get(i)->name) == 0)
            return &g_dialogs[i];
    return NULL;
}