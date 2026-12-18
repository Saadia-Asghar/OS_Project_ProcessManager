/*
 * create.c
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Zakarya Ahmad
 *
 * What this file does:
 *   1. Run a command in the foreground  -> run_foreground()  fork, execvp, waitpid
 *   2. Run a command in the background  -> run_background()  fork, execvp, SIGCHLD,
 *                                                            waitpid(WNOHANG)
 *   3. Wait for a child, show how it ended -> wait_menu(), describe_status()
 *
 * How it works:
 *   fork() makes a copy of this program. It returns 0 in the new process
 *   (the child) and the child's PID in the old one (the parent). The child
 *   then calls execvp(), which replaces the copy with the program the user
 *   asked for. The parent calls waitpid() to collect the exit status.
 *   A child that has ended but has not been collected is a ZOMBIE.
 *
 *   Foreground: the parent blocks in waitpid() until the child ends.
 *   Background: the parent remembers the PID and returns to the menu. When
 *   the child ends, the kernel sends the parent SIGCHLD, and our handler
 *   collects it with waitpid(pid, ..., WNOHANG).
 */

#include <stdio.h>      /* printf, snprintf, perror               */
#include <string.h>     /* memset, strerror                       */
#include <errno.h>      /* errno, EINTR, EINVAL, EAGAIN           */
#include <ctype.h>      /* isspace                                */
#include <signal.h>     /* sigaction, sigprocmask, sigsuspend     */
#include <unistd.h>     /* fork, execvp, setpgid, dup2, _exit     */
#include <fcntl.h>      /* open                                   */
#include <sys/wait.h>   /* waitpid, WIFEXITED, WEXITSTATUS        */
#include "create.h"
#include "control.h"    /* sigint_pending, sigint_pressed         */
#include "utils.h"      /* read_line, read_int                    */

#define MAX_ARGS 64
#define MAX_CMD  512

/* Shared with the signal handler. The rest of the code blocks SIGCHLD
   whenever it changes a slot, so the handler never sees a half-made one. */
static volatile struct Job jobs[MAX_JOBS];

/* ------------------------------------------------------------------ */
/* SIGCHLD handler.                                                    */
/* We wait for each background PID by number, never waitpid(-1). With  */
/* -1 the handler could collect a FOREGROUND child first, and          */
/* run_foreground() would lose that child's exit status.               */
/* We loop over all jobs because several children ending together may  */
/* produce only one SIGCHLD: standard signals are not queued.          */
/* ------------------------------------------------------------------ */
static void handle_sigchld(int sig)
{
    (void)sig;
    int saved_errno = errno;   /* waitpid may change errno under the main code */

    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].pid > 0 && !jobs[i].done) {
            int status;
            if (waitpid(jobs[i].pid, &status, WNOHANG) == jobs[i].pid) {
                jobs[i].status = status;
                jobs[i].done = 1;
            }
        }
    }
    errno = saved_errno;
}

void setup_sigchld_handler(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    /* SA_RESTART:   a child ending should not break a read() in the menu.
       SA_NOCLDSTOP: only tell us when a child ends, not when it is paused. */
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;

    if (sigaction(SIGCHLD, &sa, NULL) == -1)
        perror("sigaction(SIGCHLD)");
}

static void block_sigchld(sigset_t *old)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigprocmask(SIG_BLOCK, &set, old);
}

/* ------------------------------------------------------------------ */
/* Splits 'line' in place into words for execvp(). Text inside "..."   */
/* or '...' stays one word. argv ends with NULL, as execvp requires.   */
/* Returns the number of words, or -1 (unclosed quote, too many words).*/
/* ------------------------------------------------------------------ */
static int split_command(char *line, char *argv[])
{
    int argc = 0;
    char *in = line, *out = line;

    while (1) {
        while (isspace((unsigned char)*in))
            in++;
        if (*in == '\0')
            break;
        if (argc == MAX_ARGS - 1)
            return -1;

        argv[argc++] = out;
        char quote = 0;
        while (*in != '\0' && (quote || !isspace((unsigned char)*in))) {
            if (!quote && (*in == '"' || *in == '\''))
                quote = *in++;
            else if (quote && *in == quote) {
                quote = 0;
                in++;
            } else
                *out++ = *in++;
        }
        if (quote)
            return -1;
        if (*in != '\0')
            in++;
        *out++ = '\0';
    }
    argv[argc] = NULL;
    return argc;
}

