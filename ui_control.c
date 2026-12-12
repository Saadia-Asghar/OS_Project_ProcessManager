/*
 * ui_control.c
 * Control panel of the optional ncurses UI (Panel 3).
 * Written by: Ali Abbas
 *
 * What the panel does:
 *   - pick a target process: Up/Down in the list, or press P and type a PID
 *   - shows the target's name, state and nice value
 *   - K = SIGTERM, X = SIGKILL (asks y/n), S = SIGSTOP, C = SIGCONT
 *   - + / - = raise / lower the nice value by 1
 *   - the result or error is shown in a status bar at the bottom
 *   - 1, 2 or Q leaves the panel (ui_main.c then switches panels)
 *
 * Why "P" to type a PID: the digits 1 and 2 already switch panels, so
 * digits only go into the PID box while it is open (P ... Enter).
 *
 * The real work is done by control.c (send_signal, get_nice, set_nice);
 * this file only draws the screen and reads keys.
 */

#include <ncurses.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include "control.h"
#include "proclist.h"
#include "utils.h"
#include "ui_control.h"

#define MAX_ROWS 4096

static struct ProcInfo procs[MAX_ROWS];   /* data read from /proc */
static int  proc_count = 0;
static char status[160] = "Pick a process with Up/Down, or press P to type a PID.";

/* Writes a message into the status bar (printf style). */
static void set_status(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(status, sizeof(status), fmt, args);
    va_end(args);
}

/* Finds the row index of a PID in procs[], or -1. */
static int find_row(int pid)
{
    for (int i = 0; i < proc_count; i++)
        if (procs[i].pid == pid)
            return i;
    return -1;
}

/* Sends a signal to the target and writes the outcome to the status bar. */
static void do_signal(int pid, int sig)
{
    if (send_signal(pid, sig) == -1) {
        set_status("%s to %d failed: %s", signal_name(sig), pid, control_error_text(errno));
        return;
    }
    napms(150);                              /* let the kernel act */
    char state = get_proc_state(pid, NULL, 0);
    if (state == '?')
        set_status("Sent %s to %d. The process has ended.", signal_name(sig), pid);
    else
        set_status("Sent %s to %d. It is now %s (%c).", signal_name(sig), pid,
                   state_name(state), state);
}

/* Changes the nice value of the target by 'step' (+1 or -1). */
static void do_nice(int pid, int step)
{
    int current;
    if (get_nice(pid, &current) == -1) {
        set_status("Cannot read the nice value of %d: %s", pid, control_error_text(errno));
        return;
    }
    int wanted = current + step;
    if (wanted < -20 || wanted > 19) {
        set_status("Nice value is already at the limit (%d). The range is -20 to 19.", current);
        return;
    }
    if (set_nice(pid, wanted) == -1) {
        set_status("Nice %d -> %d failed: %s", current, wanted, control_error_text(errno));
        return;
    }
    set_status("Nice value of %d changed from %d to %d.", pid, current, wanted);
}

/* Asks a y/n question in the status bar. Returns 1 for y. */
static int ask_yes_no(const char *question)
{
    move(LINES - 2, 0);
    clrtoeol();
    attron(A_BOLD);
    mvprintw(LINES - 2, 0, "%.*s", COLS - 1, question);
    attroff(A_BOLD);
    refresh();
    timeout(-1);                             /* wait as long as needed */
    int key = getch();
    timeout(2000);
    return key == 'y' || key == 'Y';
}

