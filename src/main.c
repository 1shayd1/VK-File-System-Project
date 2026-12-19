#define FUSE_USE_VERSION 31
#define MAX_PENDING 32

#include <fcntl.h>
#include <stdint.h>
#include <fuse.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include "vk_api.h"
#include "dialog.h"
#include "wall.h"

struct outbox {
    char   name[DIALOG_NAME_LEN];
    char  *data;
    size_t len;
    int    sent;
    int    to_wall;
    int is_download;
    int    is_photo;
    char   filename[128];
    char   path[512];
};

static struct outbox *g_pending[MAX_PENDING];

static int pending_add(struct outbox *ob) {
    for (int i = 0; i < MAX_PENDING; i++)
        if (g_pending[i] == NULL) {
            g_pending[i] = ob;
            return 0;
        }
    return -1;
}

static void pending_remove(struct outbox *ob) {
    for (int i = 0; i < MAX_PENDING; i++)
        if (g_pending[i] == ob)
            g_pending[i] = NULL;
}

static struct outbox *pending_find(const char *path) {
    for (int i = 0; i < MAX_PENDING; i++)
        if (g_pending[i] != NULL && strcmp(g_pending[i]->path, path) == 0)
            return g_pending[i];
    return NULL;
}

static int is_image(const char *file) {
    const char *dot = strrchr(file, '.');
    if (dot == NULL)
        return 0;
    return strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0
        || strcasecmp(dot, ".png") == 0 || strcasecmp(dot, ".gif") == 0;
}

static int parse_path(const char *path, char *name, size_t name_len, const char **file) {
    if (strncmp(path, "/messages/", 10) != 0)
        return 0;

    const char *rest  = path + 10;
    const char *slash = strchr(rest, '/');

    size_t n = slash ? (size_t)(slash - rest) : strlen(rest);
    if (n == 0 || n >= name_len)
        return 0;

    memcpy(name, rest, n);
    name[n] = '\0';

    *file = slash ? slash + 1 : NULL;
    return 1;
}

static int vkfs_getattr(const char *path, struct stat *st, struct fuse_file_info *fi) {

    (void) fi;
    memset(st, 0, sizeof(*st));

    struct outbox *pend = pending_find(path);
    if (pend != NULL) {
        st->st_mode  = S_IFREG | 0644;
        st->st_nlink = 1;
        st->st_size  = pend->len;
        return 0;
    }

    if (strcmp(path, "/") == 0 || strcmp(path, "/messages") == 0
        || strcmp(path, "/wall") == 0) {
        st->st_mode  = S_IFDIR | 0755;
        st->st_nlink = 2;
        return 0;
    }


    if (strcmp(path, "/wall/new.txt") == 0) {
        st->st_mode  = S_IFREG | 0644;
        st->st_nlink = 1;
        st->st_size  = 0;
        return 0;
    }

    char name[DIALOG_NAME_LEN];
    const char *file;
    if (parse_path(path, name, sizeof name, &file)) {
        if (dialogs_find(name) == NULL)
            return -ENOENT;

        if (file == NULL) {
            st->st_mode  = S_IFDIR | 0755;
            st->st_nlink = 2;
            return 0;
        }
        if (strcmp(file, "history.txt") == 0) {
            size_t len;
            if (dialogs_history(name, &len) == NULL)
                return -EIO;
            st->st_mode  = S_IFREG | 0444;
            st->st_nlink = 1;
            st->st_size  = len;
            return 0;
        }

        if (strcmp(file, "new.txt") == 0) {
            st->st_mode  = S_IFREG | 0644;
            st->st_nlink = 1;
            st->st_size  = 0;
            return 0;
        }

        if (strcmp(file, "photos") == 0) {
            st->st_mode  = S_IFDIR | 0755;
            st->st_nlink = 2;
            return 0;
        }
        if (strncmp(file, "photos/", 7) == 0) {
            const char *photo = file + 7;
            if (dialogs_photo_url(name, photo) == NULL)
                return -ENOENT;
            st->st_mode  = S_IFREG | 0444;
            st->st_nlink = 1;
            st->st_size  = 0;
            return 0;
        }
    }
    return -ENOENT;
}

