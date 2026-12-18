#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vk_api.h"
#include "wall.h"

static long g_group_id = 0;

int wall_init(void) {
    cJSON *resp = vk_call("groups.getById", "");
    if (resp == NULL)
        return -1;

    cJSON *first = cJSON_GetArrayItem(cJSON_GetObjectItem(resp, "groups"), 0);
    cJSON *id    = cJSON_GetObjectItem(first, "id");
    if (cJSON_IsNumber(id))
        g_group_id = (long) id->valuedouble;

    cJSON_Delete(resp);
    return g_group_id > 0 ? 0 : -1;
}

int wall_post(const char *text) {
    char *esc = vk_escape(text);
    if (esc == NULL)
        return -1;

    size_t plen = strlen(esc) + 64;
    char *params = malloc(plen);
    if (params == NULL) {
        free(esc);
        return -1;
    }
    snprintf(params, plen, "owner_id=-%ld&from_group=1&message=%s", g_group_id, esc);

    cJSON *resp = vk_call("wall.post", params);
    free(esc);
    free(params);

    if (resp == NULL)
        return -1;
    cJSON_Delete(resp);
    return 0;
}
