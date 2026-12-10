/*
 * proclist.h
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Saadia Asghar
 *
 * This file lists the functions that proclist.c gives to the rest of
 * the program. main.c includes this file so it can call them.
 */

#ifndef PROCLIST_H
#define PROCLIST_H

/* Information we keep about one process. */
struct ProcInfo {
    int  pid;        /* process ID                         */
    int  ppid;       /* parent process ID                  */
    char name[64];   /* short program name, e.g. "bash"    */
    char state;      /* R, S, D, Z, T ... (see study guide) */
    int  nice;       /* priority value from -20 to 19      */
};

/* Reads /proc/<pid>/stat and fills in 'info'.
   Returns 0 if it worked, -1 if the process does not exist. */
int read_proc_info(int pid, struct ProcInfo *info);

/* Fills 'list' with up to 'max' processes. Returns how many were found. */
int get_all_processes(struct ProcInfo list[], int max);

/* Prints a table of every process on the system. */
void list_processes(void);

/* Prints full details of one process. */
void show_process_details(int pid);

/* Prints processes as a tree, starting from root_pid (use 1 for all). */
void show_process_tree(int root_pid);

#endif
