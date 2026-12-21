/*
 * create.h
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Zakarya Ahmad
 *
 * This file lists the functions that create.c gives to the rest of the
 * program: running a command in the foreground or background, and
 * waiting for a child to see how it ended.
 */

#ifndef CREATE_H
#define CREATE_H

#include <stddef.h>   /* size_t */

#define MAX_JOBS 64   /* most background jobs we remember at once */

/* One background child that we started. */
struct Job {
    int  pid;        /* 0 = this slot is free                  */
    int  done;       /* 1 = it has ended and we have reaped it */
    int  status;     /* raw status from waitpid(), if done     */
    char cmd[128];   /* the command line, for display          */
};

/* Installs the SIGCHLD handler. Call once at the start of main(). */
void setup_sigchld_handler(void);

/* Menu features: ask the user, do the work, print the result. */
void run_foreground_menu(void);
void run_background_menu(void);
void wait_menu(void);

/* Prints the background jobs that ended since last time, and forgets them. */
void report_finished_jobs(void);

/* The same work without any questions (the menu functions above and
   test_create.c call these).
   On failure they return -1 and errno says why (EINVAL = empty or badly
   quoted command, EAGAIN can mean the job table is full). */

/* Runs 'cmd' and waits for it. Puts the waitpid() status in *status.
   Returns the child's PID. */
int run_foreground(const char *cmd, int *status);

/* Starts 'cmd' and returns its PID at once. If 'quiet' is 1 the child's
   output goes to /dev/null (test_create.c uses that to keep its output clean). */
int run_background(const char *cmd, int quiet);

/* Copies the jobs we know about into 'out'. Returns how many. */
int get_jobs(struct Job out[], int max);

/* Forgets every job that has already ended. */
void clear_finished_jobs(void);

/* Writes a sentence such as "exited with status 0" into buf. */
void describe_status(int status, char *buf, size_t size);

#endif
