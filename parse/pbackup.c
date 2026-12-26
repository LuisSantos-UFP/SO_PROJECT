#include "header.h"
#include <sys/stat.h>
#include <pthread.h>
#include <semaphore.h>
#include <dirent.h>
#include <errno.h>
#include <sys/types.h>

#define MAX_THREADS 64
#define BUF_SIZE 16

typedef struct {
    char *items[BUF_SIZE];
    int in;
    int out;
    pthread_mutex_t mutex;
    sem_t empty;
    sem_t full;
} Buffer;

typedef struct {
    const char *source;
    const char *destination;
    int n_threads;
    struct stat dest_info;
    Buffer buffer;
} BackupJob;


static void lock_buffer(pthread_mutex_t *m) { /* funcoes para testar o erro durante o uso dos mutex*/
    int err = pthread_mutex_lock(m);
    if (err != 0) { fprintf(stderr, "pbackup: mutex_lock: %s\n", strerror(err)); }
}

static void unlock_buffer(pthread_mutex_t *m) {
    int err = pthread_mutex_unlock(m);
    if (err != 0) { fprintf(stderr, "pbackup: mutex_unlock: %s\n", strerror(err)); }
}

static int buffer_init(Buffer *b) {
    b->in = 0;
    b->out = 0;
    int err = pthread_mutex_init(&b->mutex, NULL);
    if (err != 0) {
        fprintf(stderr, "pbackup: mutex: %s\n", strerror(err));
        return -1;
    }
    if (sem_init(&b->empty, 0, BUF_SIZE) == -1 || sem_init(&b->full, 0, 0) == -1) {
        perror("sem_init");
        return -1;
    }
    return 0;
}

static void buffer_in(Buffer *b, char *item) { /* escreve itens no buffer */
    if (sem_wait(&b->empty) == -1) { perror("sem_wait"); }  /* verifica se existe espaco */

    lock_buffer(&b->mutex);
    b->items[b->in] = item;
    b->in = (b->in + 1) % BUF_SIZE;
    unlock_buffer(&b->mutex);

    if (sem_post(&b->full) == -1) { perror("sem_post"); }  /* avisa a entrada de um item */
}

static char *buffer_out(Buffer *b) { /* tira itens do buffer e devolve-os */
    if (sem_wait(&b->full) == -1) { perror("sem_wait"); }  /* verifica se existe itens */

    lock_buffer(&b->mutex);
    char *item = b->items[b->out];
    b->out = (b->out + 1) % BUF_SIZE;
    unlock_buffer(&b->mutex);

    if (sem_post(&b->empty) == -1) { perror("sem_post"); }  /* avisa que foi retirado um item */
    return item;
}

static int make_dir(const char *path) {
    if (mkdir(path, 0755) == -1 && errno != EEXIST) {
        perror(path);
        return -1;
    }
    return 0;
}

static void scan_dir(BackupJob *job, const char *path) { /* similar a scan_dir e process do indexer*/
    DIR *dir = opendir(path);
    if (dir == NULL) {
        perror(path);
        return;
    }

    struct dirent *entry;
    for ( ; ; ) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) { break; }

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) { /* ignora '.' (a propria pasta) e '..' (a de pasta onde a pasta '.' esta inserida) */
            continue;
        }

        char full[4096];
        int n = snprintf(full, sizeof(full), "%s/%s", path, entry->d_name);
        if (n < 0 || (size_t)n >= sizeof(full)) {
            fprintf(stderr, "pbackup: path longer than expected\n");
            continue;
        }

        struct stat info;
        if (stat(full, &info) == -1) {
            perror(full);
            continue;
        }

        if (S_ISDIR(info.st_mode)) { /* encontra uma pasta*/
            if (info.st_dev == job->dest_info.st_dev && info.st_ino == job->dest_info.st_ino) { /* nao entrar na propria pasta destino */
                continue;
            }
            char target[4096];
            
            snprintf(target, sizeof(target), "%s%s", job->destination, full + strlen(job->source)); /* destino + a path que vem depois da origem */
            
            if (make_dir(target) == 0) {
                scan_dir(job, full); /* recursao, chama novamente a funcao para verificar o interior da pasta */
            }
        } else if (S_ISREG(info.st_mode)) {
            char *item = strdup(full);
            if (item == NULL) { perror("strdup"); continue; }
            buffer_in(&job->buffer, item);
        }
    }
    if (errno != 0) { perror("readdir"); }
    if (closedir(dir) == -1) { perror("closedir"); }
}

static void *produtor(void *arg) {
    BackupJob *job = arg;
    scan_dir(job, job->source);

    for (int i = 0; i < job->n_threads; i++) {
        buffer_in(&job->buffer, NULL);
    }
    return NULL;
}


void builtin_pbackup(CMD *cmd) {
    if (cmd->argv[1] == NULL || cmd->argv[2] == NULL ||
        cmd->argv[3] == NULL || cmd->argv[4] == NULL ||
        cmd->argv[5] != NULL || strcmp(cmd->argv[3], "-j") != 0) {
        fprintf(stderr, "pbackup: invalid arguments, try pbackup <source> <destination> -j <num_threads>\n");
        return;
    }
    const char *source = cmd->argv[1];
    const char *destination = cmd->argv[2];

    char *end;
    long n_threads = strtol(cmd->argv[4], &end, 10); /* exatamente igual ao indexer*/
    if (end == cmd->argv[4] || *end != '\0' || n_threads <= 0 || n_threads > MAX_THREADS) {
        fprintf(stderr, "pbackup: invalid number of threads: %s (1 to %d)\n", cmd->argv[4], MAX_THREADS);
        return;
    }

    struct stat info;
    if (stat(source, &info) == -1) {
        perror(source);
        return;
    }
    if (!S_ISDIR(info.st_mode)) {
        fprintf(stderr, "pbackup: %s is not a directory\n", source);
        return;
    }

    /* temporário, para testar */
    printf("source=%s destination=%s threads=%ld\n", source, destination, n_threads);
}