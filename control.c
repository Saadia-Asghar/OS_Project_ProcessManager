/*
 * control.c
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Ali Abbas
 *
 * What this file does:
 *   1. Kill / stop / continue a process  -> signal_menu()     uses kill()
 *   2. Show and change priority          -> priority_menu()   uses getpriority(), setpriority()
 *   3. Safe Ctrl+C                       -> setup_sigint_handler() uses sigaction()
 *
 * How it works:
 *   A signal is a small message the kernel delivers to a process. The
 *   kill() system call asks the kernel to deliver one. Despite its name,
 *   kill() can send ANY signal, not only ones that end the process:
 *     SIGTERM (15)  please end   - the process may catch it and clean up
 *     SIGKILL (9)   end now      - cannot be caught, blocked or ignored
 *     SIGSTOP (19)  pause        - cannot be caught, blocked or ignored
 *     SIGCONT (18)  resume a paused process
 *   (Numbers are for Linux on x86/ARM; always use the names in code.)
 *
 *   The nice value (-20 to 19) is a hint to the scheduler: a LOWER nice
 *   value means a HIGHER priority. Any user may raise the nice value of
 *   their own process (be "nicer"), but only root (CAP_SYS_NICE) may
 *   lower it, otherwise every user would give their programs top priority.
 */

#include <stdio.h>         /* printf, perror                          */
#include <string.h>        /* strerror                                */
#include <errno.h>         /* errno, EPERM, ESRCH, EACCES, EINVAL     */
#include <signal.h>        /* kill, sigaction, SIGTERM, ...           */
#include <unistd.h>        /* getpid, write, usleep                   */
#include <sys/types.h>     /* pid_t, id_t                             */
#include <sys/time.h>      /* needed by sys/resource.h on some systems*/
#include <sys/resource.h>  /* getpriority, setpriority, PRIO_PROCESS  */
#include "control.h"
#include "utils.h"

/* ================================================================== */
/* Feature 3: safe Ctrl+C                                              */
/* ================================================================== */

/* Set to 1 by the handler. 'volatile sig_atomic_t' is the only type the
   C standard promises is safe to write from a signal handler. */
static volatile sig_atomic_t sigint_flag = 0;

/* The handler runs in the middle of whatever the program was doing, so
   it must only use async-signal-safe functions. printf() is NOT safe
   (it may be half way through its own buffer), but write() is. */
static void handle_sigint(int sig)
{
    (void)sig;
    sigint_flag = 1;
    const char msg[] = "\n[Ctrl+C] Cancelled. Back to the menu.\n";
    ssize_t ignored = write(STDOUT_FILENO, msg, sizeof(msg) - 1);
    (void)ignored;
}

void setup_sigint_handler(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);   /* block no extra signals while it runs */

    /* We do NOT set SA_RESTART. That way a read() that is waiting for the
       keyboard stops with EINTR when Ctrl+C is pressed, and read_line()
       in utils.c can cancel the question and go back to the menu. */
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL) == -1)
        perror("sigaction(SIGINT)");

    /* Note: a child started with execvp() does NOT keep this handler.
       exec resets caught signals to their default action, so Ctrl+C still
       ends a foreground child (e.g. "sleep 100") but not the manager. */
}

int sigint_pressed(void)
{
    if (sigint_flag) {
        sigint_flag = 0;
        return 1;
    }
    return 0;
}

int sigint_pending(void)
{
    return sigint_flag != 0;
}

/* ================================================================== */
/* Helpers: names and error messages                                   */
/* ================================================================== */

const char *signal_name(int sig)
{
    switch (sig) {
    case SIGTERM: return "SIGTERM";
    case SIGKILL: return "SIGKILL";
    case SIGSTOP: return "SIGSTOP";
    case SIGCONT: return "SIGCONT";
    case SIGINT:  return "SIGINT";
    case SIGHUP:  return "SIGHUP";
    default:      return "signal";
    }
}

const char *state_name(char state)
{
    switch (state) {
    case 'R': return "running";
    case 'S': return "sleeping";
    case 'D': return "waiting for disk (uninterruptible)";
    case 'Z': return "zombie (ended, parent has not reaped it)";
    case 'T': return "stopped";
    case 't': return "stopped by a debugger";
    case 'I': return "idle kernel thread";
    case 'X': return "dead";
    default:  return "gone";
    }
}

const char *control_error_text(int err)
{
    switch (err) {
    case ESRCH:  return "no process has this PID (it may have ended)";
    case EPERM:  return "permission denied: it belongs to another user (try sudo)";
    case EACCES: return "permission denied: only root can lower the nice value (try sudo)";
    case EINVAL: return "invalid value or PID";
    case EBUSY:  return "refused: that is the Process Manager itself";
    default:     return strerror(err);
    }
}

/* ================================================================== */
/* Feature 1: kill / stop / continue                                   */
/* ================================================================== */

int send_signal(int pid, int sig)
{
    /* kill(0, sig) signals our whole process group and kill(-1, sig)
       signals EVERY process we are allowed to. A typing mistake must
       never do that, so we only accept real PIDs. */
    if (pid <= 0) {
        errno = EINVAL;
        return -1;
    }

    /* Stopping or killing the manager itself would freeze or end the
       menu. We refuse and use EBUSY as our own "that's us" code. */
    if (pid == (int)getpid()) {
        errno = EBUSY;
        return -1;
    }

    return kill((pid_t)pid, sig);   /* 0 = success, -1 = error (errno set) */
}