/* ---- The panel itself. ---- */
int control_panel(void)
{
    int  selected  = 0;       /* highlighted row in the list             */
    int  top       = 0;       /* first row shown (for scrolling)         */
    int  target    = 0;       /* PID the keys act on (0 = none yet)      */
    int  editing   = 0;       /* 1 while the PID box is open             */
    char pid_box[12] = "";    /* digits typed so far                     */

    keypad(stdscr, TRUE);     /* let getch() return KEY_UP, KEY_DOWN    */
    timeout(2000);            /* refresh the data every 2 seconds        */

    while (1) {
        /* 1. Fresh data from /proc (Saadia's function in proclist.c). */
        proc_count = get_all_processes(procs, MAX_ROWS);
        if (target == 0 && proc_count > 0)
            target = procs[selected < proc_count ? selected : 0].pid;
        if (!editing) {                      /* keep the highlight on the target */
            int row = find_row(target);
            if (row >= 0)
                selected = row;
        }
        if (selected >= proc_count) selected = proc_count - 1;
        if (selected < 0)           selected = 0;

        /* 2. Rows that fit: 0 tabs, 1 PID box, 2-4 target info, 5 header,
              then the list, then LINES-2 status and LINES-1 help. */
        int list_top = 6;
        int height = LINES - list_top - 2;
        if (height < 1) height = 1;
        if (selected < top)           top = selected;
        if (selected >= top + height) top = selected - height + 1;

        /* 3. Draw. */
        clear();
        attron(A_BOLD);
        mvprintw(0, 0, "[1] Run   [2] Processes   [3] Control");
        attroff(A_BOLD);

        if (editing) {
            attron(A_REVERSE);
            mvprintw(1, 0, " Type PID: %-10s ", pid_box);
            attroff(A_REVERSE);
            printw("  Enter: use it   Esc: cancel");
        } else {
            mvprintw(1, 0, "Target PID: %d", target);
        }

        char name[64];
        char state = get_proc_state(target, name, sizeof(name));
        int nice_value;
        if (target > 0 && state != '?' && get_nice(target, &nice_value) == 0) {
            mvprintw(2, 2, "Name : %s", name);
            mvprintw(3, 2, "State: %c (%s)", state, state_name(state));
            mvprintw(4, 2, "Nice : %d   (-20 = highest priority, 19 = lowest)", nice_value);
        } else if (target > 0) {
            mvprintw(2, 2, "No process with PID %d (it may have ended).", target);
        }

        attron(A_UNDERLINE);
        mvprintw(5, 0, "%-7s %-7s %-6s %-5s %-*s", "PID", "PPID", "STATE", "NICE",
                 COLS > 30 ? COLS - 30 : 1, "NAME");
        attroff(A_UNDERLINE);
        for (int i = 0; i < height && top + i < proc_count; i++) {
            struct ProcInfo *p = &procs[top + i];
            if (top + i == selected)
                attron(A_REVERSE);
            mvprintw(list_top + i, 0, "%-7d %-7d %-6c %-5d %.*s",
                     p->pid, p->ppid, p->state, p->nice,
                     COLS > 30 ? COLS - 30 : 1, p->name);
            if (top + i == selected)
                attroff(A_REVERSE);
        }

        attron(A_BOLD);
        mvprintw(LINES - 2, 0, "%.*s", COLS - 1, status);
        attroff(A_BOLD);
        mvprintw(LINES - 1, 0, "%.*s", COLS - 1,
                 "P: type PID  K: term  X: kill  S: stop  C: cont  +/-: nice  1-2: panels  Q: quit");
        refresh();

        /* 4. Read a key (or time out after 2 s and refresh). */
        int key = getch();

        /* Ctrl+C in the UI: our SIGINT handler only sets a flag, so the
           UI keeps running; we just say so and redraw the screen. */
        if (sigint_pressed()) {
            set_status("Ctrl+C does not close the manager. Press Q to quit.");
            continue;
        }
        if (key == ERR)
            continue;

        if (editing) {                       /* ---- PID box is open ---- */
            size_t len = strlen(pid_box);
            if (key >= '0' && key <= '9' && len < 9) {
                pid_box[len] = (char)key;
                pid_box[len + 1] = '\0';
            } else if ((key == KEY_BACKSPACE || key == 127 || key == 8) && len > 0) {
                pid_box[len - 1] = '\0';
            } else if (key == '\n' || key == KEY_ENTER) {
                int pid = 0;
                if (sscanf(pid_box, "%d", &pid) == 1 && pid > 0 && pid_exists(pid)) {
                    target = pid;
                    set_status("Target set to %d.", pid);
                } else {
                    set_status("No process with PID '%s'.", pid_box);
                }
                editing = 0;
            } else if (key == 27) {          /* Esc */
                editing = 0;
                set_status("Cancelled.");
            }
            continue;
        }

        switch (key) {                       /* ---- normal keys ---- */
        case KEY_UP:
            if (selected > 0) selected--;
            if (proc_count > 0) target = procs[selected].pid;
            break;
        case KEY_DOWN:
            if (selected < proc_count - 1) selected++;
            if (proc_count > 0) target = procs[selected].pid;
            break;
        case 'p': case 'P':
            editing = 1;
            pid_box[0] = '\0';
            break;
        case 'k': case 'K':
            do_signal(target, SIGTERM);
            break;
        case 'x': case 'X': {
            char question[128];
            snprintf(question, sizeof(question),
                     "SIGKILL %d (%s)? It cannot clean up. y/n", target, name);
            if (ask_yes_no(question))
                do_signal(target, SIGKILL);
            else
                set_status("Cancelled.");
            break;
        }
        case 's': case 'S':
            do_signal(target, SIGSTOP);
            break;
        case 'c': case 'C':
            do_signal(target, SIGCONT);
            break;
        case '+': case '=':                  /* '=' is + without Shift */
            do_nice(target, +1);
            break;
        case '-': case '_':
            do_nice(target, -1);
            break;
        case '1': case '2': case 'q': case 'Q':
            timeout(-1);                     /* back to normal blocking getch */
            return key;                      /* tell ui_main.c to switch */
        }
    }
}
