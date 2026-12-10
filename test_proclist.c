/*
 * test_proclist.c
 * Small program to test Saadia's part on its own, before it is joined
 * into the main menu (main.c) and the UI frame (ui_main.c).
 *
 * Build:  gcc -Wall -o test_proclist test_proclist.c proclist.c ui_procs.c -lncurses
 * Usage:
 *   ./test_proclist list
 *   ./test_proclist details <pid>
 *   ./test_proclist tree [pid]      (default pid is 1)
 *   ./test_proclist ui              (opens the Processes panel; Q to quit)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ncurses.h>
#include "proclist.h"
#include "ui_procs.h"

int main(int argc, char *argv[])
{
    if (argc >= 2 && strcmp(argv[1], "list") == 0) {
        list_processes();
    } else if (argc >= 3 && strcmp(argv[1], "details") == 0) {
        show_process_details(atoi(argv[2]));
    } else if (argc >= 2 && strcmp(argv[1], "tree") == 0) {
        int root = (argc >= 3) ? atoi(argv[2]) : 1;
        show_process_tree(root);
    } else if (argc >= 2 && strcmp(argv[1], "ui") == 0) {
        initscr();            /* start ncurses (ui_main.c does this in the real program) */
        cbreak();             /* keys arrive at once, without Enter */
        noecho();             /* do not print the keys typed        */
        processes_panel();
        endwin();             /* back to the normal terminal        */
    } else {
        printf("Usage: %s list | details <pid> | tree [pid] | ui\n", argv[0]);
        return 1;
    }
    return 0;
}
