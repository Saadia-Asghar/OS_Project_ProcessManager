/*
 * utils.c
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Ali Abbas
 *
 * Shared helpers used by all modules. The most important rule here is:
 * never trust what the user types. scanf("%d") breaks on input like
 * "abc" (it leaves the text in the buffer and loops forever), so we read
 * a whole line with fgets() and check it with strtol() instead.
 */

#include <stdio.h>     /* printf, fgets, fopen, fread, fclose        */
#include <stdlib.h>    /* strtol                                     */
#include <string.h>    /* strchr, strrchr, strcspn                   */
#include <errno.h>     /* errno, EINTR, ERANGE                       */
#include <limits.h>    /* INT_MIN, INT_MAX                           */
#include <ctype.h>     /* isspace, tolower                           */
#include <signal.h>    /* kill                                       */
#include <sys/types.h> /* pid_t                                      */
#include "utils.h"
#include "control.h"   /* sigint_pressed, sigint_pending */

/* ------------------------------------------------------------------ */
/* read_line: print a prompt and read one line from the keyboard.      */
/*                                                                     */
/* If the user presses Ctrl+C while we are waiting, our SIGINT handler */
/* (in control.c) runs. Because we install it WITHOUT SA_RESTART, the  */
/* read() inside fgets() stops with errno = EINTR and fgets() returns  */
/* NULL. We treat that as "interrupted" so the menu can show again.    */
/* ------------------------------------------------------------------ */
int read_line(const char *prompt, char *buf, size_t size)
{
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);                 /* show the prompt before waiting */
    }

    sigint_pressed();                   /* forget any old Ctrl+C          */

    while (1) {
        errno = 0;
        if (fgets(buf, (int)size, stdin) != NULL)
            break;                      /* got a line                     */

        int was_eintr = (errno == EINTR);
        clearerr(stdin);                /* reset the EOF / error flag     */
        buf[0] = '\0';

        /* Another signal (e.g. SIGCHLD when a background job ends) can
           also interrupt read(). Only Ctrl+C should cancel the question,
           so for any other signal we simply wait for the line again. */
        if (was_eintr && !sigint_pending())
            continue;

        if (was_eintr)
            return READ_INTERRUPTED;    /* Ctrl+C                         */
        printf("\n");                   /* EOF (Ctrl+D): move to new line */
        return READ_EOF;
    }

    /* If the line was longer than the buffer, throw away the rest of it
       so it does not become the answer to the NEXT question. */
    if (strchr(buf, '\n') == NULL) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }

    buf[strcspn(buf, "\n")] = '\0';     /* remove the '\n' at the end     */
    return READ_OK;
}

/* ------------------------------------------------------------------ */
/* read_int: read a whole number safely.                               */
/* strtol() tells us where it stopped reading ('end'). If anything     */
/* other than spaces is left after the number, the input was invalid.  */
/* ------------------------------------------------------------------ */
int read_int(const char *prompt, int *out)
{
    char line[64];

    int r = read_line(prompt, line, sizeof(line));
    if (r != READ_OK)
        return r;

    char *end;
    errno = 0;
    long value = strtol(line, &end, 10);

    if (end == line)                    /* no digits at all, e.g. "" or "abc" */
        return READ_INVALID;
    while (isspace((unsigned char)*end))
        end++;
    if (*end != '\0')                   /* junk after the number, e.g. "12abc" */
        return READ_INVALID;
    if (errno == ERANGE || value < INT_MIN || value > INT_MAX)
        return READ_INVALID;            /* too big to fit in an int            */

    *out = (int)value;
    return READ_OK;
}

int read_int_range(const char *prompt, int min, int max, int *out)
{
    int value;
    int r = read_int(prompt, &value);
    if (r != READ_OK)
        return r;
    if (value < min || value > max)
        return READ_INVALID;
    *out = value;
    return READ_OK;
}

int confirm(const char *prompt)
{
    char line[16];
    if (read_line(prompt, line, sizeof(line)) != READ_OK)
        return 0;                       /* Ctrl+C or EOF counts as "no" */
    return tolower((unsigned char)line[0]) == 'y';
}

/* ------------------------------------------------------------------ */
/* read_small_file: read a whole small text file into a buffer.        */
/* Files in /proc report size 0, so we cannot ask for the size first;  */
/* we just read until fread() returns 0 or the buffer is full.         */
/* ------------------------------------------------------------------ */
int read_small_file(const char *path, char *buf, size_t size)
{
    if (size == 0)
        return -1;

    FILE *file = fopen(path, "r");
    if (file == NULL)
        return -1;                      /* errno is already set by fopen */

    size_t total = fread(buf, 1, size - 1, file);
    buf[total] = '\0';
    fclose(file);
    return (int)total;
}

/* ------------------------------------------------------------------ */
/* pid_exists: kill(pid, 0) sends no signal but still does all the     */
/* checks. It fails with ESRCH if there is no such process. EPERM      */
/* means the process exists but belongs to another user.               */
/* ------------------------------------------------------------------ */
int pid_exists(int pid)
{
    if (pid <= 0)
        return 0;
    if (kill((pid_t)pid, 0) == 0)
        return 1;
    return errno == EPERM;
}

/* ------------------------------------------------------------------ */
/* get_proc_state: the stat line looks like "1234 (bash) S 1200 ...".  */
/* The name may contain spaces or ')' so we look for the LAST ')'.     */
/* The state letter is two characters after it.                        */
/* ------------------------------------------------------------------ */
char get_proc_state(int pid, char *name, size_t name_size)
{
    char path[64];
    char line[512];

    if (name != NULL && name_size > 0)
        name[0] = '\0';

    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    if (read_small_file(path, line, sizeof(line)) <= 0)
        return '?';

    char *open  = strchr(line, '(');
    char *close = strrchr(line, ')');
    if (open == NULL || close == NULL || close[1] == '\0' || close[2] == '\0')
        return '?';

    if (name != NULL && name_size > 0) {
        size_t len = (size_t)(close - open - 1);
        if (len >= name_size)
            len = name_size - 1;
        memcpy(name, open + 1, len);
        name[len] = '\0';
    }
    return close[2];
}
