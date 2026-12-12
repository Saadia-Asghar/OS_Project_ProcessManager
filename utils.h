/*
 * utils.h
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Ali Abbas
 *
 * Small helpers shared by every module: reading a line or a number
 * from the keyboard safely, asking yes/no, reading a small file, and
 * checking whether a PID exists.
 */

#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>   /* size_t */

/* Return values of the read_... helpers. */
#define READ_OK           0   /* got a valid answer                       */
#define READ_INVALID     -1   /* user typed something that is not valid   */
#define READ_INTERRUPTED -2   /* Ctrl+C was pressed while waiting         */
#define READ_EOF         -3   /* input ended (Ctrl+D, or a closed pipe)   */

/* True for READ_INTERRUPTED and READ_EOF: the user cancelled the question. */
#define READ_CANCELLED(r) ((r) <= READ_INTERRUPTED)

/* Prints 'prompt', reads one line into 'buf' (without the '\n').
   Returns READ_OK, READ_INTERRUPTED or READ_EOF. */
int read_line(const char *prompt, char *buf, size_t size);

/* Prints 'prompt' and reads a whole number into *out.
   Rejects text such as "12abc", "", or numbers that do not fit in an int.
   Returns READ_OK, READ_INVALID, READ_INTERRUPTED or READ_EOF. */
int read_int(const char *prompt, int *out);

/* Same as read_int, but the number must also be between min and max. */
int read_int_range(const char *prompt, int min, int max, int *out);

/* Asks a yes/no question. Returns 1 for y/yes, 0 for anything else. */
int confirm(const char *prompt);

/* Reads up to size-1 bytes of a small file (e.g. /proc/1234/stat) into buf
   and ends it with '\0'. Returns the number of bytes read, or -1 on error
   (errno is set, so the caller can use perror). */
int read_small_file(const char *path, char *buf, size_t size);

/* Returns 1 if a process with this PID exists, 0 if not.
   Uses kill(pid, 0): signal 0 sends nothing, it only checks. */
int pid_exists(int pid);

/* Reads the state letter (R, S, D, Z, T ...) and the short name of a
   process from /proc/<pid>/stat. 'name' may be NULL.
   Returns the state letter, or '?' if the process cannot be read. */
char get_proc_state(int pid, char *name, size_t name_size);

#endif
