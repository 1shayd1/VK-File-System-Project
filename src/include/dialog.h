#ifndef VK_FILE_SYSTEM_PROJECT_DIALOG_H
#define VK_FILE_SYSTEM_PROJECT_DIALOG_H

#define MAX_DIALOGS     200
#define DIALOG_NAME_LEN 128

struct dialog {
    long peer_id;
    char name[DIALOG_NAME_LEN];
};

int dialogs_load(void);
int dialogs_count(void);
const struct dialog *dialogs_get(int i);
const struct dialog *dialogs_find(const char *name);

#endif //VK_FILE_SYSTEM_PROJECT_DIALOG_H
