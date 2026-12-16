#include <stdio.h>
#include <stdlib.h>
#include "vk_api.h"

int main(void) {
    char path[512];
    snprintf(path, sizeof path, "%s/.config/vkfs/group_token", getenv("HOME"));

    if (vk_init(path) != 0) {
        fprintf(stderr, "не удалось прочитать токен из %s\n", path);
        return 1;
    }

    cJSON *resp = vk_call("groups.getById", "");
    if (resp == NULL) {
        vk_cleanup();
        return 1;
    }

    cJSON *groups = cJSON_GetObjectItem(resp, "groups");
    cJSON *first  = cJSON_GetArrayItem(groups, 0);
    cJSON *id     = cJSON_GetObjectItem(first, "id");
    cJSON *name   = cJSON_GetObjectItem(first, "name");

    printf("Группа: %s (id %d)\n", name->valuestring, id->valueint);

    cJSON_Delete(resp);
    vk_cleanup();
    return 0;
}