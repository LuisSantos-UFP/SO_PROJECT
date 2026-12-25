#include "header.h"
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>

#define MAX_THREADS 64
#define MAX_EXT 100
#define EXT_LEN 16

typedef struct {
    char nome[EXT_LEN];
    long quantidade;
} ExtInfo;

typedef struct {
    long ficheiros;
    long n_pastas;
    long bytes;
    ExtInfo ext[MAX_EXT]; /* array de extensoes */
    int n_ext; /* n de posicoes ocupadas no array */
} Stats;

typedef struct {
    char *raiz; /* copia do caminho */
    int n_threads;
    Stats stats;
} IndexJob;


static void add_pasta(IndexJob *job) {
    job->stats.n_pastas++;
}

static void add_extensao(Stats *s, const char *nome) {
    const char *ponto = strrchr(nome, '.'); /* ultimo '.' */

    if (ponto == NULL || ponto == nome || strlen(ponto) >= EXT_LEN) { /* ignora se não tiver ponto, se o ponto estiver no inicio ou se a extensao for muito grande */
        return;
    }
    for (int i = 0; i < s->n_ext; i++) { /* percorre as posicoes ocupadas no array de extensoes e procura se o ponto ja existe no array */
        if (strcmp(s->ext[i].nome, ponto) == 0) {
            s->ext[i].quantidade++;
            return;
        }
    }
    if (s->n_ext < MAX_EXT) { /* se o ponto nao existir e houver espaco adiciona */
        snprintf(s->ext[s->n_ext].nome, EXT_LEN, "%s", ponto);
        s->ext[s->n_ext].quantidade = 1;
        s->n_ext++;            
    }
}

static void add_ficheiro(IndexJob *job, const char *nome, long tamanho) {
    job->stats.ficheiros++;
    job->stats.bytes+=tamanho; 
    add_extensao(&job->stats, nome);
}

static void process(IndexJob *job, const char *pasta, const char *nome);

static void run(IndexJob *job, const char *path) {
    DIR *dir = opendir(path);

    if (dir == NULL) {
        perror(path);
        return;
    }

    struct dirent *entry;
    errno = 0;
    while ((entry = readdir(dir)) != NULL) {
        process(job, path, entry->d_name);
        errno = 0;
    }
    if (errno != 0) { perror("readdir"); }

    if (closedir(dir) == -1) { perror("closedir"); }
}

static void process(IndexJob *job, const char *pasta, const char *nome) {
    if (strcmp(nome, ".") == 0 || strcmp(nome, "..") == 0) { /* '.' e a propria pasta e '..' a de pasta onde a pasta '.' esta inserida */
        return;
    }

    char full[4096];
    int n = snprintf(full, sizeof(full), "%s/%s", pasta, nome);
    if (n < 0 || (size_t)n >= sizeof(full)) {
        fprintf(stderr, "indexer: path longer than expected\n");
        return;
    }

    struct stat info;
    if (stat(full, &info) == -1) {
        perror(full);
        return;
    }

    if (S_ISDIR(info.st_mode)) { /* pasta */
        add_pasta(job);
        run(job, full);
    } else if (S_ISREG(info.st_mode)) { /* ficheiro normal */
        add_ficheiro(job, nome, info.st_size);        
    }
}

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