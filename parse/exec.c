#include "header.h"
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <string.h>

int shell_exit = 0;

int is_builtin(CMD *cmd) {
    if (cmd == NULL || cmd->name == NULL) {  return 0; }
<<<<<<< HEAD
    if (strcmp(cmd->name, "cd") == 0 || strcmp(cmd->name, "pwd") == 0 || strcmp(cmd->name, "echo") == 0 || strcmp(cmd->name, "exit") == 0 || strcmp(cmd->name, "help") == 0 || strcmp(cmd->name, "history") == 0 || strcmp(cmd->name, "indexer") == 0) {
=======
    if (strcmp(cmd->name, "cd") == 0 || strcmp(cmd->name, "pwd") == 0 || strcmp(cmd->name, "echo") == 0 || strcmp(cmd->name, "exit") == 0 || strcmp(cmd->name, "help") == 0 || strcmp(cmd->name, "history") == 0) {
>>>>>>> bb831988208e1307e54afa6be29cd0577c785306
        return 1;
    }
    return 0;
}

void builtin_pwd(void) {
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd() error");
    } else {
        printf("%s\n", cwd);
    
    }
}

void builtin_cd(CMD *cmd) {
    if (cmd == NULL) { return;}
    char *destino = cmd->argv[1];
    if (destino == NULL) {
        destino = getenv("HOME");
        if (destino == NULL) {
            fprintf(stderr, "cd: HOME not set\n");
            return;
        }
    }
    if (chdir(destino) != 0) { perror("cd failed"); }
    
}

void builtin_echo(CMD *cmd){
    if (cmd == NULL) { return; }
    for (int i = 1; cmd->argv[i] != NULL; i++) {
        if (i > 1) { printf(" "); }
        printf("%s", cmd->argv[i]);
    }
    printf("\n");
}

void builtin_history(void){
    HIST_ENTRY **h_list = history_list();

    if (h_list == NULL) { return; }
    for (int i = 0; h_list[i] != NULL; i++) {
        printf("%d: %s\n", i + history_base, h_list[i]->line);
    }

}

void builtin_exit(void) {
    shell_exit = 1;
}

void builtin_help(void) {
    printf("Available built-in commands:\n");
    printf("cd [directory] - Change the current directory to 'directory'.\n");
    printf("pwd - Print the current working directory.\n");
    printf("echo [text] - Print 'text' to the standard output.\n");
    printf("exit - Exit the shell.\n");
    printf("history - Show the list of previously entered commands.\n");
    printf("help - Display this help message.\n");
}


int run_builtin(CMD *cmd) {
    if (cmd == NULL || cmd->name == NULL) { return -1; }
    if (strcmp(cmd->name, "cd") == 0) {
        builtin_cd(cmd);
        return 0;
    } else if (strcmp(cmd->name, "pwd") == 0) {
        builtin_pwd();
        return 0;
    } else if (strcmp(cmd->name, "echo") == 0) {
        builtin_echo(cmd);
        return 0;
    } else if (strcmp(cmd->name, "exit") == 0) {
        builtin_exit();
        return 0;
    } else if (strcmp(cmd->name, "help") == 0) {
        builtin_help();
        return 0;
    } else if (strcmp(cmd->name, "history") == 0) {
        builtin_history();
        return 0;
<<<<<<< HEAD
    } else if (strcmp(cmd->name, "indexer") == 0) {
        builtin_indexer(cmd);
        return 0;
=======
>>>>>>> bb831988208e1307e54afa6be29cd0577c785306
    }
    return -1; 
}

