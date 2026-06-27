/*
 * Ananya Rajgaria
 * CSC 251 — Computer Systems II
 * Spring 2026
 * Project 1 — Simple Shell
 *
 * Compile: cc -Wall -Wextra -std=c11 -o prog1 prog1.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>

#define MAX_LINE     1024
#define MAX_ARGS     128
#define MAX_HISTORY  50
#define HIST_FILE    ".myhistory"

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

static int parse_command(char *line, char *argv[], int *background) {
    int argc = 0;
    *background = 0;

    char *tok = strtok(line, " \t");
    while (tok && argc < MAX_ARGS - 1) {
        argv[argc++] = tok;
        tok = strtok(NULL, " \t");
    }
    argv[argc] = NULL;

    if (argc > 0 && strcmp(argv[argc - 1], "&") == 0) {
        *background = 1;
        argv[argc - 1] = NULL;
        argc--;
    }

    return argc;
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

        char *argv[MAX_ARGS];
        int background = 0;
        int argc = parse_command(copy, argv, &background);
        if (argc == 0) continue;

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            continue;
        }

        if (pid == 0) {
            signal(SIGINT, SIG_DFL);
            execvp(argv[0], argv);
            fprintf(stderr, "%s: command not found\n", argv[0]);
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

    return 0;
}
