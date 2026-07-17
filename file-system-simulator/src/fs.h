#ifndef FS_H
#define FS_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define BLOCK_SIZE 512
#define NUM_BLOCKS 4096
#define DISK_SIZE (BLOCK_SIZE * NUM_BLOCKS)
#define MAX_FILENAME 56
#define MAX_PATH 256
#define MAX_FILE_DESCRIPTORS 64
#define MAX_CHILDREN 128
#define INODE_BLOCKS 4

typedef enum { FT_FILE, FT_DIR } file_type_t;

typedef struct
{
    uint32_t direct_blocks[INODE_BLOCKS];
    uint32_t indirect_block;
} block_ptr_t;

typedef struct
{
    char name[MAX_FILENAME];
    file_type_t type;
    size_t size;
    int permissions;
    uint32_t uid;
    uint32_t gid;
    block_ptr_t blocks;
    int ref_count;
    time_t atime;
    time_t mtime;
    time_t ctime;
} inode_t;

typedef struct
{
    int used;
    int offset;
    inode_t *inode;
    int flags;
} file_descriptor_t;

void fs_init(void);
void fs_destroy(void);

int fs_open(const char *path, int flags);
int fs_close(int fd);
ssize_t fs_read(int fd, void *buf, size_t count);
ssize_t fs_write(int fd, const void *buf, size_t count);
off_t fs_lseek(int fd, off_t offset, int whence);

int fs_mkdir(const char *path);
int fs_rmdir(const char *path);
int fs_create(const char *path);
int fs_unlink(const char *path);
int fs_rename(const char *oldpath, const char *newpath);

int fs_stat(const char *path, inode_t *statbuf);
char **fs_readdir(const char *path, int *count);
int fs_chdir(const char *path);
char *fs_getcwd(void);

#endif
