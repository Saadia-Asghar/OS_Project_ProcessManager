/*
 * proclist.c
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Saadia Asghar
 *
 * What this file does:
 *   1. List all processes            -> list_processes()
 *   2. Show details of one process   -> show_process_details()
 *   3. Show processes as a tree      -> show_process_tree()   (our unique feature)
 *
 * How it works:
 *   Linux keeps a folder called /proc. For every running process there is
 *   a sub-folder named after its PID, for example /proc/1234/. Inside it
 *   are small text files that describe the process. We simply open and
 *   read these files, the same way the "ps" and "pstree" commands do.
 */

#include <stdio.h>    /* printf, fopen, fgets, sscanf, fclose */
#include <stdlib.h>   /* atoi                                 */
#include <string.h>   /* strchr, strrchr, strncmp, strncpy    */
#include <ctype.h>    /* isdigit                              */
#include <dirent.h>   /* opendir, readdir, closedir           */
#include "proclist.h"

#define MAX_PROCS 4096   /* most processes we will store for the tree */

/* ------------------------------------------------------------------ */
/* Helper: returns 1 if the text is only digits (like "1234"), else 0. */
/* We use it to pick out PID folders in /proc and skip folders such as */
/* /proc/cpuinfo or /proc/sys.                                         */
/* ------------------------------------------------------------------ */
static int is_number(const char *text)
{
    if (text[0] == '\0')
        return 0;                       /* empty text is not a number */

    for (int i = 0; text[i] != '\0'; i++) {
        if (!isdigit((unsigned char)text[i]))
            return 0;                   /* found a letter, so not a number */
    }
    return 1;                           /* every character was a digit */
}

/* ------------------------------------------------------------------ */
/* Reads /proc/<pid>/stat and fills in the ProcInfo struct.            */
/*                                                                     */
/* The stat file is one long line, for example:                        */
/*   1234 (bash) S 1200 1234 1234 34816 ... 0 20 0 1 ...               */
/*   pid  name   state ppid ...                    nice is field 19    */
/*                                                                     */
/* The name is inside ( ) and can contain spaces, e.g. "(Web Content)".*/
/* So we find the LAST ')' and read the other fields after it.         */
/* ------------------------------------------------------------------ */
int read_proc_info(int pid, struct ProcInfo *info)
{
    char path[64];
    char line[1024];

    /* Build the file name, e.g. "/proc/1234/stat". */
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    FILE *file = fopen(path, "r");
    if (file == NULL)
        return -1;                      /* process does not exist (or ended) */

    if (fgets(line, sizeof(line), file) == NULL) {
        fclose(file);
        return -1;                      /* could not read the line */
    }
    fclose(file);

    /* Find where the name starts '(' and ends ')'. */
    char *open  = strchr(line, '(');
    char *close = strrchr(line, ')');
    if (open == NULL || close == NULL || close <= open || close[1] != ' ')
        return -1;

    /* Copy the name (the text between the brackets). */
    int len = close - open - 1;
    if (len > 63)
        len = 63;
    strncpy(info->name, open + 1, len);
    info->name[len] = '\0';

    info->pid = pid;

    /* After ") " come: state, ppid, then 14 fields we skip, then nice.
       %*s means "read one word and throw it away". */
    int count = sscanf(close + 2,
        "%c %d %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %d",
        &info->state, &info->ppid, &info->nice);

    if (count != 3)
        return -1;                      /* line was not in the format we expect */

    return 0;                           /* success */
}

/* ------------------------------------------------------------------ */
/* Feature 1: list every process.                                      */
/* Opens the /proc folder, goes through each entry, and for each one   */
/* whose name is a number (a PID) reads and prints its information.    */
/* ------------------------------------------------------------------ */
void list_processes(void)
{
    DIR *dir = opendir("/proc");        /* open the /proc folder */
    if (dir == NULL) {
        perror("opendir /proc");        /* print the reason it failed */
        return;
    }

    printf("%-7s %-7s %-6s %-5s %s\n", "PID", "PPID", "STATE", "NICE", "NAME");
    printf("------------------------------------------------\n");

    struct dirent *entry;
    int total = 0;

    /* readdir gives us one folder entry each time, and NULL at the end. */
    while ((entry = readdir(dir)) != NULL) {
        if (!is_number(entry->d_name))
            continue;                   /* not a PID folder, skip it */

        int pid = atoi(entry->d_name);  /* turn "1234" into 1234 */
        struct ProcInfo info;

        /* A process can end while we are reading, so check the result. */
        if (read_proc_info(pid, &info) == 0) {
            printf("%-7d %-7d %-6c %-5d %s\n",
                   info.pid, info.ppid, info.state, info.nice, info.name);
            total++;
        }
    }

    closedir(dir);                      /* always close what we open */
    printf("------------------------------------------------\n");
    printf("Total processes: %d\n", total);
}

