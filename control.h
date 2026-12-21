/*
 * control.h
 * Part of the Process Manager project (CS311 Operating Systems).
 * Written by: Ali Abbas
 *
 * This file lists the functions that control.c gives to the rest of
 * the program: sending signals (kill / stop / continue), reading and
 * changing priority (nice value), and the safe Ctrl+C handler.
 */

#ifndef CONTROL_H
#define CONTROL_H

/* ---------- Feature 1: kill / stop / continue ---------- */

/* Menu feature: asks for a PID and a signal (SIGTERM, SIGKILL, SIGSTOP,
   SIGCONT), checks it is safe, sends it and prints the result. */
void signal_menu(void);

/* Sends signal 'sig' to 'pid' with kill(). Refuses pid <= 0 (those mean
   "a whole group" or "every process") and the manager's own PID.
   Returns 0 if it worked, -1 if not (errno says why). No printing,
   so signal_menu() decides what to show. */
int send_signal(int pid, int sig);

/* ---------- Feature 2: change priority ---------- */

/* Menu feature: shows the nice value of a PID and lets the user change it. */
void priority_menu(void);

/* Reads the nice value (-20 to 19) of 'pid' into *nice_out.
   Returns 0 if it worked, -1 if not (errno says why). */
int get_nice(int pid, int *nice_out);

/* Sets the nice value of 'pid'. Returns 0 if it worked, -1 if not. */
int set_nice(int pid, int nice_value);

/* ---------- Feature 3: safe Ctrl+C ---------- */

/* Installs our SIGINT handler with sigaction(). Call once at the start
   of main(). After this, Ctrl+C does not end the manager; whatever the
   user was typing is cancelled and the menu is shown again. */
void setup_sigint_handler(void);

/* Returns 1 if Ctrl+C was pressed since the last call, and resets it. */
int sigint_pressed(void);

/* Returns 1 if Ctrl+C was pressed, without resetting it. */
int sigint_pending(void);

/* ---------- Small helpers used by the UI panel too ---------- */

/* Short name of a signal, e.g. SIGTERM -> "SIGTERM". */
const char *signal_name(int sig);

/* Words for a state letter, e.g. 'T' -> "stopped". */
const char *state_name(char state);

/* A friendly explanation of an errno value from kill() or setpriority(). */
const char *control_error_text(int err);

#endif
