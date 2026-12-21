/*
 *  header.h
 *  parse
 *
 *  Created by Pedro Sobral on 06/10/26.
 *
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>

#define MAXARGS 10

typedef struct command {
    char *name;
    char *argv[MAXARGS];
    char *infile;
    char *outfile;
    char *errfile;
    struct command *next;
    int background;
    int append;
} CMD;

extern CMD *command_list;
extern int shell_exit;

CMD *insert_command();
void free_command_list();
void print_command_list();
void execute_command_list(void);
void execute_simple(CMD *);
void parse_line(char *);
<<<<<<< HEAD
void setup_signals(void);
void builtin_indexer(CMD *cmd);
=======
void setup_signals(void);
>>>>>>> bb831988208e1307e54afa6be29cd0577c785306
