#ifndef VK_FILE_SYSTEM_PROJECT_VK_API_H
#define VK_FILE_SYSTEM_PROJECT_VK_API_H

#include <cjson/cJSON.h>

int vk_init(const char *token_path);

// Возвращает поле "response" или NULL при ошибке
// Результат освобождает вызывающий через cJSON_Delete()
cJSON *vk_call(const char *method_name, const char *params);

void vk_cleanup(void);

#endif //VK_FILE_SYSTEM_PROJECT_VK_API_H
