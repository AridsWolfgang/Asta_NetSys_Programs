#include "parser.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

static char *strdup_safe(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (copy)
        memcpy(copy, s, len);
    return copy;
}

static void trim_leading(char **pos)
{
    while (**pos && isspace((unsigned char)**pos))
        (*pos)++;
}

static char *extract_token(char **pos)
{
    trim_leading(pos);
    if (**pos == '\0')
        return NULL;
    size_t len = 0;
    char *start = *pos;
    if (*start == '"' || *start == '\'')
    {
        char quote = *start;
        start++;
        (*pos)++;
        while (**pos && **pos != quote)
        {
            (*pos)++;
            len++;
        }
        if (**pos == quote)
            (*pos)++;
        char *token = (char *)malloc(len + 1);
        if (!token)
            return NULL;
        strncpy(token, start, len);
        token[len] = '\0';
        return token;
    }
    while (**pos && !isspace((unsigned char)**pos) && **pos != '|' && **pos != '<' && **pos != '>' && **pos != '&')
    {
        (*pos)++;
        len++;
    }
    char *token = (char *)malloc(len + 1);
    if (!token)
        return NULL;
    strncpy(token, start, len);
    token[len] = '\0';
    return token;
}

void parse_line(const char *line, pipeline_t *pipeline)
{
    memset(pipeline, 0, sizeof(*pipeline));
    char *buf = strdup_safe(line);
    if (!buf)
        return;
    char *pos = buf;
    command_t *cmd = &pipeline->commands[0];
    pipeline->cmd_count = 1;
    while (*pos)
    {
        trim_leading(&pos);
        if (*pos == '\0')
            break;
        if (*pos == '|')
        {
            pos++;
            pipeline->cmd_count++;
            cmd = &pipeline->commands[pipeline->cmd_count - 1];
            continue;
        }
        if (*pos == '<')
        {
            pos++;
            trim_leading(&pos);
            char *file = extract_token(&pos);
            if (file)
            {
                cmd->redir_in_type = REDIR_INPUT;
                cmd->redir_in_file = file;
            }
            continue;
        }
        if (*pos == '>')
        {
            pos++;
            if (*pos == '>')
            {
                pos++;
                trim_leading(&pos);
                char *file = extract_token(&pos);
                if (file)
                {
                    cmd->redir_out_type = REDIR_APPEND;
                    cmd->redir_out_file = file;
                }
            }
            else
            {
                trim_leading(&pos);
                char *file = extract_token(&pos);
                if (file)
                {
                    cmd->redir_out_type = REDIR_OUTPUT;
                    cmd->redir_out_file = file;
                }
            }
            continue;
        }
        if (*pos == '&')
        {
            pos++;
            cmd->background = 1;
            continue;
        }
        char *token = extract_token(&pos);
        if (token)
        {
            if (cmd->arg_count < MAX_ARGS - 1)
                cmd->args[cmd->arg_count++] = token;
            else
                free(token);
        }
    }
    cmd->args[cmd->arg_count] = NULL;
    free(buf);
}

void free_pipeline(pipeline_t *pipeline)
{
    for (int i = 0; i < pipeline->cmd_count; i++)
    {
        command_t *cmd = &pipeline->commands[i];
        for (int j = 0; j < cmd->arg_count; j++)
            free(cmd->args[j]);
        free(cmd->redir_in_file);
        free(cmd->redir_out_file);
    }
}