static int redirect_fd(const char *path, int flags, mode_t mode, int target) {
    int fd = open(path, flags, mode);
    if (fd == -1) {
        perror(path);
        return -1;
    }
    if (dup2(fd, target) == -1) {
        perror("dup2 failed");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

int redirections(CMD *cmd) {
    if (cmd == NULL) { return -1; }
    if (cmd->infile != NULL) {
        if (redirect_fd(cmd->infile, O_RDONLY, 0, STDIN_FILENO) == -1) {
            return -1;
        }
    }
    if (cmd->outfile != NULL) {
        int flags = cmd->append ? O_WRONLY | O_CREAT | O_APPEND : O_WRONLY | O_CREAT | O_TRUNC;
        if (redirect_fd(cmd->outfile, flags, 0644, STDOUT_FILENO) == -1) {
            return -1;
        }
    }
    if (cmd->errfile != NULL) {
        if (redirect_fd(cmd->errfile, O_WRONLY | O_CREAT | O_TRUNC, 0644, STDERR_FILENO) == -1) {
            return -1;
        }
    }
    return 0;
}

static void restore_fd(int in, int out, int err){
    fflush(stdout);
    fflush(stderr);
    dup2(in, STDIN_FILENO);
    dup2(out, STDOUT_FILENO);
    dup2(err, STDERR_FILENO);
    close(in);
    close(out);
    close(err);
}

void builtins_redirect(CMD *cmd){
    int g_in = dup(STDIN_FILENO);
    int g_out = dup(STDOUT_FILENO);
    int g_err = dup(STDERR_FILENO); 
    if (g_in == -1 || g_out == -1 || g_err == -1) {
        perror("dup failed");
        return;
    }
    if (redirections(cmd) == -1) {
        restore_fd(g_in, g_out, g_err);
        return;
    }
    run_builtin(cmd);
    restore_fd(g_in, g_out, g_err);
}

static void sigchld_handler(int sig) {
    (void)sig;
    int saved_errno = errno;
    /* Um único SIGCHLD pode representar vários filhos terminados*/
    while (waitpid(-1, NULL, WNOHANG) > 0) { }
    errno = saved_errno;
}

static void set_handler(int sig, void (*handler)(int), int flags) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handler;
    sa.sa_flags = flags;
    sigemptyset(&sa.sa_mask);
    if (sigaction(sig, &sa, NULL) == -1) { perror("sigaction failed"); }
}

void setup_signals(void) {
    set_handler(SIGCHLD, sigchld_handler, SA_RESTART | SA_NOCLDSTOP);
    set_handler(SIGINT, SIG_IGN, 0);   /* Ctrl+C não mata a shell */
    set_handler(SIGTSTP, SIG_IGN, 0);  /* Ctrl+Z não suspende a shell */
}

/* Reposição dos sinais no filho, já que sinais ignorados são herdados pelo execvp*/
static void reset_signals(void) {
    set_handler(SIGCHLD, SIG_DFL, 0);
    set_handler(SIGINT, SIG_DFL, 0);
    set_handler(SIGTSTP, SIG_DFL, 0);
}

static void wait_foreground(pid_t pid) {
    int status;
    while (waitpid(pid, &status, WUNTRACED) == -1) {
        if (errno == EINTR) { continue; }
        if (errno != ECHILD) { perror("Waitpid failed"); }
        return;
    }
    if (WIFSTOPPED(status)) { printf("[Processo %d suspenso]\n", (int)pid); }
}

static void exec_child(CMD *cmd, int background, int first) {
    reset_signals();

    if (background) {
        /* Ctrl+C no terminal não mata tarefas em background */
        if (setpgid(0, 0) == -1) { perror("setpgid failed"); }
        if (first) {
            int fd = open("/dev/null", O_RDONLY);
            if (fd != -1) {
                if (dup2(fd, STDIN_FILENO) == -1) { perror("dup2 failed"); }
                close(fd);
            }
        }
    }

    if (redirections(cmd) == -1) { exit(EXIT_FAILURE); }

    if (is_builtin(cmd)) {          /* built-in dentro de um pipe */
        run_builtin(cmd);
        exit(EXIT_SUCCESS);
    }

    execvp(cmd->name, cmd->argv);
    perror(cmd->name);
    exit(EXIT_FAILURE);
}

static void execute_pipeline(int n) {
    pid_t *pids = calloc((size_t)n, sizeof(pid_t));
    if (pids == NULL) { perror("calloc failed"); return; }

    int background = 0;
    for (CMD *c = command_list; c != NULL; c = c->next) {
        if (c->background) { background = 1; }
    }

    int prev_read = -1, started = 0, fds[2];

    for (CMD *cmd = command_list; cmd != NULL; cmd = cmd->next) {
        int has_next = (cmd->next != NULL);

        if (has_next && pipe(fds) == -1) { perror("Pipe failed"); break; }

        pid_t pid = fork();
        if (pid < 0) {
            perror("Fork failed");
            if (has_next) { close(fds[0]); close(fds[1]); }
            break;
        }
        if (pid == 0) {
            if (prev_read != -1) {
                if (dup2(prev_read, STDIN_FILENO) == -1) { perror("dup2 failed"); exit(EXIT_FAILURE); }
                close(prev_read);
            }
            if (has_next) {
                if (dup2(fds[1], STDOUT_FILENO) == -1) { perror("dup2 failed"); exit(EXIT_FAILURE); }
                close(fds[0]);
                close(fds[1]);
            }
            exec_child(cmd, background, started == 0);
        }

        pids[started++] = pid;
        if (prev_read != -1) { close(prev_read); }
        if (has_next) { close(fds[1]); prev_read = fds[0]; }
        else { prev_read = -1; }
    }
    if (prev_read != -1) { close(prev_read); }

    if (background) {
        if (started > 0) { printf("[Processo em background iniciado com PID %d]\n", (int)pids[started - 1]); }
    } else {
        for (int j = 0; j < started; j++) { wait_foreground(pids[j]); }
    }
    free(pids);
}

void execute_simple(CMD *cmd) {
    if (cmd == NULL || cmd->name == NULL) { return; }

    if (is_builtin(cmd)) {
        builtins_redirect(cmd);
        return;
    }

    pid_t pid = fork();
    if (pid < 0) { perror("Fork failed"); return; }
    if (pid == 0) { exec_child(cmd, cmd->background, 1); }

    if (cmd->background) {
        printf("[Processo em background iniciado com PID %d]\n", (int)pid);
        return;
    }
    wait_foreground(pid);
}

void execute_command_list(void) {
    if (command_list == NULL || command_list->name == NULL) { return; }

    int n = 0;
    for (CMD *c = command_list; c != NULL; c = c->next) {
        if (c->name == NULL) {
            fprintf(stderr, "Erro de sintaxe: comando vazio num pipe\n");
            return;
        }
        n++;
    }

    if (n == 1) { execute_simple(command_list); }
    else { execute_pipeline(n); }
}