/* ------------------------------------------------------------------ */
/* Feature 2: show details of one process.                             */
/* Reads two files:                                                    */
/*   /proc/<pid>/cmdline : the full command that started the process   */
/*   /proc/<pid>/status  : readable "Key: value" lines about it        */
/* ------------------------------------------------------------------ */
void show_process_details(int pid)
{
    char path[64];
    char line[256];

    /* --- Part A: the command line --- */
    snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        printf("No process with PID %d.\n", pid);
        return;
    }

    /* In cmdline the words are separated by '\0' instead of spaces,
       so we read it as raw bytes and swap each '\0' for a space. */
    char cmd[512];
    size_t n = fread(cmd, 1, sizeof(cmd) - 1, file);
    fclose(file);
    for (size_t i = 0; i < n; i++) {
        if (cmd[i] == '\0')
            cmd[i] = ' ';
    }
    cmd[n] = '\0';

    printf("\nDetails of process %d\n", pid);
    printf("------------------------------\n");
    /* Kernel threads (like kworker) and zombies (finished processes)
       have an empty command line, so we say which one it is. */
    if (n > 0) {
        printf("Command : %s\n", cmd);
    } else {
        struct ProcInfo info;
        if (read_proc_info(pid, &info) == -1)
            printf("Command : [unavailable: process may have ended]\n");
        else if (info.state == 'Z')
            printf("Command : [none: zombie, finished but not yet reaped]\n");
        else
            printf("Command : [empty]\n");
    }

    /* --- Part B: chosen lines from the status file --- */
    snprintf(path, sizeof(path), "/proc/%d/status", pid);
    file = fopen(path, "r");
    if (file == NULL) {
        printf("Process ended while reading.\n");
        return;
    }

    /* Read the file one line at a time and print only the lines we want. */
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strncmp(line, "Name:",    5) == 0 ||   /* program name         */
            strncmp(line, "State:",   6) == 0 ||   /* running, sleeping... */
            strncmp(line, "PPid:",    5) == 0 ||   /* parent PID           */
            strncmp(line, "Uid:",     4) == 0 ||   /* owner user ID        */
            strncmp(line, "Threads:", 8) == 0 ||   /* number of threads    */
            strncmp(line, "VmSize:",  7) == 0 ||   /* total virtual memory */
            strncmp(line, "VmRSS:",   6) == 0) {   /* memory in RAM now    */
            printf("%s", line);
        }
    }
    fclose(file);
}

/* ------------------------------------------------------------------ */
/* Feature 3 (unique): process tree.                                   */
/*                                                                     */
/* Step 1: read every process into an array (we need their PPIDs).     */
/* Step 2: print the root, then find every process whose PPID is the   */
/*         root's PID (its children) and print them one level deeper.  */
/*         Each child does the same for its own children (recursion).  */
/* ------------------------------------------------------------------ */

static struct ProcInfo all_procs[MAX_PROCS];   /* every process we found */
static int proc_count = 0;                     /* how many are in the array */

/* Fills the array 'list' with up to 'max' processes from /proc.
   Returns how many it found. The UI panel (ui_procs.c) uses this too. */
int get_all_processes(struct ProcInfo list[], int max)
{
    int count = 0;

    DIR *dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir /proc");
        return 0;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < max) {
        if (!is_number(entry->d_name))
            continue;
        if (read_proc_info(atoi(entry->d_name), &list[count]) == 0)
            count++;
    }
    closedir(dir);
    return count;
}

/* Step 1: fill all_procs[] from /proc. */
static void load_all_processes(void)
{
    proc_count = get_all_processes(all_procs, MAX_PROCS);
}

/* Step 2: print one process, then all its children, indented by depth. */
static void print_tree(int pid, const char *name, int depth)
{
    /* Two spaces for each level, then "|-" to show the branch. */
    for (int i = 0; i < depth; i++)
        printf("  ");
    if (depth > 0)
        printf("|- ");
    printf("%s (%d)\n", name, pid);

    /* Look through every process to find children of this one. */
    for (int i = 0; i < proc_count; i++) {
        if (all_procs[i].ppid == pid && all_procs[i].pid != pid) {
            /* Recursion: the child prints itself and its own children. */
            print_tree(all_procs[i].pid, all_procs[i].name, depth + 1);
        }
    }
}

void show_process_tree(int root_pid)
{
    load_all_processes();

    /* Find the root process so we can print its name. */
    for (int i = 0; i < proc_count; i++) {
        if (all_procs[i].pid == root_pid) {
            print_tree(root_pid, all_procs[i].name, 0);
            return;
        }
    }
    printf("No process with PID %d.\n", root_pid);
}
