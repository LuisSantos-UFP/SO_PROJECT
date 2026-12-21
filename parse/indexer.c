#include "header.h"
#define MAX_THREADS 64

void builtin_indexer(CMD *cmd) {
    const char *directory = cmd->argv[1];
    long num_threads = 1;
    if (directory == NULL) {
        fprintf(stderr, "Usage: indexer <directory> [-t <num_threads>]\n");
        return;
    }
    for (int i = 2; cmd->argv[i] != NULL; i++) {
        if (strcmp(cmd->argv[i], "-t") == 0) {
            if (cmd->argv[i + 1] == NULL) {
                fprintf(stderr, "indexer: missing value after -t\n");
                return;
            }
            char *end;
            num_threads = strtol(cmd->argv[i + 1], &end, 10);
            if (end == cmd->argv[i + 1] || *end != '\0' ||
                num_threads <= 0 || num_threads > MAX_THREADS) {
                fprintf(stderr, "indexer: invalid number of threads: %s (1 to %d)\n",
                        cmd->argv[i + 1], MAX_THREADS);
                return;
            }
            i++;    /* salta o valor, já foi consumido */
        } else {
            fprintf(stderr, "indexer: unknown option: %s\n", cmd->argv[i]);
            return;
        }
    }

    printf("Indexing directory: %s (threads: %ld)\n", directory, num_threads);
}