#ifndef CLI_H
#define CLI_H

#include "net/client_state.h"
#include <stddef.h>

typedef struct {
    char *prompt;
    int running;
    client_state_t *client_state;
    int connected;
} cli_t;

int cli_init(cli_t *cli, const char *name);
int cli_run(cli_t *cli);
void cli_cleanup(cli_t *cli);
void cli_print_help(void);
int cli_process_command(cli_t *cli, const char *line);

#endif // CLI_H

