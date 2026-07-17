#include "fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>

static uint8_t disk[DISK_SIZE];
static uint32_t block_bitmap[NUM_BLOCKS / 32];
static inode_t inode_table[NUM_BLOCKS];
static int inode_bitmap[NUM_BLOCKS];
static file_descriptor_t fd_table[MAX_FILE_DESCRIPTORS];

static char cwd[MAX_PATH] = "/";

static int inode_count = 0;
static int next_inode_id = 0;

static void set_block_bit(int block)
{
    block_bitmap[block / 32] |= (1 << (block % 32));
}

static void clear_block_bit(int block)
{
    block_bitmap[block / 32] &= ~(1 << (block % 32));
}

static int is_block_free(int block)
{
    return !(block_bitmap[block / 32] & (1 << (block % 32)));
}

static int alloc_block(void)
{
    for (int i = 1; i < NUM_BLOCKS; i++)
    {
        if (is_block_free(i))
        {
            set_block_bit(i);
            return i;
        }
    }
    return -1;
}

static void free_block(int block)
{
    clear_block_bit(block);
    memset(&disk[block * BLOCK_SIZE], 0, BLOCK_SIZE);
}

static int alloc_inode(void)
{
    for (int i = 0; i < NUM_BLOCKS; i++)
    {
        if (!inode_bitmap[i])
        {
            inode_bitmap[i] = 1;
            memset(&inode_table[i], 0, sizeof(inode_t));
            inode_count++;
            return i;
        }
    }
    return -1;
}

static void free_inode(int id)
{
    inode_bitmap[id] = 0;
    memset(&inode_table[id], 0, sizeof(inode_t));
    inode_count--;
}

static char *strdup_safe(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (copy)
        memcpy(copy, s, len);
    return copy;
}

static void resolve_path(const char *path, char *resolved)
{
    if (path[0] == '/')
        strncpy(resolved, path, MAX_PATH - 1);
    else
    {
        strncpy(resolved, cwd, MAX_PATH - 1);
        strncat(resolved, "/", MAX_PATH - strlen(resolved) - 1);
        strncat(resolved, path, MAX_PATH - strlen(resolved) - 1);
    }
    resolved[MAX_PATH - 1] = '\0';
    char tmp[MAX_PATH];
    char *parts[MAX_PATH];
    int part_count = 0;
    char *p = resolved;
    char *result = tmp;
    result[0] = '\0';
    while (*p)
    {
        while (*p == '/')
            p++;
        if (*p == '\0')
            break;
        char *start = p;
        while (*p && *p != '/')
            p++;
        size_t len = p - start;
        if (len == 2 && strncmp(start, "..", 2) == 0)
        {
            if (part_count > 0)
                part_count--;
        }
        else if (len == 1 && strncmp(start, ".", 1) == 0)
        {
        }
        else
        {
            parts[part_count] = (char *)malloc(len + 1);
            strncpy(parts[part_count], start, len);
            parts[part_count][len] = '\0';
            part_count++;
        }
    }
    result[0] = '/';
    result[1] = '\0';
    for (int i = 0; i < part_count; i++)
    {
        strncat(result, parts[i], MAX_PATH - strlen(result) - 1);
        if (i < part_count - 1)
            strncat(result, "/", MAX_PATH - strlen(result) - 1);
        free(parts[i]);
    }
    strncpy(resolved, result, MAX_PATH - 1);
}

