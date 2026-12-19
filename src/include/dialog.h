#ifndef VK_FILE_SYSTEM_PROJECT_DIALOG_H
#define VK_FILE_SYSTEM_PROJECT_DIALOG_H

#define MAX_DIALOGS     200
#define DIALOG_NAME_LEN 128
#include <bits/types/time_t.h>
#include <time.h>

struct photo {
    char name[64];
    char *url;
};

struct dialog {
    long peer_id;
    char name[DIALOG_NAME_LEN];
    char *history;
    size_t history_len;
    time_t history_time;
    struct photo *photos;
    int num_photos;
};

int dialogs_load(void);
int dialogs_count(void);
const struct dialog *dialogs_get(int i);
const struct dialog *dialogs_find(const char *name);
const char *dialogs_history(const char *name, size_t *len);
int dialogs_send(const char *name, const char *text);
int dialogs_photo_count(const char *name);
const char *dialogs_photo_name(const char *name, int i);
const char *dialogs_photo_url(const char *name, const char *file);
int dialogs_send_photo(const char *name, const char *filename, const char *data, size_t len);

#endif //VK_FILE_SYSTEM_PROJECT_DIALOG_H
