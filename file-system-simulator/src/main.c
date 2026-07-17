#include "fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_LINE 512

static void print_prompt(void)
{
    printf("fs:%s$ ", fs_getcwd());
    fflush(stdout);
}

static void cmd_ls(char *arg)
{
    char *path = arg ? arg : ".";
    int count;
    char **entries = fs_readdir(path, &count);
    if (!entries)
    {
        printf("ls: cannot access '%s': No such directory\n", path);
        return;
    }
    for (int i = 0; i < count; i++)
    {
        char full[MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", path, entries[i]);
        inode_t st;
        if (fs_stat(full, &st) == 0)
            printf("%c %s\n", (st.type == FT_DIR) ? 'd' : 'f', entries[i]);
        else
            printf("? %s\n", entries[i]);
        free(entries[i]);
    }
    free(entries);
}

static void cmd_cat(char *path)
{
    int fd = fs_open(path, 0);
    if (fd < 0)
    {
        printf("cat: %s: No such file\n", path);
        return;
    }
    char buf[4096];
    ssize_t n;
    while ((n = fs_read(fd, buf, sizeof(buf))) > 0)
        printf("%.*s", (int)n, buf);
    printf("\n");
    fs_close(fd);
}

static void cmd_echo_write(char *text, char *path, int append)
{
    int fd;
    if (append)
        fd = fs_open(path, 0);
    else
    {
        if (fs_create(path) != 0 && fs_stat(path, &(inode_t){0}) != 0)
        {
            printf("echo: cannot create '%s'\n", path);
            return;
        }
        fd = fs_open(path, 0);
        if (fd >= 0)
            fs_lseek(fd, 0, 0);
    }
    if (fd < 0)
    {
        printf("echo: cannot open '%s'\n", path);
        return;
    }
    size_t len = strlen(text);
    if (text[0] == '"' && text[len - 1] == '"')
    {
        text[len - 1] = '\0';
        text++;
    }
    if (!append)
    {
        inode_t st;
        fs_stat(path, &st);
        (void)st;
    }
    else
    {
        inode_t st;
        fs_stat(path, &st);
        fs_lseek(fd, st.size, 0);
    }
    fs_write(fd, text, strlen(text));
    fs_write(fd, "\n", 1);
    fs_close(fd);
}

static void cmd_rm(char *path)
{
    if (fs_unlink(path) != 0)
        printf("rm: cannot remove '%s'\n", path);
}

static void cmd_stat(char *path)
{
    inode_t st;
    if (fs_stat(path, &st) != 0)
    {
        printf("stat: cannot stat '%s'\n", path);
        return;
    }
    printf("  File: %s\n", path);
    printf("  Type: %s\n", st.type == FT_DIR ? "directory" : "file");
    printf("  Size: %zu bytes\n", st.size);
    printf("  Permissions: %o\n", st.permissions);
    printf("  UID: %u  GID: %u\n", st.uid, st.gid);
    printf("  Links: %d\n", st.ref_count);
    printf("  Accessed: %s", ctime(&st.atime));
    printf("  Modified: %s", ctime(&st.mtime));
}

static void cmd_help(void)
{
    printf("File System Simulator Commands:\n");
    printf("  ls [path]         - List directory contents\n");
    printf("  cd <path>         - Change directory\n");
    printf("  pwd               - Print working directory\n");
    printf("  mkdir <path>      - Create directory\n");
    printf("  rmdir <path>      - Remove empty directory\n");
    printf("  touch <path>      - Create empty file\n");
    printf("  cat <path>        - Display file contents\n");
    printf("  echo text > path  - Write text to file (overwrite)\n");
    printf("  echo text >> path - Append text to file\n");
    printf("  rm <path>         - Delete file\n");
    printf("  stat <path>       - Show file/directory info\n");
    printf("  help              - Show this help\n");
    printf("  exit              - Exit simulator\n");
}

int main(void)
{
    fs_init();
    printf("File System Simulator v1.0\n");
    printf("Type 'help' for commands.\n\n");
    char line[MAX_LINE];
    while (1)
    {
        print_prompt();
        if (!fgets(line, sizeof(line), stdin))
        {
            printf("\n");
            break;
        }
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n')
            line[len - 1] = '\0';
        char *cmd = strtok(line, " \t");
        if (!cmd || cmd[0] == '#')
            continue;
        if (strcmp(cmd, "exit") == 0)
            break;
        else if (strcmp(cmd, "help") == 0)
            cmd_help();
        else if (strcmp(cmd, "pwd") == 0)
            printf("%s\n", fs_getcwd());
        else if (strcmp(cmd, "ls") == 0)
            cmd_ls(strtok(NULL, ""));
        else if (strcmp(cmd, "cd") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                arg = "/";
            if (fs_chdir(arg) != 0)
                printf("cd: %s: No such directory\n", arg);
        }
        else if (strcmp(cmd, "mkdir") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("mkdir: missing operand\n");
            else if (fs_mkdir(arg) != 0)
                printf("mkdir: cannot create '%s'\n", arg);
        }
        else if (strcmp(cmd, "rmdir") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("rmdir: missing operand\n");
            else if (fs_rmdir(arg) != 0)
                printf("rmdir: cannot remove '%s': Directory not empty or not found\n", arg);
        }
        else if (strcmp(cmd, "touch") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("touch: missing operand\n");
            else if (fs_create(arg) != 0)
                printf("touch: cannot create '%s'\n", arg);
        }
        else if (strcmp(cmd, "cat") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("cat: missing operand\n");
            else
                cmd_cat(arg);
        }
        else if (strcmp(cmd, "echo") == 0)
        {
            char *rest = strtok(NULL, "");
            if (!rest)
            {
                printf("\n");
                continue;
            }
            char *redir = strstr(rest, ">>");
            int append = 0;
            char *path;
            if (redir)
            {
                append = 1;
                *redir = '\0';
                path = redir + 2;
            }
            else
            {
                redir = strstr(rest, ">");
                if (redir)
                {
                    *redir = '\0';
                    path = redir + 1;
                }
                else
                {
                    printf("%s\n", rest);
                    continue;
                }
            }
            while (*path == ' ')
                path++;
            char *text = rest;
            while (*text == ' ')
                text++;
            size_t tlen = strlen(text);
            while (tlen > 0 && text[tlen - 1] == ' ')
                text[--tlen] = '\0';
            cmd_echo_write(text, path, append);
        }
        else if (strcmp(cmd, "rm") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("rm: missing operand\n");
            else
                cmd_rm(arg);
        }
        else if (strcmp(cmd, "stat") == 0)
        {
            char *arg = strtok(NULL, "");
            if (!arg)
                printf("stat: missing operand\n");
            else
                cmd_stat(arg);
        }
        else
        {
            printf("%s: command not found\n", cmd);
        }
    }
    fs_destroy();
    return 0;
}