static int vkfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                        off_t offset, struct fuse_file_info *fi,
                        enum fuse_readdir_flags flags) {

    (void) offset; (void) fi; (void) flags;
    int dialgos_number = dialogs_count();

    filler(buf, ".",  NULL, 0, FUSE_FILL_DIR_DEFAULTS);
    filler(buf, "..", NULL, 0, FUSE_FILL_DIR_DEFAULTS);

    if (strcmp(path, "/") == 0) {
        filler(buf, "messages", NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        filler(buf, "wall",     NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        return 0;
    }

    if (strcmp(path, "/messages") == 0) {
        for (int i = 0; i < dialgos_number; i++)
            filler(buf, dialogs_get(i)->name, NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        return 0;
    }

    if (strcmp(path, "/wall") == 0) {
        filler(buf, "new.txt", NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        return 0;
    }

    char name[DIALOG_NAME_LEN];
    const char *file;
    if (parse_path(path, name, sizeof name, &file) && file == NULL
        && dialogs_find(name) != NULL) {
        filler(buf, "history.txt" , NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        filler(buf, "new.txt",     NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        filler(buf, "photos", NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        return 0;
        }

    if (parse_path(path, name, sizeof name, &file) && file != NULL
        && strcmp(file, "photos") == 0) {
        int n = dialogs_photo_count(name);
        for (int i = 0; i < n; i++)
            filler(buf, dialogs_photo_name(name, i), NULL, 0, FUSE_FILL_DIR_DEFAULTS);
        return 0;
        }

    return -ENOENT;
}

static int vkfs_read(const char *path, char *buf, size_t size, off_t offset,
                     struct fuse_file_info *fi) {

    struct outbox *dl = (struct outbox *)fi->fh;
    if (dl != NULL && dl->is_download) {
        if ((size_t)offset >= dl->len)
            return 0;
        if ((size_t)offset + size > dl->len)
            size = dl->len - offset;
        memcpy(buf, dl->data + offset, size);
        return size;
    }

    if (strcmp(path, "/wall/new.txt") == 0)
        return 0;

    char name[DIALOG_NAME_LEN];
    const char *file;
    if (!parse_path(path, name, sizeof name, &file)
        || file == NULL)
        return -ENOENT;

    if (strcmp(file, "new.txt") == 0)
        return 0;

    if (strcmp(file, "history.txt") != 0) {
        return -ENOENT;
    }

    size_t len;
    const char *text = dialogs_history(name, &len);
    if (text == NULL)
        return -EIO;

    if ((size_t)offset >= len)
        return 0;

    if ((size_t)offset + size > len)
        size = len - offset;

    memcpy(buf, text + offset, size);
    return size;
}

static int vkfs_open(const char *path, struct fuse_file_info *fi) {

    if (strcmp(path, "/wall/new.txt") == 0) {
        if ((fi->flags & O_ACCMODE) == O_RDONLY)
            return 0;
        struct outbox *ob = calloc(1, sizeof *ob);
        if (ob == NULL)
            return -ENOMEM;
        ob->to_wall = 1;
        fi->fh = (uintptr_t) ob;
        return 0;
    }

    char name[DIALOG_NAME_LEN];
    const char *file;
    if (!parse_path(path, name, sizeof name, &file) || file == NULL
        || dialogs_find(name) == NULL)
        return -ENOENT;

    if (strncmp(file, "photos/", 7) == 0) {
        if ((fi->flags & O_ACCMODE) != O_RDONLY)
            return -EACCES;

        const char *url = dialogs_photo_url(name, file + 7);
        if (url == NULL)
            return -ENOENT;

        struct outbox *ob = calloc(1, sizeof *ob);
        if (ob == NULL)
            return -ENOMEM;
        ob->data = vk_download(url, &ob->len);
        if (ob->data == NULL) {
            free(ob);
            return -EIO;
        }
        ob->is_download = 1;
        fi->fh = (uintptr_t) ob;
        fi->direct_io = 1;
        return 0;
    }

    if (strcmp(file, "history.txt") == 0)
        return (fi->flags & O_ACCMODE) == O_RDONLY ? 0 : -EACCES;

    if (strcmp(file, "new.txt") == 0) {
        if ((fi->flags & O_ACCMODE) == O_RDONLY)
            return 0;
        struct outbox *ob = calloc(1, sizeof *ob);
        if (ob == NULL)
            return -ENOMEM;
        snprintf(ob->name, sizeof ob->name, "%s", name);
        fi->fh = (uintptr_t) ob;
        return 0;
    }
    return -ENOENT;
}

static int vkfs_truncate(const char *path, off_t size, struct fuse_file_info *fi) {
    (void) path; (void) size; (void) fi;
    return 0;
}

static int vkfs_write(const char *path, const char *buf, size_t size,
                      off_t offset, struct fuse_file_info *fi) {
    (void) path;
    struct outbox *ob = (struct outbox *) fi->fh;
    if (ob == NULL)
        return -EACCES;

    size_t end = offset + size;
    if (end > ob->len) {
        char *grown = realloc(ob->data, end + 1);
        if (grown == NULL)
            return -ENOMEM;
        ob->data = grown;
        ob->len  = end;
        ob->data[end] = '\0';
    }
    memcpy(ob->data + offset, buf, size);
    return size;
}

static int vkfs_flush(const char *path, struct fuse_file_info *fi) {
    (void) path;
    struct outbox *ob = (struct outbox *) fi->fh;
    if (ob == NULL || ob->is_download || ob->sent || ob->len == 0)
        return 0;

    if (ob->is_photo) {
        ob->sent = 1;
        return dialogs_send_photo(ob->name, ob->filename, ob->data, ob->len) == 0 ? 0 : -EIO;
    }

    while (ob->len > 0 && ob->data[ob->len - 1] == '\n')
        ob->data[--ob->len] = '\0';

    ob->sent = 1;
    if (ob->len == 0)
        return 0;
    int rc = ob->to_wall ? wall_post(ob->data)
                         : dialogs_send(ob->name, ob->data);
    return rc == 0 ? 0 : -EIO;
}

static int vkfs_release(const char *path, struct fuse_file_info *fi) {
    (void) path;
    struct outbox *ob = (struct outbox *) fi->fh;
    if (ob != NULL) {
        pending_remove(ob);
        free(ob->data);
        free(ob);
        fi->fh = 0;
    }
    return 0;
}

static int vkfs_create(const char *path, mode_t mode, struct fuse_file_info *fi) {
    (void) mode;
    char name[DIALOG_NAME_LEN];
    const char *file;
    if (!parse_path(path, name, sizeof name, &file) || file == NULL
        || strchr(file, '/') != NULL || dialogs_find(name) == NULL)
        return -EACCES;
    if (!is_image(file))
        return -EACCES;

    struct outbox *ob = calloc(1, sizeof *ob);
    if (ob == NULL)
        return -ENOMEM;
    snprintf(ob->name,     sizeof ob->name,     "%s", name);
    snprintf(ob->filename, sizeof ob->filename, "%s", file);
    snprintf(ob->path,     sizeof ob->path,     "%s", path);
    ob->is_photo = 1;

    if (pending_add(ob) != 0) {
        free(ob);
        return -EMFILE;
    }
    fi->fh = (uintptr_t) ob;
    return 0;
}

static const struct fuse_operations vkfs_ops = {
    .getattr = vkfs_getattr,
    .readdir = vkfs_readdir,
    .read = vkfs_read,
    .open     = vkfs_open,
    .truncate = vkfs_truncate,
    .write    = vkfs_write,
    .flush    = vkfs_flush,
    .release  = vkfs_release,
    .create   = vkfs_create,
};

int main(int argc, char *argv[]) {
    char path[512];
    snprintf(path, sizeof path, "%s/.config/vkfs/group_token", getenv("HOME"));

    if (vk_init(path) != 0) {
        fprintf(stderr, "vkfs: не удалось прочитать токен из %s\n", path);
        return 1;
    }
    if (dialogs_load() != 0) {
        fprintf(stderr, "vkfs: не удалось загрузить диалоги\n");
        vk_cleanup();
        return 1;
    }

    if (wall_init() != 0) {
        fprintf(stderr, "vkfs: не удалось узнать ID группы\n");
        vk_cleanup();
        return 1;
    }

    int ret = fuse_main(argc, argv, &vkfs_ops, NULL);
    vk_cleanup();
    return ret;
}