#ifndef VK_FILE_SYSTEM_PROJECT_VK_API_H
#define VK_FILE_SYSTEM_PROJECT_VK_API_H

#include <cjson/cJSON.h>

int vk_init(const char *token_path);

cJSON *vk_call(const char *method_name, const char *params);

char *vk_escape(const char *s);

void vk_cleanup(void);

#endif //VK_FILE_SYSTEM_PROJECT_VK_API_H
