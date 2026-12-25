#include "header.h"
#include <pthread.h>

int main(void) {
    char *line;
    
    setup_signals();

    while (!shell_exit) {
        line = readline("msh$ ");
        
        // Trata o sinal EOF (Ctrl+D)
        if (line == NULL) {
            printf("\nExiting...\n");
            break;
        }
        
        // Adiciona à história caso a linha não esteja vazia
        if (*line) {
            add_history(line);
        }
        
        parse_line(line);
        execute_command_list(); 
        free_command_list();
        
        free(line); // Liberta a memória alocada por readline
    }
    
    clear_history();
    pthread_exit(NULL);
}