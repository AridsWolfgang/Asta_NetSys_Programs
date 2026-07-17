#ifndef PARSER_H
#define PARSER_H

#define MAX_TOKENS 128
#define MAX_ARGS 64
#define MAX_COMMANDS 16

typedef enum
{
    REDIR_NONE,
    REDIR_INPUT,
    REDIR_OUTPUT,
    REDIR_APPEND
} redir_type_t;

typedef struct
{
    char *args[MAX_ARGS];
    int arg_count;
    redir_type_t redir_in_type;
    char *redir_in_file;
    redir_type_t redir_out_type;
    char *redir_out_file;
    int background;
} command_t;

typedef struct
{
    command_t commands[MAX_COMMANDS];
    int cmd_count;
} pipeline_t;

void parse_line(const char *line, pipeline_t *pipeline);
void free_pipeline(pipeline_t *pipeline);

#endif
