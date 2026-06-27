/*
 * Ananya Rajgaria
 * CSC 251 — Computer Systems II
 * Spring 2026
 * Project 2 — Pipes & Output Redirection
 *
 * Compile: cc -Wall -Wextra -std=c11 -o prog2 prog2.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>

#define MAX_LINE     1024
#define MAX_ARGS     128
#define MAX_HISTORY  50
#define HIST_FILE    ".myhistory"
#define MAX_CMDS     3

typedef struct {
    char *argv[MAX_ARGS];
} Command;

static void ignore_sigint(int sig) {
    (void)sig;
}

static void erase_history_file(void) {
    FILE *fp = fopen(HIST_FILE, "w");
    if (fp) fclose(fp);
}

static int load_history(char *lines[], int max_lines) {
    FILE *fp = fopen(HIST_FILE, "r");
    int count = 0;
    char buf[MAX_LINE];

    if (!fp) return 0;

    while (count < max_lines && fgets(buf, sizeof(buf), fp)) {
        buf[strcspn(buf, "\n")] = '\0';
        lines[count] = strdup(buf);
        if (!lines[count]) break;
        count++;
    }
    fclose(fp);
    return count;
}

static void free_history(char *lines[], int count) {
    for (int i = 0; i < count; i++) free(lines[i]);
}

static void write_history(char *lines[], int count) {
    FILE *fp = fopen(HIST_FILE, "w");
    if (!fp) return;
    for (int i = 0; i < count; i++) fprintf(fp, "%s\n", lines[i]);
    fclose(fp);
}

static void add_history_line(const char *cmd) {
    char *lines[MAX_HISTORY + 10];
    int count = 0;

    for (int i = 0; i < MAX_HISTORY + 10; i++) lines[i] = NULL;

    count = load_history(lines, MAX_HISTORY + 10);

    while (count >= MAX_HISTORY) {
        free(lines[0]);
        for (int i = 1; i < count; i++) lines[i - 1] = lines[i];
        count--;
    }

    lines[count] = strdup(cmd);
    if (lines[count]) count++;

    write_history(lines, count);
    free_history(lines, count);
}

static void show_history(int last_n) {
    char *lines[MAX_HISTORY + 10];
    int count = 0;

    for (int i = 0; i < MAX_HISTORY + 10; i++) lines[i] = NULL;

    count = load_history(lines, MAX_HISTORY + 10);
    if (count == 0) return;

    int start = 0;
    if (last_n > 0 && last_n < count) start = count - last_n;

    for (int i = start; i < count; i++) {
        printf("%d %s\n", i + 1, lines[i]);
    }

    free_history(lines, count);
}

static int tokenize_line(char *line, char *tokens[]) {
    int count = 0;
    char *tok = strtok(line, " \t");
    while (tok && count < MAX_ARGS - 1) {
        tokens[count++] = tok;
        tok = strtok(NULL, " \t");
    }
    tokens[count] = NULL;
    return count;
}

static int parse_input(char *line, Command cmds[], int *background, char **outfile) {
    char *tokens[MAX_ARGS];
    int ntokens = tokenize_line(line, tokens);

    *background = 0;
    *outfile = NULL;

    if (ntokens == 0) return 0;

    if (strcmp(tokens[ntokens - 1], "&") == 0) {
        *background = 1;
        tokens[ntokens - 1] = NULL;
        ntokens--;
        if (ntokens == 0) return 0;
    }

    for (int i = 0; i < MAX_CMDS; i++) {
        for (int j = 0; j < MAX_ARGS; j++) {
            cmds[i].argv[j] = NULL;
        }
    }

    int cmd_index = 0;
    int arg_index = 0;

    for (int i = 0; i < ntokens; i++) {
        if (tokens[i] == NULL) break;

        if (strcmp(tokens[i], "|") == 0) {
            if (arg_index == 0) {
                fprintf(stderr, "parse error: missing command before pipe\n");
                return -1;
            }
            cmds[cmd_index].argv[arg_index] = NULL;
            cmd_index++;
            if (cmd_index >= MAX_CMDS) {
                fprintf(stderr, "error: at most two pipes are supported\n");
                return -1;
            }
            arg_index = 0;
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 >= ntokens || tokens[i + 1] == NULL) {
                fprintf(stderr, "parse error: missing output file\n");
                return -1;
            }
            *outfile = tokens[i + 1];
            if (i + 2 < ntokens && tokens[i + 2] != NULL) {
                fprintf(stderr, "parse error: unexpected token after output file\n");
                return -1;
            }
            break;
        } else {
            if (arg_index >= MAX_ARGS - 1) {
                fprintf(stderr, "error: too many arguments\n");
                return -1;
            }
            cmds[cmd_index].argv[arg_index++] = tokens[i];
        }
    }

    if (arg_index == 0) {
        fprintf(stderr, "parse error: missing command\n");
        return -1;
    }

    cmds[cmd_index].argv[arg_index] = NULL;
    return cmd_index + 1;
}

static void redirect_output_if_needed(char *outfile) {
    if (outfile != NULL) {
        int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            perror("open");
            _exit(1);
        }
        if (dup2(fd, STDOUT_FILENO) < 0) {
            perror("dup2");
            close(fd);
            _exit(1);
        }
        close(fd);
    }
}

static void execute_one(Command *cmd, int background, char *outfile) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        signal(SIGINT, SIG_DFL);
        redirect_output_if_needed(outfile);
        execvp(cmd->argv[0], cmd->argv);
        fprintf(stderr, "%s: command not found\n", cmd->argv[0]);
        _exit(127);
    } else {
        if (!background) {
            while (waitpid(pid, NULL, 0) < 0) {
                if (errno == EINTR) continue;
                break;
            }
        }
    }
}

static void execute_two(Command *cmd1, Command *cmd2, char *outfile) {
    int fd[2];
    pid_t pid1, pid2;

    if (pipe(fd) < 0) {
        perror("pipe");
        return;
    }

    pid1 = fork();
    if (pid1 < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return;
    }

    if (pid1 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(fd[1], STDOUT_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        close(fd[0]);
        close(fd[1]);
        execvp(cmd1->argv[0], cmd1->argv);
        fprintf(stderr, "%s: command not found\n", cmd1->argv[0]);
        _exit(127);
    }

    pid2 = fork();
    if (pid2 < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return;
    }

    if (pid2 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(fd[0], STDIN_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        redirect_output_if_needed(outfile);
        close(fd[0]);
        close(fd[1]);
        execvp(cmd2->argv[0], cmd2->argv);
        fprintf(stderr, "%s: command not found\n", cmd2->argv[0]);
        _exit(127);
    }

    close(fd[0]);
    close(fd[1]);

    while (waitpid(pid1, NULL, 0) < 0 && errno == EINTR) {}
    while (waitpid(pid2, NULL, 0) < 0 && errno == EINTR) {}
}

static void execute_three(Command *cmd1, Command *cmd2, Command *cmd3, char *outfile) {
    int fd1[2], fd2[2];
    pid_t pid1, pid2, pid3;

    if (pipe(fd1) < 0) {
        perror("pipe");
        return;
    }
    if (pipe(fd2) < 0) {
        perror("pipe");
        close(fd1[0]);
        close(fd1[1]);
        return;
    }

    pid1 = fork();
    if (pid1 < 0) {
        perror("fork");
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        return;
    }

    if (pid1 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(fd1[1], STDOUT_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        execvp(cmd1->argv[0], cmd1->argv);
        fprintf(stderr, "%s: command not found\n", cmd1->argv[0]);
        _exit(127);
    }

    pid2 = fork();
    if (pid2 < 0) {
        perror("fork");
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        return;
    }

    if (pid2 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(fd1[0], STDIN_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        if (dup2(fd2[1], STDOUT_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        execvp(cmd2->argv[0], cmd2->argv);
        fprintf(stderr, "%s: command not found\n", cmd2->argv[0]);
        _exit(127);
    }

    pid3 = fork();
    if (pid3 < 0) {
        perror("fork");
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        return;
    }

    if (pid3 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(fd2[0], STDIN_FILENO) < 0) {
            perror("dup2");
            _exit(1);
        }
        redirect_output_if_needed(outfile);
        close(fd1[0]);
        close(fd1[1]);
        close(fd2[0]);
        close(fd2[1]);
        execvp(cmd3->argv[0], cmd3->argv);
        fprintf(stderr, "%s: command not found\n", cmd3->argv[0]);
        _exit(127);
    }

    close(fd1[0]);
    close(fd1[1]);
    close(fd2[0]);
    close(fd2[1]);

    while (waitpid(pid1, NULL, 0) < 0 && errno == EINTR) {}
    while (waitpid(pid2, NULL, 0) < 0 && errno == EINTR) {}
    while (waitpid(pid3, NULL, 0) < 0 && errno == EINTR) {}
}

int main(void) {
    signal(SIGINT, ignore_sigint);

    char line[MAX_LINE];

    while (1) {
        printf("%% ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            printf("\n");
            break;
        }

        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0') continue;

        if (strcmp(line, "exit") == 0) break;

        if (strcmp(line, "erase history") == 0) {
            erase_history_file();
            continue;
        }

        if (strncmp(line, "history", 7) == 0) {
            if (strcmp(line, "history") == 0) {
                show_history(0);
            } else {
                char *p = line + 7;
                while (*p == ' ' || *p == '\t') p++;
                int n = atoi(p);
                if (n < 0) n = 0;
                show_history(n);
            }
            continue;
        }

        add_history_line(line);

        char copy[MAX_LINE];
        strncpy(copy, line, sizeof(copy));
        copy[sizeof(copy) - 1] = '\0';

        Command cmds[MAX_CMDS];
        int background = 0;
        char *outfile = NULL;

        int ncmds = parse_input(copy, cmds, &background, &outfile);
        if (ncmds <= 0) continue;

        if (background && ncmds > 1) {
            fprintf(stderr, "background execution with pipes is not supported\n");
            continue;
        }

        if (ncmds == 1) {
            execute_one(&cmds[0], background, outfile);
        } else if (ncmds == 2) {
            execute_two(&cmds[0], &cmds[1], outfile);
        } else if (ncmds == 3) {
            execute_three(&cmds[0], &cmds[1], &cmds[2], outfile);
        }
    }

    return 0;
}
