/*
 * ui_create.c
 * Run panel of the optional ncurses UI (Panel 1).
 * Written by: Zakarya Ahmad
 *
 * What the panel does:
 *   - F = type a command and run it in the foreground (leaves ncurses
 *     while it runs, so the program can use the whole terminal)
 *   - B = type a command and start it in the background
 *   - lists the background jobs and how each one ended, refreshed live
 *   - C = clear the jobs that have ended
 *   - 2, 3 or Q leaves the panel
 *
 * The real work is done by create.c; this file only draws and reads keys.
 */

#include <ncurses.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include "create.h"
#include "control.h"
#include "ui_create.h"

static char status_line[256] = "Press F or B to run a command.";

static void set_status(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(status_line, sizeof(status_line), fmt, args);
    va_end(args);
}

static const char *error_text(int err)
{
    if (err == EINVAL) return "invalid command (check the quotes)";
    if (err == EAGAIN) return "too many jobs or processes";
    return strerror(err);
}

static void do_foreground(const char *cmd)
{
    def_prog_mode();              /* remember the ncurses settings */
    endwin();                     /* give the terminal to the child */

    int status;
    int pid = run_foreground(cmd, &status);
    int err = errno;
    sigint_pressed();             /* a Ctrl+C here was meant for the child */

    if (pid == -1) {
        set_status("Could not run it: %s", error_text(err));
    } else {
        char how[128];
        describe_status(status, how, sizeof(how));
        set_status("Process %d %s", pid, how);
        printf("\n[%s] Press Enter to go back...", status_line);
        fflush(stdout);
        int c;
        while ((c = getchar()) != '\n') {
            if (c == EOF) {       /* Ctrl+D or an interrupted read */
                clearerr(stdin);
                break;
            }
        }
    }

    reset_prog_mode();
    refresh();
}

static void do_background(const char *cmd)
{
    int pid = run_background(cmd, 1);
    if (pid == -1)
        set_status("Could not start it: %s", error_text(errno));
    else
        set_status("Started '%s' with PID %d (its output is hidden).", cmd, pid);
}

int run_panel(void)
{
    char mode = 0;                /* 'f' or 'b' while the command box is open */
    char box[256] = "";

    keypad(stdscr, TRUE);

    while (1) {
        struct Job list[MAX_JOBS];
        int n = get_jobs(list, MAX_JOBS);

        erase();
        attron(A_BOLD);
        mvprintw(0, 0, "[1] Run   [2] Processes   [3] Control");
        attroff(A_BOLD);

        if (mode) {
            attron(A_REVERSE);
            mvprintw(2, 0, " %s command: %s ", mode == 'f' ? "Foreground" : "Background", box);
            attroff(A_REVERSE);
            mvprintw(3, 0, "Enter: run   Esc: cancel");
        } else {
            mvprintw(2, 0, "F: run in foreground   B: run in background");
        }

        attron(A_UNDERLINE);
        mvprintw(5, 0, "%-8s %-28s %s", "PID", "COMMAND", "RESULT");
        attroff(A_UNDERLINE);
        if (n == 0)
            mvprintw(6, 0, "No background jobs yet.");
        for (int i = 0; i < n && 6 + i < LINES - 2; i++) {
            char how[128] = "running or stopped";
            if (list[i].done)
                describe_status(list[i].status, how, sizeof(how));
            char line[256];
            snprintf(line, sizeof(line), "%-8d %-28.28s %s", list[i].pid, list[i].cmd, how);
            mvprintw(6 + i, 0, "%.*s", COLS - 1, line);
        }

        attron(A_BOLD);
        mvprintw(LINES - 2, 0, "%.*s", COLS - 1, status_line);
        attroff(A_BOLD);
        mvprintw(LINES - 1, 0, "%.*s", COLS - 1,
                 "F: foreground  B: background  C: clear ended  2-3: panels  Q: quit");
        refresh();

        timeout(500);             /* redraw twice a second so results appear */
        int key = getch();

        if (sigint_pressed()) {
            mode = 0;
            set_status("Ctrl+C does not close the manager. Press Q to quit.");
            continue;
        }
        if (key == ERR)
            continue;

        if (mode) {               /* ---- command box is open: keys are text ---- */
            size_t len = strlen(box);
            if (key == '\n' || key == KEY_ENTER) {
                char m = mode;
                mode = 0;
                if (m == 'f')
                    do_foreground(box);
                else
                    do_background(box);
            } else if (key == 27) {
                mode = 0;
                set_status("Cancelled.");
            } else if ((key == KEY_BACKSPACE || key == 127 || key == 8) && len > 0) {
                box[len - 1] = '\0';
            } else if (key >= 32 && key < 127 && len < sizeof(box) - 1) {
                box[len] = (char)key;
                box[len + 1] = '\0';
            }
            continue;
        }

        switch (key) {
        case 'f': case 'F': mode = 'f'; box[0] = '\0'; break;
        case 'b': case 'B': mode = 'b'; box[0] = '\0'; break;
        case 'c': case 'C':
            clear_finished_jobs();
            set_status("Cleared the jobs that had ended.");
            break;
        case '2': case '3': case 'q': case 'Q':
            timeout(-1);
            return key;
        }
    }
}