/* Turns 'cmd' into argv, using 'buf' for the words. 0 = ok, -1 = bad. */
static int prepare(const char *cmd, char buf[MAX_CMD], char *argv[])
{
    if (strlen(cmd) >= MAX_CMD) {
        errno = EINVAL;
        return -1;
    }
    strcpy(buf, cmd);
    if (split_command(buf, argv) <= 0) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Runs in the child. Only comes back from execvp() if exec failed. */
static void exec_child(char *argv[])
{
    execvp(argv[0], argv);

    int err = errno;
    fprintf(stderr, "Cannot run '%s': %s\n", argv[0], strerror(err));
    /* 127 = not found, 126 = found but could not run (the shell's rule).
       _exit, not exit: exit would flush the parent's copied stdio buffers. */
    _exit(err == ENOENT ? 127 : 126);
}

/* ================================================================== */
/* Feature 1: foreground                                               */
/* ================================================================== */

int run_foreground(const char *cmd, int *status)
{
    char buf[MAX_CMD];
    char *argv[MAX_ARGS];
    if (prepare(cmd, buf, argv) == -1)
        return -1;

    fflush(stdout);               /* or the child inherits unprinted text */
    pid_t pid = fork();
    if (pid == -1)
        return -1;
    if (pid == 0)
        exec_child(argv);

    /* Ctrl+C reaches both of us: the child dies (exec reset its handler)
       and our waitpid() is interrupted. So on EINTR we wait again. */
    while (waitpid(pid, status, 0) == -1) {
        if (errno != EINTR)
            return -1;
    }
    return (int)pid;
}

/* ================================================================== */
/* Feature 2: background                                               */
/* ================================================================== */

int run_background(const char *cmd, int quiet)
{
    char buf[MAX_CMD];
    char *argv[MAX_ARGS];
    if (prepare(cmd, buf, argv) == -1)
        return -1;

    /* Block SIGCHLD until the PID is in the table. Otherwise a very fast
       child could end, and the handler run, before we have recorded it. */
    sigset_t old;
    block_sigchld(&old);

    int slot = -1;
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].pid == 0) {
            slot = i;
            break;
        }
    if (slot == -1) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        errno = EAGAIN;
        return -1;
    }

    fflush(stdout);
    pid_t pid = fork();
    if (pid == -1) {
        int err = errno;
        sigprocmask(SIG_SETMASK, &old, NULL);
        errno = err;
        return -1;
    }

    if (pid == 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);  /* the mask survives exec */
        setpgid(0, 0);   /* own process group, so Ctrl+C does not reach it */

        /* A background job must not compete with the menu for the keyboard. */
        int null = open("/dev/null", O_RDWR);
        if (null != -1) {
            dup2(null, STDIN_FILENO);
            if (quiet) {
                dup2(null, STDOUT_FILENO);
                dup2(null, STDERR_FILENO);
            }
            if (null > STDERR_FILENO)
                close(null);
        }
        exec_child(argv);
    }

    setpgid(pid, pid);   /* also done here: we do not know who runs first */
    jobs[slot].done = 0;
    jobs[slot].status = 0;
    snprintf((char *)jobs[slot].cmd, sizeof(jobs[slot].cmd), "%s", cmd);
    jobs[slot].pid = (int)pid;

    sigprocmask(SIG_SETMASK, &old, NULL);
    return (int)pid;
}

int get_jobs(struct Job out[], int max)
{
    sigset_t old;
    block_sigchld(&old);
    int n = 0;
    for (int i = 0; i < MAX_JOBS && n < max; i++)
        if (jobs[i].pid > 0)
            out[n++] = jobs[i];
    sigprocmask(SIG_SETMASK, &old, NULL);
    return n;
}

void clear_finished_jobs(void)
{
    sigset_t old;
    block_sigchld(&old);
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].pid > 0 && jobs[i].done)
            jobs[i].pid = 0;
    sigprocmask(SIG_SETMASK, &old, NULL);
}

/* ================================================================== */
/* Feature 3: how did the child end?                                   */
/* ================================================================== */

