/*
 * test_create.c
 * Automatic tests for Zakarya's part (create.c).
 * Build and run:  make test
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "create.h"
#include "control.h"

static int failed = 0;

static void check(int ok, const char *what)
{
    printf("  %s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failed++;
}

/* Waits up to 3 seconds for the handler to mark 'pid' as ended. */
static int wait_until_done(int pid, int *status)
{
    for (int t = 0; t < 300; t++) {
        struct Job list[MAX_JOBS];
        int n = get_jobs(list, MAX_JOBS);
        for (int i = 0; i < n; i++)
            if (list[i].pid == pid && list[i].done) {
                *status = list[i].status;
                return 1;
            }
        usleep(10000);
    }
    return 0;
}

int main(void)
{
    setup_sigint_handler();
    setup_sigchld_handler();
    int st, pid;

    printf("Foreground\n");
    pid = run_foreground("true", &st);
    check(pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0, "'true' exits with 0");
    pid = run_foreground("sh -c 'exit 7'", &st);
    check(pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 7, "'sh -c \"exit 7\"' exits with 7");
    pid = run_foreground("sh -c 'kill -9 $$'", &st);
    check(pid > 0 && WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL, "child killed by SIGKILL is detected");
    pid = run_foreground("no_such_command_xyz", &st);
    check(pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 127, "unknown command gives 127");
    check(run_foreground("   ", &st) == -1 && errno == EINVAL, "empty command is refused");
    check(run_foreground("echo \"oops", &st) == -1 && errno == EINVAL, "unclosed quote is refused");

    printf("Background\n");
    pid = run_background("sleep 1", 1);
    struct Job list[MAX_JOBS];
    int n = get_jobs(list, MAX_JOBS);
    check(pid > 0 && n == 1 && !list[0].done, "returns at once while the child still runs");
    check(wait_until_done(pid, &st), "SIGCHLD handler notices when it ends");
    check(waitpid(pid, NULL, WNOHANG) == -1 && errno == ECHILD, "it was reaped (no zombie left)");
    clear_finished_jobs();

    pid = run_background("sh -c 'exit 3'", 1);
    check(wait_until_done(pid, &st) && WEXITSTATUS(st) == 3, "exit status 3 is recorded");
    clear_finished_jobs();

    pid = run_background("sleep 30", 1);
    usleep(200000);
    check(getpgid(pid) == pid, "job has its own process group (safe from Ctrl+C)");
    kill(pid, SIGTERM);
    check(wait_until_done(pid, &st) && WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM, "job ended by SIGTERM is recorded");
    clear_finished_jobs();

    printf("Both together\n");
    int bg = run_background("sleep 0.3", 1);
    pid = run_foreground("sh -c 'sleep 1; exit 5'", &st);
    check(pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 5, "a job ending does not steal the foreground status");
    check(wait_until_done(bg, &st), "and the job was still collected");
    clear_finished_jobs();

    printf("\n%s (%d failed)\n", failed ? "SOME TESTS FAILED" : "All tests passed", failed);
    return failed != 0;
}
