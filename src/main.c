#define FUSE_USE_VERSION 31

#include <fuse.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>

static const char *test_path = "/test.txt";
static const char *root_path = "/";
static const char *test_text = "VK FS works!\n";

static int vkfs_getattr(const char *path, struct stat *st,
                        struct fuse_file_info *fi)
{
    (void) fi;
    memset(st, 0, sizeof(*st));

    if (strcmp(path, root_path) == 0) {
        st->st_mode = S_IFDIR | 0755;
        st->st_nlink = 2;
        return 0;
    }

    if (strcmp(path, test_path) == 0) {
        st->st_mode = S_IFREG | 0444;
        st->st_nlink = 1;
        st->st_size = strlen(test_text);
        return 0;
    }

    return -ENOENT;
}

static int vkfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                        off_t offset, struct fuse_file_info *fi,
                        enum fuse_readdir_flags flags)
{
    (void) offset; (void) fi; (void) flags;

    if (strcmp(path, root_path) != 0) {
        return -ENOENT;
    }

    filler(buf, ".", NULL, 0, FUSE_FILL_DIR_DEFAULTS);
    filler(buf, "..", NULL, 0, FUSE_FILL_DIR_DEFAULTS);
    filler(buf, &test_path[1], NULL, 0, FUSE_FILL_DIR_DEFAULTS);

    return 0;
}

static int vkfs_read(const char *path, char *buf, size_t size, off_t offset,
                     struct fuse_file_info *fi)
{
    (void) fi;

    if (strcmp(path, test_path) != 0) {
        return -ENOENT;
    }

    size_t len = strlen(test_text);

    if ((size_t)offset >= len) {
        return 0;
    }

    if ((size_t)offset + size > len) {
        size = len - offset;
    }

    memcpy(buf, &test_text[offset], size);

    return  size;
}

static const struct fuse_operations vkfs_ops = {
    .getattr = vkfs_getattr,
    .readdir = vkfs_readdir,
    .read    = vkfs_read,
};

int main(int argc, char *argv[])
{
    return fuse_main(argc, argv, &vkfs_ops, NULL);
}