#include "executor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>

static int is_builtin(const char *cmd)
{
    return (strcmp(cmd, "cd") == 0 || strcmp(cmd, "exit") == 0 ||
            strcmp(cmd, "echo") == 0 || strcmp(cmd, "pwd") == 0 ||
            strcmp(cmd, "help") == 0);
}

static int exec_builtin(command_t *cmd)
{
    if (strcmp(cmd->args[0], "exit") == 0)
    {
        int status = (cmd->arg_count > 1) ? atoi(cmd->args[1]) : 0;
        exit(status);
    }
    if (strcmp(cmd->args[0], "cd") == 0)
    {
        const char *path = cmd->args[1] ? cmd->args[1] : getenv("HOME");
        if (!path)
            path = "/";
        if (chdir(path) != 0)
            perror("cd");
        return 1;
    }
    if (strcmp(cmd->args[0], "pwd") == 0)
    {
        char cwd[1024];
        if (getcwd(cwd, sizeof(cwd)))
            printf("%s\n", cwd);
        return 1;
    }
    if (strcmp(cmd->args[0], "echo") == 0)
    {
        for (int i = 1; i < cmd->arg_count; i++)
        {
            if (i > 1)
                putchar(' ');
            printf("%s", cmd->args[i]);
        }
        putchar('\n');
        return 1;
    }
    if (strcmp(cmd->args[0], "help") == 0)
    {
        printf("Built-in commands:\n");
        printf("  cd [dir]   - Change directory\n");
        printf("  exit [n]   - Exit shell with status n\n");
        printf("  echo [...]  - Print arguments\n");
        printf("  pwd        - Print working directory\n");
        printf("  help       - Show this help\n");
        return 1;
    }
    return 0;
}

static int setup_redirection(command_t *cmd)
{
    if (cmd->redir_in_type == REDIR_INPUT && cmd->redir_in_file)
    {
        int fd = open(cmd->redir_in_file, O_RDONLY);
        if (fd < 0)
        {
            perror("open input");
            return -1;
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
    if (cmd->redir_out_type == REDIR_OUTPUT && cmd->redir_out_file)
    {
        int fd = open(cmd->redir_out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0)
        {
            perror("open output");
            return -1;
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    if (cmd->redir_out_type == REDIR_APPEND && cmd->redir_out_file)
    {
        int fd = open(cmd->redir_out_file, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd < 0)
        {
            perror("open append");
            return -1;
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    return 0;
}

static int exec_external(command_t *cmd)
{
    pid_t pid = fork();
    if (pid == 0)
    {
        if (setup_redirection(cmd) < 0)
            _exit(1);
        execvp(cmd->args[0], cmd->args);
        perror("execvp");
        _exit(127);
    }
    else if (pid < 0)
    {
        perror("fork");
        return -1;
    }
    if (!cmd->background)
    {
        int status;
        waitpid(pid, &status, 0);
        return WEXITSTATUS(status);
    }
    printf("[%d] %d\n", cmd->background, pid);
    return 0;
}

int execute_pipeline(pipeline_t *pipeline)
{
    if (pipeline->cmd_count == 0)
        return 0;
    if (pipeline->cmd_count == 1)
    {
        command_t *cmd = &pipeline->commands[0];
        if (!cmd->args[0])
            return 0;
        if (is_builtin(cmd->args[0]))
            return exec_builtin(cmd);
        return exec_external(cmd);
    }
    int prev_pipe_fd[2] = {-1, -1};
    pid_t pids[MAX_COMMANDS];
    int pids_count = 0;
    for (int i = 0; i < pipeline->cmd_count; i++)
    {
        int pipe_fd[2] = {-1, -1};
        if (i < pipeline->cmd_count - 1)
        {
            if (pipe(pipe_fd) < 0)
            {
                perror("pipe");
                return -1;
            }
        }
        pid_t pid = fork();
        if (pid == 0)
        {
            if (prev_pipe_fd[0] != -1)
            {
                dup2(prev_pipe_fd[0], STDIN_FILENO);
                close(prev_pipe_fd[0]);
                close(prev_pipe_fd[1]);
            }
            if (pipe_fd[1] != -1)
            {
                dup2(pipe_fd[1], STDOUT_FILENO);
                close(pipe_fd[0]);
                close(pipe_fd[1]);
            }
            setup_redirection(&pipeline->commands[i]);
            command_t *cmd = &pipeline->commands[i];
            if (is_builtin(cmd->args[0]))
                _exit(exec_builtin(cmd));
            execvp(cmd->args[0], cmd->args);
            perror("execvp");
            _exit(127);
        }
        else if (pid < 0)
        {
            perror("fork");
            return -1;
        }
        else
        {
            pids[pids_count++] = pid;
            if (prev_pipe_fd[0] != -1)
            {
                close(prev_pipe_fd[0]);
                close(prev_pipe_fd[1]);
            }
            prev_pipe_fd[0] = pipe_fd[0];
            prev_pipe_fd[1] = pipe_fd[1];
        }
    }
    if (prev_pipe_fd[0] != -1)
    {
        close(prev_pipe_fd[0]);
        close(prev_pipe_fd[1]);
    }
    int last_status = 0;
    for (int i = 0; i < pids_count; i++)
    {
        int status;
        waitpid(pids[i], &status, 0);
        if (i == pids_count - 1)
            last_status = WEXITSTATUS(status);
    }
    return last_status;
}
