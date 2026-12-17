#ifndef VK_FILE_SYSTEM_PROJECT_DIALOG_H
#define VK_FILE_SYSTEM_PROJECT_DIALOG_H

#define MAX_DIALOGS     200
#define DIALOG_NAME_LEN 128
#include <bits/types/time_t.h>
#include <time.h>

struct dialog {
    long peer_id;
    char name[DIALOG_NAME_LEN];
    char *history;
    size_t history_len;
    time_t history_time;
};

int dialogs_load(void);
int dialogs_count(void);
const struct dialog *dialogs_get(int i);
const struct dialog *dialogs_find(const char *name);
const char *dialogs_history(const char *name, size_t *len);
int dialogs_send(const char *name, const char *text);

#endif //VK_FILE_SYSTEM_PROJECT_DIALOG_H
