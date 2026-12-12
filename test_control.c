/*
 * test_control.c
 * Small program to test Ali's part on its own, before it is joined
 * into the main menu (main.c) and the UI frame (ui_main.c).
 *
 * Build:  gcc -Wall -o test_control test_control.c control.c utils.c proclist.c ui_control.c -lncurses
 * Usage:
 *   ./test_control signal      (kill / stop / continue menu)
 *   ./test_control priority    (show and change nice value)
 *   ./test_control ctrlc       (small menu loop to try Ctrl+C; 0 to exit)
 *   ./test_control ui          (opens the Control panel; Q to quit)
 *
 * Tip: start a target first in another terminal:  sleep 300 &
 */
#include <stdio.h>
#include <string.h>
#include <ncurses.h>
#include "control.h"
#include "utils.h"
#include "ui_control.h"

/* A tiny copy of the menu loop main.c will have, to show Ctrl+C. */
static void ctrlc_demo(void)
{
    while (1) {
        printf("\n--- Ctrl+C test menu ---\n");
        printf("1. Kill / stop / continue\n");
        printf("2. Change priority\n");
        printf("0. Exit\n");

        int choice;
        int r = read_int("Choice: ", &choice);
        if (r == READ_INTERRUPTED)
            continue;                 /* Ctrl+C: just show the menu again */
        if (r == READ_EOF)
            break;                    /* Ctrl+D: leave                    */
        if (r == READ_INVALID) {
            printf("Please type a number.\n");
            continue;
        }
        if (choice == 0)
            break;
        else if (choice == 1)
            signal_menu();
        else if (choice == 2)
            priority_menu();
        else
            printf("No such option.\n");
    }
    printf("Bye.\n");
}

int main(int argc, char *argv[])
{
    setup_sigint_handler();           /* main.c does this at start-up */

    if (argc >= 2 && strcmp(argv[1], "signal") == 0) {
        signal_menu();
    } else if (argc >= 2 && strcmp(argv[1], "priority") == 0) {
        priority_menu();
    } else if (argc >= 2 && strcmp(argv[1], "ctrlc") == 0) {
        ctrlc_demo();
    } else if (argc >= 2 && strcmp(argv[1], "ui") == 0) {
        initscr();                    /* ui_main.c does this in the real program */
        cbreak();
        noecho();
        control_panel();
        endwin();
    } else {
        printf("Usage: %s signal | priority | ctrlc | ui\n", argv[0]);
        return 1;
    }
    return 0;
}