void describe_status(int status, char *buf, size_t size)
{
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        snprintf(buf, size, "exited with status %d%s", code,
                 code == 0   ? " (success)" :
                 code == 127 ? " (command not found)" :
                 code == 126 ? " (could not be run)" : "");
    } else if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        snprintf(buf, size, "was ended by signal %d (%s)", sig, strsignal(sig));
    } else {
        snprintf(buf, size, "changed state (raw status %d)", status);
    }
}

void report_finished_jobs(void)
{
    sigset_t old;
    block_sigchld(&old);
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].pid > 0 && jobs[i].done) {
            char how[128];
            describe_status(jobs[i].status, how, sizeof(how));
            printf("[background] %d (%s) %s\n", jobs[i].pid, (char *)jobs[i].cmd, how);
            jobs[i].pid = 0;
        }
    sigprocmask(SIG_SETMASK, &old, NULL);
}

/* ================================================================== */
/* Menu features                                                       */
/* ================================================================== */

/* Asks for a command. Returns 1 if we got one, 0 if cancelled or empty. */
static int ask_command(char *cmd, size_t size)
{
    if (read_line("Command to run (e.g. ls -l): ", cmd, size) != READ_OK)
        return 0;
    if (cmd[strspn(cmd, " \t")] == '\0') {
        printf("No command typed.\n");
        return 0;
    }
    return 1;
}

static void print_error(void)
{
    if (errno == EINVAL)
        printf("Invalid command (check the quotes and the length).\n");
    else if (errno == EAGAIN)
        printf("Cannot start it now: too many jobs or processes.\n");
    else
        perror("Could not run the command");
}

void run_foreground_menu(void)
{
    char cmd[MAX_CMD];
    if (!ask_command(cmd, sizeof(cmd)))
        return;

    int status;
    int pid = run_foreground(cmd, &status);
    sigint_pressed();   /* a Ctrl+C here was meant for the child */
    if (pid == -1) {
        print_error();
        return;
    }
    char how[128];
    describe_status(status, how, sizeof(how));
    printf("\nProcess %d %s\n", pid, how);
}

void run_background_menu(void)
{
    char cmd[MAX_CMD];
    if (!ask_command(cmd, sizeof(cmd)))
        return;

    int pid = run_background(cmd, 0);
    if (pid == -1) {
        print_error();
        return;
    }
    printf("Started '%s' in the background with PID %d.\n", cmd, pid);
}

void wait_menu(void)
{
    struct Job list[MAX_JOBS];
    int n = get_jobs(list, MAX_JOBS);
    if (n == 0) {
        printf("There are no background jobs to wait for.\n");
        return;
    }

    printf("%-8s %-8s %s\n", "PID", "STATE", "COMMAND");
    for (int i = 0; i < n; i++)
        printf("%-8d %-8s %s\n", list[i].pid, list[i].done ? "ended" : "active", list[i].cmd);

    int pid;
    int r = read_int("PID to wait for: ", &pid);
    if (READ_CANCELLED(r))
        return;

    int slot = -1;
    for (int i = 0; r == READ_OK && pid > 0 && i < MAX_JOBS; i++)
        if (jobs[i].pid == pid)
            slot = i;
    if (slot == -1) {
        printf("That is not one of our background jobs.\n");
        return;
    }

    printf("Waiting for %d (Ctrl+C to stop waiting)...\n", pid);
    fflush(stdout);

    /* Sleep until the handler marks the job done, or Ctrl+C is pressed.
       Both signals are blocked while we check, and sigsuspend() unblocks
       them and sleeps in one atomic step, so neither can be missed. */
    sigset_t set, old;
    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigaddset(&set, SIGINT);
    sigprocmask(SIG_BLOCK, &set, &old);
    while (!jobs[slot].done && !sigint_pending())
        sigsuspend(&old);

    int done = jobs[slot].done;
    int status = jobs[slot].status;
    if (done)
        jobs[slot].pid = 0;
    sigprocmask(SIG_SETMASK, &old, NULL);
    sigint_pressed();

    if (!done) {
        printf("Stopped waiting. %d is still a background job.\n", pid);
        return;
    }
    char how[128];
    describe_status(status, how, sizeof(how));
    printf("Process %d %s\n", pid, how);
}
