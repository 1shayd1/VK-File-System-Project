#ifndef VK_FILE_SYSTEM_PROJECT_VK_API_H
#define VK_FILE_SYSTEM_PROJECT_VK_API_H

#include <cjson/cJSON.h>

int vk_init(const char *token_path);

cJSON *vk_call(const char *method_name, const char *params);

char *vk_escape(const char *s);

char *vk_download(const char *url, size_t *len);

cJSON *vk_upload(const char *url, const char *field, const char *filename,
                 const char *data, size_t len);

void vk_cleanup(void);

#endif //VK_FILE_SYSTEM_PROJECT_VK_API_H
