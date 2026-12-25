#include "header.h"
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include <pthread.h>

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

typedef struct {
    IndexJob *job; /* dados partilhados entre todas as threads*/
    int id; /*id/n da thread*/
} Worker;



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

static void *t_worker(void *arg) {
    Worker *w = arg; /* vai buscar a struct das workers */

    DIR *dir = opendir(w->job->raiz); /* abre pasta inicial */
    if (dir == NULL) {
        perror(w->job->raiz);
        return NULL;
    }

    struct dirent *entry;
    int k = 0; /* contador da entry para selecionar a thread certa */
    errno = 0;
    while ((entry = readdir(dir)) != NULL) {
        if (k % w->job->n_threads == w->id) {
            process(w->job, w->job->raiz, entry->d_name);
        }
        k++;
        errno = 0;
    }
    if (errno != 0) { perror("readdir"); }
    if (closedir(dir) == -1) { perror("closedir"); }

    return NULL;
}

static void print_report(const IndexJob *job) {
    printf("\n--- Relatorio de %s ---\n", job->raiz);
    printf("files=%ld folders=%ld bytes=%ld\n", job->stats.ficheiros, job->stats.n_pastas, job->stats.bytes);

    for (int i = 0; i < job->stats.n_ext; i++) {
        printf("  %s: %ld\n", job->stats.ext[i].nome, job->stats.ext[i].quantidade);
    }
}

static void *t_boss(void *arg) {
    IndexJob *job = arg; /* vai buscar a struct com a info */

    pthread_t tid[MAX_THREADS];
    Worker workers[MAX_THREADS];
    int created = 0;

    for (int i = 0; i < job->n_threads; i++) {
        workers[i].job = job; /* dados partilhados */
        workers[i].id = i; /* num da thread */

        int err = pthread_create(&tid[i], NULL, t_worker, &workers[i]);
        if (err != 0) {
            fprintf(stderr, "indexer: pthread_create: %s\n", strerror(err));
            break;
        }
        created++;
    }

    
    for (int i = 0; i < created; i++) { /* ciclo de espera por todas as threads criadas */
        int err = pthread_join(tid[i], NULL);
        if (err != 0) {
            fprintf(stderr, "indexer: pthread_join: %s\n", strerror(err));
        }
    }

    print_report(job);

    free(job->raiz);
    free(job);
    return NULL;
}

void builtin_indexer(CMD *cmd) {
    const char *dir = cmd->argv[1];
    long n_threads = 1;
    if (dir == NULL) {
        fprintf(stderr, "Usage: indexer <dir> [-t <n_threads>]\n");
        return;
    }
    for (int i = 2; cmd->argv[i] != NULL; i++) {
        if (strcmp(cmd->argv[i], "-t") == 0) {
            if (cmd->argv[i + 1] == NULL) {
                fprintf(stderr, "indexer: missing value after -t\n");
                return;
            }
            char *end;
            n_threads = strtol(cmd->argv[i + 1], &end, 10);
            if (end == cmd->argv[i + 1] || *end != '\0' ||
                n_threads <= 0 || n_threads > MAX_THREADS) {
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

    printf("Indexing directory: %s (threads: %ld)\n", dir, n_threads);

    /* 1. reservar o pacote (calloc põe tudo a zero) */
    IndexJob *job = calloc(1, sizeof(IndexJob)); /* reserva 1 bloco vazio (com tudo a 0) do tamanho de IndexJob com o endereco guardado em job*/
    if (job == NULL) {
        perror("calloc");
        return;
    }

    job->raiz = strdup(dir);
    if (job->raiz == NULL) {
        perror("strdup");
        free(job);
        return;
    }
    job->n_threads = n_threads;

    pthread_t boss;
    int err = pthread_create(&boss, NULL, t_boss, job); /* cria a thread principal (boss) criadora e gestora das restantes threads*/
    if (err != 0) {
        fprintf(stderr, "indexer: pthread_create: %s\n", strerror(err));
        free(job->raiz);
        free(job);
        return;
    }

    err = pthread_detach(boss); /* não espera pela thread boss*/
    if (err != 0) {
        fprintf(stderr, "indexer: pthread_detach: %s\n", strerror(err));
    }
}