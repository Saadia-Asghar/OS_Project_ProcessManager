/*
 * ui_procs.c
 * Processes panel of the optional ncurses UI (Panel 2).
 * Written by: Saadia Asghar
 *
 * What the panel does:
 *   - shows a live list of processes that refreshes every 2 seconds
 *   - arrow keys move the highlighted row
 *   - Enter shows full details of the highlighted process
 *   - T switches between the list view and the tree view
 *   - 1, 2, 3 or Q leaves the panel (ui_main.c then switches panels)
 *
 * ncurses basics used here:
 *   clear()        wipe the screen
 *   mvprintw(y,x)  print text at row y, column x
 *   attron/attroff turn a style (like reverse colours) on and off
 *   refresh()      actually show what we drew
 *   getch()        read one key; with timeout(2000) it gives up after
 *                  2 seconds and returns ERR, which we use to refresh
 */

#include <ncurses.h>
#include <stdio.h>
#include "proclist.h"
#include "ui_procs.h"

#define MAX_ROWS 4096

/* One line on the screen: the PID it belongs to and the text to show. */
struct Row {
    int  pid;
    char text[128];
};

static struct ProcInfo procs[MAX_ROWS];   /* data read from /proc   */
static int proc_count = 0;
static struct Row rows[MAX_ROWS];         /* lines to draw          */
static int row_count = 0;

/* ---- Build the rows for the LIST view: one row per process. ---- */
static void build_list_rows(void)
{
    row_count = 0;
    for (int i = 0; i < proc_count && row_count < MAX_ROWS; i++) {
        rows[row_count].pid = procs[i].pid;
        snprintf(rows[row_count].text, sizeof(rows[row_count].text),
                 "%-7d %-7d %-6c %-5d %s",
                 procs[i].pid, procs[i].ppid, procs[i].state,
                 procs[i].nice, procs[i].name);
        row_count++;
    }
}

/* ---- Build the rows for the TREE view (same idea as print_tree in
        proclist.c, but it saves lines into rows[] instead of printing). ---- */
static void add_tree_rows(int pid, const char *name, int depth)
{
    if (row_count >= MAX_ROWS)
        return;

    /* Make the indent: two spaces per level, then "|- ". */
    char indent[64] = "";
    int pos = 0;
    for (int i = 0; i < depth && pos < 50; i++) {
        indent[pos++] = ' ';
        indent[pos++] = ' ';
    }
    indent[pos] = '\0';

    rows[row_count].pid = pid;
    snprintf(rows[row_count].text, sizeof(rows[row_count].text),
             "%s%s%s (%d)", indent, depth > 0 ? "|- " : "", name, pid);
    row_count++;

    /* Add every child of this process, one level deeper (recursion). */
    for (int i = 0; i < proc_count; i++) {
        if (procs[i].ppid == pid && procs[i].pid != pid)
            add_tree_rows(procs[i].pid, procs[i].name, depth + 1);
    }
}

static void build_tree_rows(void)
{
    row_count = 0;
    for (int i = 0; i < proc_count; i++) {
        if (procs[i].pid == 1) {             /* PID 1 is the root of the tree */
            add_tree_rows(1, procs[i].name, 0);
            return;
        }
    }
}

/* ---- Show details of one process. We leave ncurses for a moment,
        reuse show_process_details() from proclist.c, then come back. ---- */
static void show_details_screen(int pid)
{
    def_prog_mode();          /* remember the ncurses screen settings */
    endwin();                 /* go back to the normal terminal       */

    show_process_details(pid);
    printf("\nPress Enter to go back...");
    fflush(stdout);
    while (getchar() != '\n')
        ;                     /* wait for Enter                        */

    reset_prog_mode();        /* return to the ncurses screen          */
    refresh();
}

/* ---- The panel itself. ---- */
int processes_panel(void)
{
    int tree_mode = 0;        /* 0 = list view, 1 = tree view          */
    int selected  = 0;        /* which row is highlighted              */
    int top       = 0;        /* first row shown (for scrolling)       */

    keypad(stdscr, TRUE);     /* let getch() return KEY_UP, KEY_DOWN   */
    timeout(2000);            /* getch() waits at most 2 seconds       */

    while (1) {
        /* 1. Read fresh data from /proc and build the rows. */
        proc_count = get_all_processes(procs, MAX_ROWS);
        if (tree_mode)
            build_tree_rows();
        else
            build_list_rows();

        /* Keep the highlighted row inside the list. */
        if (selected >= row_count) selected = row_count - 1;
        if (selected < 0)          selected = 0;

        /* 2. Work out which rows fit on the screen. */
        int height = LINES - 4;              /* rows left after title and help */
        if (height < 1) height = 1;
        if (selected < top)           top = selected;
        if (selected >= top + height) top = selected - height + 1;

        /* 3. Draw the screen. */
        clear();
        attron(A_BOLD);
        mvprintw(0, 0, "[1] Run   [2] Processes   [3] Control        %s view, %d processes",
                 tree_mode ? "Tree" : "List", proc_count);
        attroff(A_BOLD);
        if (tree_mode)
            mvprintw(1, 0, "PROCESS TREE (name and PID)");
        else
            mvprintw(1, 0, "%-7s %-7s %-6s %-5s %s", "PID", "PPID", "STATE", "NICE", "NAME");

        for (int i = 0; i < height && top + i < row_count; i++) {
            if (top + i == selected)
                attron(A_REVERSE);           /* highlight the selected row */
            mvprintw(2 + i, 0, "%.*s", COLS - 1, rows[top + i].text);
            if (top + i == selected)
                attroff(A_REVERSE);
        }
        mvprintw(LINES - 1, 0, "Up/Down: move   Enter: details   T: list/tree   1-3: panels   Q: quit");
        refresh();

        /* 4. Wait for a key (or 2 seconds, then loop to refresh). */
        int key = getch();
        if (key == ERR)
            continue;                        /* no key: just refresh */

        if (key == KEY_UP && selected > 0)
            selected--;
        else if (key == KEY_DOWN && selected < row_count - 1)
            selected++;
        else if (key == 't' || key == 'T') {
            tree_mode = !tree_mode;          /* switch view */
            selected = 0;
            top = 0;
        }
        else if ((key == '\n' || key == KEY_ENTER) && row_count > 0)
            show_details_screen(rows[selected].pid);
        else if (key == '1' || key == '3' || key == 'q' || key == 'Q') {
            timeout(-1);                     /* back to normal blocking getch */
            return key;                      /* tell ui_main.c to switch */
        }
    }
}
