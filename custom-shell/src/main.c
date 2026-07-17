#include "parser.h"
#include "executor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

#define MAX_LINE 4096

static void sigint_handler(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\n$ ", 3);
}

int main(void)
{
    signal(SIGINT, sigint_handler);
    char line[MAX_LINE];
    while (1)
    {
        printf("$ ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin))
        {
            printf("\n");
            break;
        }
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n')
            line[len - 1] = '\0';
        if (line[0] == '\0')
            continue;
        pipeline_t pipeline;
        parse_line(line, &pipeline);
        if (pipeline.commands[0].args[0] != NULL)
            execute_pipeline(&pipeline);
        free_pipeline(&pipeline);
    }
    return 0;
}