void signal_menu(void)
{
    int pid;
    int r = read_int("Enter PID: ", &pid);
    if (READ_CANCELLED(r))
        return;
    if (r != READ_OK || pid <= 0) {
        printf("Invalid PID. Please type a positive whole number, e.g. 1234.\n");
        return;
    }

    char name[64];
    char state = get_proc_state(pid, name, sizeof(name));
    if (!pid_exists(pid)) {
        printf("Error: %s.\n", control_error_text(ESRCH));
        return;
    }
    printf("Process %d (%s) is %s.\n", pid, name[0] ? name : "?", state_name(state));

    printf("\nWhich signal?\n");
    printf("  1. SIGTERM  - ask it to end (it may clean up first)\n");
    printf("  2. SIGKILL  - force it to end now (cannot be caught)\n");
    printf("  3. SIGSTOP  - pause it (cannot be caught)\n");
    printf("  4. SIGCONT  - resume a paused process\n");
    printf("  0. Cancel\n");

    int choice;
    r = read_int_range("Choice: ", 0, 4, &choice);
    if (READ_CANCELLED(r) || (r == READ_OK && choice == 0)) {
        printf("Cancelled.\n");
        return;
    }
    if (r != READ_OK) {
        printf("Invalid choice. Please type a number from 0 to 4.\n");
        return;
    }

    const int signals[] = { 0, SIGTERM, SIGKILL, SIGSTOP, SIGCONT };
    int sig = signals[choice];

    /* SIGKILL gives the process no chance to save its work, so we ask. */
    if (sig == SIGKILL) {
        char question[128];
        snprintf(question, sizeof(question),
                 "SIGKILL ends %d (%s) without letting it clean up. Sure? (y/n): ",
                 pid, name[0] ? name : "?");
        if (!confirm(question)) {
            printf("Cancelled.\n");
            return;
        }
    }

    if (send_signal(pid, sig) == -1) {
        printf("Could not send %s to %d: %s.\n",
               signal_name(sig), pid, control_error_text(errno));
        return;
    }
    printf("Sent %s (%d) to process %d.\n", signal_name(sig), sig, pid);

    /* Give the kernel a moment to act, then show the new state. */
    usleep(200 * 1000);
    state = get_proc_state(pid, NULL, 0);
    if (state == '?')
        printf("Process %d has ended.\n", pid);
    else
        printf("Process %d is now %s (%c).\n", pid, state_name(state), state);

    /* Gentle hint: some programs catch or ignore SIGTERM. */
    if (sig == SIGTERM && state != '?' && state != 'Z')
        printf("It is still alive; it may be catching or ignoring SIGTERM. Use SIGKILL to force it.\n");
}

/* ================================================================== */
/* Feature 2: change priority                                          */
/* ================================================================== */

int get_nice(int pid, int *nice_out)
{
    /* getpriority() can return -1 as a REAL nice value, so -1 alone does
       not mean failure. The man page says: set errno to 0 first, then an
       error is "-1 AND errno is not 0". */
    errno = 0;
    int value = getpriority(PRIO_PROCESS, (id_t)pid);
    if (value == -1 && errno != 0)
        return -1;
    *nice_out = value;
    return 0;
}

int set_nice(int pid, int nice_value)
{
    if (pid <= 0) {             /* PRIO_PROCESS with 0 means "myself" */
        errno = EINVAL;
        return -1;
    }
    if (nice_value < -20 || nice_value > 19) {
        errno = EINVAL;
        return -1;
    }
    return setpriority(PRIO_PROCESS, (id_t)pid, nice_value);
}

void priority_menu(void)
{
    int pid;
    int r = read_int("Enter PID: ", &pid);
    if (READ_CANCELLED(r))
        return;
    if (r != READ_OK || pid <= 0) {
        printf("Invalid PID. Please type a positive whole number, e.g. 1234.\n");
        return;
    }

    int current;
    if (get_nice(pid, &current) == -1) {
        printf("Could not read the priority of %d: %s.\n", pid, control_error_text(errno));
        return;
    }

    char name[64];
    get_proc_state(pid, name, sizeof(name));
    printf("Process %d (%s) has nice value %d.\n", pid, name[0] ? name : "?", current);
    printf("Nice values go from -20 (highest priority) to 19 (lowest priority).\n");
    if (geteuid() != 0)
        printf("Note: without sudo you can only RAISE it (make it %d or more).\n", current);

    int wanted;
    r = read_int_range("New nice value (-20 to 19): ", -20, 19, &wanted);
    if (READ_CANCELLED(r))
        return;
    if (r != READ_OK) {
        printf("Invalid value. Please type a whole number from -20 to 19.\n");
        return;
    }

    if (wanted == current) {
        printf("It is already %d. Nothing to change.\n", current);
        return;
    }

    if (set_nice(pid, wanted) == -1) {
        printf("Could not change the priority: %s.\n", control_error_text(errno));
        return;
    }

    /* Read it back so we show what the kernel really stored. */
    int now;
    if (get_nice(pid, &now) == 0)
        printf("Done. Nice value of %d changed from %d to %d (%s priority).\n",
               pid, current, now, now < current ? "higher" : "lower");
    else
        printf("Done. Nice value set to %d.\n", wanted);
}