static int find_inode_by_name(int dir_inode_id, const char *name, int *child_id)
{
    inode_t *dir = &inode_table[dir_inode_id];
    if (dir->type != FT_DIR)
        return -1;
    int block_count = (dir->size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    for (int b = 0; b < block_count && b < INODE_BLOCKS; b++)
    {
        if (dir->blocks.direct_blocks[b] == 0)
            continue;
        uint32_t *entries = (uint32_t *)&disk[dir->blocks.direct_blocks[b] * BLOCK_SIZE];
        for (int i = 0; i < BLOCK_SIZE / (int)sizeof(uint32_t); i += 2)
        {
            if (entries[i] == 0)
                break;
            inode_t *child = &inode_table[entries[i]];
            if (strcmp(child->name, name) == 0)
            {
                *child_id = entries[i];
                return 0;
            }
        }
    }
    return -1;
}

static int add_entry_to_dir(int dir_inode_id, int child_inode_id)
{
    inode_t *dir = &inode_table[dir_inode_id];
    int block_count = (dir->size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    if (block_count == 0)
        block_count = 1;
    for (int b = 0; b < block_count && b < INODE_BLOCKS; b++)
    {
        if (dir->blocks.direct_blocks[b] == 0)
        {
            dir->blocks.direct_blocks[b] = alloc_block();
            if (dir->blocks.direct_blocks[b] == (uint32_t)-1)
                return -1;
        }
        uint32_t *entries = (uint32_t *)&disk[dir->blocks.direct_blocks[b] * BLOCK_SIZE];
        for (int i = 0; i < BLOCK_SIZE / (int)sizeof(uint32_t); i += 2)
        {
            if (entries[i] == 0)
            {
                entries[i] = child_inode_id;
                entries[i + 1] = 0;
                if ((i + 2) * (int)sizeof(uint32_t) > dir->size)
                    dir->size = (b * BLOCK_SIZE) + (i + 2) * sizeof(uint32_t);
                return 0;
            }
        }
    }
    return -1;
}

static int remove_entry_from_dir(int dir_inode_id, const char *name)
{
    inode_t *dir = &inode_table[dir_inode_id];
    int block_count = (dir->size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    for (int b = 0; b < block_count && b < INODE_BLOCKS; b++)
    {
        if (dir->blocks.direct_blocks[b] == 0)
            continue;
        uint32_t *entries = (uint32_t *)&disk[dir->blocks.direct_blocks[b] * BLOCK_SIZE];
        for (int i = 0; i < BLOCK_SIZE / (int)sizeof(uint32_t); i += 2)
        {
            if (entries[i] == 0)
                break;
            inode_t *child = &inode_table[entries[i]];
            if (strcmp(child->name, name) == 0)
            {
                entries[i] = 0;
                entries[i + 1] = 0;
                return 0;
            }
        }
    }
    return -1;
}

static int get_inode_by_path(const char *path)
{
    char resolved[MAX_PATH];
    resolve_path(path, resolved);
    if (strcmp(resolved, "/") == 0)
        return 0;
    int current = 0;
    char *p = resolved;
    if (*p == '/')
        p++;
    char name[MAX_FILENAME];
    while (*p)
    {
        char *start = p;
        while (*p && *p != '/')
            p++;
        size_t len = p - start;
        if (len >= MAX_FILENAME)
            len = MAX_FILENAME - 1;
        strncpy(name, start, len);
        name[len] = '\0';
        int child_id;
        if (find_inode_by_name(current, name, &child_id) != 0)
            return -1;
        current = child_id;
        if (*p == '/')
            p++;
    }
    return current;
}

static int create_entry(const char *path, file_type_t type)
{
    char resolved[MAX_PATH];
    resolve_path(path, resolved);
    char parent_path[MAX_PATH];
    char name[MAX_FILENAME];
    char *p = strrchr(resolved, '/');
    if (p == resolved)
    {
        strncpy(parent_path, "/", sizeof(parent_path));
        strncpy(name, resolved + 1, sizeof(name));
    }
    else
    {
        size_t len = p - resolved;
        strncpy(parent_path, resolved, len);
        parent_path[len] = '\0';
        strncpy(name, p + 1, sizeof(name));
    }
    int parent_id = get_inode_by_path(parent_path);
    if (parent_id < 0 || inode_table[parent_id].type != FT_DIR)
        return -1;
    int existing;
    if (find_inode_by_name(parent_id, name, &existing) == 0)
        return -1;
    int child_id = alloc_inode();
    if (child_id < 0)
        return -1;
    inode_t *child = &inode_table[child_id];
    strncpy(child->name, name, MAX_FILENAME - 1);
    child->type = type;
    child->size = 0;
    child->permissions = 0644;
    child->uid = 1000;
    child->gid = 1000;
    child->ref_count = 1;
    time_t now = time(NULL);
    child->atime = now;
    child->mtime = now;
    child->ctime = now;
    if (add_entry_to_dir(parent_id, child_id) != 0)
    {
        free_inode(child_id);
        return -1;
    }
    return 0;
}

void fs_init(void)
{
    memset(disk, 0, DISK_SIZE);
    memset(block_bitmap, 0, sizeof(block_bitmap));
    memset(inode_table, 0, sizeof(inode_table));
    memset(inode_bitmap, 0, sizeof(inode_bitmap));
    memset(fd_table, 0, sizeof(fd_table));
    set_block_bit(0);
    inode_bitmap[0] = 1;
    inode_count = 1;
    inode_t *root = &inode_table[0];
    strcpy(root->name, "/");
    root->type = FT_DIR;
    root->size = 0;
    root->permissions = 0755;
    root->uid = 0;
    root->gid = 0;
    root->ref_count = 1;
    time_t now = time(NULL);
    root->atime = now;
    root->mtime = now;
    root->ctime = now;
    strcpy(cwd, "/");
}

void fs_destroy(void)
{
    for (int i = 0; i < MAX_FILE_DESCRIPTORS; i++)
    {
        if (fd_table[i].used)
            fs_close(i);
    }
    memset(disk, 0, DISK_SIZE);
    memset(block_bitmap, 0, sizeof(block_bitmap));
    memset(inode_table, 0, sizeof(inode_table));
    memset(inode_bitmap, 0, sizeof(inode_bitmap));
}

int fs_open(const char *path, int flags)
{
    (void)flags;
    int inode_id = get_inode_by_path(path);
    if (inode_id < 0)
        return -1;
    int fd = -1;
    for (int i = 0; i < MAX_FILE_DESCRIPTORS; i++)
    {
        if (!fd_table[i].used)
        {
            fd = i;
            break;
        }
    }
    if (fd < 0)
        return -1;
    fd_table[fd].used = 1;
    fd_table[fd].offset = 0;
    fd_table[fd].inode = &inode_table[inode_id];
    fd_table[fd].flags = flags;
    return fd;
}

int fs_close(int fd)
{
    if (fd < 0 || fd >= MAX_FILE_DESCRIPTORS || !fd_table[fd].used)
        return -1;
    memset(&fd_table[fd], 0, sizeof(file_descriptor_t));
    return 0;
}

ssize_t fs_read(int fd, void *buf, size_t count)
{
    if (fd < 0 || fd >= MAX_FILE_DESCRIPTORS || !fd_table[fd].used)
        return -1;
    file_descriptor_t *f = &fd_table[fd];
    if (f->inode->type != FT_FILE)
        return -1;
    size_t available = (f->offset + count > f->inode->size) ? (f->inode->size - f->offset) : count;
    if (available == 0)
        return 0;
    size_t bytes_read = 0;
    while (bytes_read < available)
    {
        size_t block_idx = (f->offset + bytes_read) / BLOCK_SIZE;
        size_t block_off = (f->offset + bytes_read) % BLOCK_SIZE;
        if (block_idx >= INODE_BLOCKS || f->inode->blocks.direct_blocks[block_idx] == 0)
            break;
        size_t to_copy = BLOCK_SIZE - block_off;
        if (to_copy > available - bytes_read)
            to_copy = available - bytes_read;
        memcpy((char *)buf + bytes_read,
               &disk[f->inode->blocks.direct_blocks[block_idx] * BLOCK_SIZE + block_off],
               to_copy);
        bytes_read += to_copy;
    }
    f->offset += bytes_read;
    f->inode->atime = time(NULL);
    return bytes_read;
}

ssize_t fs_write(int fd, const void *buf, size_t count)
{
    if (fd < 0 || fd >= MAX_FILE_DESCRIPTORS || !fd_table[fd].used)
        return -1;
    file_descriptor_t *f = &fd_table[fd];
    if (f->inode->type != FT_FILE)
        return -1;
    size_t bytes_written = 0;
    while (bytes_written < count)
    {
        size_t block_idx = (f->offset + bytes_written) / BLOCK_SIZE;
        size_t block_off = (f->offset + bytes_written) % BLOCK_SIZE;
        if (block_idx >= INODE_BLOCKS)
            break;
        if (f->inode->blocks.direct_blocks[block_idx] == 0)
        {
            int b = alloc_block();
            if (b < 0)
                break;
            f->inode->blocks.direct_blocks[block_idx] = b;
        }
        size_t to_copy = BLOCK_SIZE - block_off;
        if (to_copy > count - bytes_written)
            to_copy = count - bytes_written;
        memcpy(&disk[f->inode->blocks.direct_blocks[block_idx] * BLOCK_SIZE + block_off],
               (const char *)buf + bytes_written, to_copy);
        bytes_written += to_copy;
    }
    f->offset += bytes_written;
    if (f->offset > f->inode->size)
        f->inode->size = f->offset;
    f->inode->mtime = time(NULL);
    return bytes_written;
}

off_t fs_lseek(int fd, off_t offset, int whence)
{
    if (fd < 0 || fd >= MAX_FILE_DESCRIPTORS || !fd_table[fd].used)
        return -1;
    file_descriptor_t *f = &fd_table[fd];
    off_t new_offset;
    switch (whence)
    {
    case 0:
        new_offset = offset;
        break;
    case 1:
        new_offset = f->offset + offset;
        break;
    case 2:
        new_offset = f->inode->size + offset;
        break;
    default:
        return -1;
    }
    if (new_offset < 0)
        new_offset = 0;
    f->offset = new_offset;
    return f->offset;
}

int fs_mkdir(const char *path)
{
    return create_entry(path, FT_DIR);
}

int fs_rmdir(const char *path)
{
    int inode_id = get_inode_by_path(path);
    if (inode_id < 0 || inode_table[inode_id].type != FT_DIR)
        return -1;
    if (inode_id == 0)
        return -1;
    if (inode_table[inode_id].size > 0)
        return -1;
    char resolved[MAX_PATH];
    resolve_path(path, resolved);
    char parent_path[MAX_PATH];
    char name[MAX_FILENAME];
    char *p = strrchr(resolved, '/');
    if (p == resolved)
    {
        strcpy(parent_path, "/");
        strcpy(name, resolved + 1);
    }
    else
    {
        size_t len = p - resolved;
        strncpy(parent_path, resolved, len);
        parent_path[len] = '\0';
        strcpy(name, p + 1);
    }
    int parent_id = get_inode_by_path(parent_path);
    if (parent_id < 0)
        return -1;
    remove_entry_from_dir(parent_id, name);
    free_inode(inode_id);
    return 0;
}

int fs_create(const char *path)
{
    return create_entry(path, FT_FILE);
}

int fs_unlink(const char *path)
{
    int inode_id = get_inode_by_path(path);
    if (inode_id < 0 || inode_table[inode_id].type != FT_FILE)
        return -1;
    char resolved[MAX_PATH];
    resolve_path(path, resolved);
    char parent_path[MAX_PATH];
    char name[MAX_FILENAME];
    char *p = strrchr(resolved, '/');
    if (p == resolved)
    {
        strcpy(parent_path, "/");
        strcpy(name, resolved + 1);
    }
    else
    {
        size_t len = p - resolved;
        strncpy(parent_path, resolved, len);
        parent_path[len] = '\0';
        strcpy(name, p + 1);
    }
    int parent_id = get_inode_by_path(parent_path);
    if (parent_id < 0)
        return -1;
    inode_t *inode = &inode_table[inode_id];
    for (int i = 0; i < INODE_BLOCKS; i++)
    {
        if (inode->blocks.direct_blocks[i])
            free_block(inode->blocks.direct_blocks[i]);
    }
    remove_entry_from_dir(parent_id, name);
    free_inode(inode_id);
    return 0;
}

int fs_rename(const char *oldpath, const char *newpath)
{
    int inode_id = get_inode_by_path(oldpath);
    if (inode_id < 0)
        return -1;
    char resolved_old[MAX_PATH], resolved_new[MAX_PATH];
    resolve_path(oldpath, resolved_old);
    resolve_path(newpath, resolved_new);
    char old_parent[MAX_PATH], new_parent[MAX_PATH];
    char old_name[MAX_FILENAME], new_name[MAX_FILENAME];
    char *p = strrchr(resolved_old, '/');
    if (p == resolved_old)
    {
        strcpy(old_parent, "/");
        strcpy(old_name, resolved_old + 1);
    }
    else
    {
        size_t len = p - resolved_old;
        strncpy(old_parent, resolved_old, len);
        old_parent[len] = '\0';
        strcpy(old_name, p + 1);
    }
    p = strrchr(resolved_new, '/');
    if (p == resolved_new)
    {
        strcpy(new_parent, "/");
        strcpy(new_name, resolved_new + 1);
    }
    else
    {
        size_t len = p - resolved_new;
        strncpy(new_parent, resolved_new, len);
        new_parent[len] = '\0';
        strcpy(new_name, p + 1);
    }
    int old_pid = get_inode_by_path(old_parent);
    int new_pid = get_inode_by_path(new_parent);
    if (old_pid < 0 || new_pid < 0)
        return -1;
    int existing;
    if (find_inode_by_name(new_pid, new_name, &existing) == 0)
        return -1;
    strncpy(inode_table[inode_id].name, new_name, MAX_FILENAME - 1);
    remove_entry_from_dir(old_pid, old_name);
    add_entry_to_dir(new_pid, inode_id);
    return 0;
}

int fs_stat(const char *path, inode_t *statbuf)
{
    int inode_id = get_inode_by_path(path);
    if (inode_id < 0)
        return -1;
    *statbuf = inode_table[inode_id];
    return 0;
}

char **fs_readdir(const char *path, int *count)
{
    int inode_id = get_inode_by_path(path);
    if (inode_id < 0 || inode_table[inode_id].type != FT_DIR)
    {
        *count = 0;
        return NULL;
    }
    inode_t *dir = &inode_table[inode_id];
    int max_entries = MAX_CHILDREN;
    char **entries = (char **)calloc(max_entries + 1, sizeof(char *));
    int idx = 0;
    int block_count = (dir->size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    for (int b = 0; b < block_count && b < INODE_BLOCKS; b++)
    {
        if (dir->blocks.direct_blocks[b] == 0)
            continue;
        uint32_t *data = (uint32_t *)&disk[dir->blocks.direct_blocks[b] * BLOCK_SIZE];
        for (int i = 0; i < BLOCK_SIZE / (int)sizeof(uint32_t); i += 2)
        {
            if (data[i] == 0)
                break;
            entries[idx] = strdup_safe(inode_table[data[i]].name);
            idx++;
            if (idx >= max_entries)
            {
                entries[idx] = NULL;
                *count = idx;
                return entries;
            }
        }
    }
    entries[idx] = NULL;
    *count = idx;
    return entries;
}

int fs_chdir(const char *path)
{
    char resolved[MAX_PATH];
    resolve_path(path, resolved);
    int inode_id = get_inode_by_path(resolved);
    if (inode_id < 0 || inode_table[inode_id].type != FT_DIR)
        return -1;
    strncpy(cwd, resolved, MAX_PATH - 1);
    return 0;
}

char *fs_getcwd(void)
{
    return cwd;
}
