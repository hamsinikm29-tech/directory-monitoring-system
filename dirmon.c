#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <dirent.h>
#include <time.h>

#define MAX 1024
char prev[MAX][256], curr[MAX][256];
int np, nc, fd;
volatile sig_atomic_t stop = 0;

void handler(int sig) { (void)sig; stop = 1; }

int scan(const char *dir, char list[][256]) {
    DIR *d = opendir(dir);
    struct dirent *e;
    int n = 0;
    if (!d) return -1;
    while ((e = readdir(d)) != NULL && n < MAX)
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
            strcpy(list[n++], e->d_name);
    closedir(d);
    return n;
}

int has(char list[][256], int n, const char *name) {
    while (n--)
        if (strcmp(list[n], name) == 0) return 1;
    return 0;
}

void logit(const char *tag, const char *name) {
    char buf[512], ts[32];
    time_t t = time(NULL);
    strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", localtime(&t));
    int n = snprintf(buf, sizeof buf, "[%s] %-8s %s\n", ts, tag, name);
    write(fd, buf, n);
}

int main(int argc, char *argv[]) {
    if (argc < 3) { printf("Usage: %s <dir> <logfile> [secs]\n", argv[0]); return 1; }
    int gap = argc > 3 ? atoi(argv[3]) : 5, i;
    if ((np = scan(argv[1], prev)) < 0) { perror("opendir"); return 1; }
    fd = open(argv[2], O_WRONLY | O_CREAT | O_APPEND, 0644);

    if (fork() > 0) { puts("dirmon started in the background"); return 0; }
    setsid();                          /* new session, no terminal */
    if (fork() > 0) return 0;          /* cannot regain a terminal */
    close(0); close(1); close(2);

    struct sigaction sa;
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    char msg[128];
    snprintf(msg, sizeof msg, "PID %d watching %.60s", getpid(), argv[1]);
    logit("START", msg);

    while (!stop) {
        sleep(gap);
        if ((nc = scan(argv[1], curr)) < 0) continue;
        for (i = 0; i < nc; i++)
            if (!has(prev, np, curr[i])) logit("CREATED", curr[i]);
        for (i = 0; i < np; i++)
            if (!has(curr, nc, prev[i])) logit("REMOVED", prev[i]);
        memcpy(prev, curr, sizeof prev);
        np = nc;
    }
    logit("STOP", "termination signal received");
    close(fd);
    return 0;
}