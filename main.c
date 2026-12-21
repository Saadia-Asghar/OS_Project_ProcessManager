/*
 * main.c
 * Part of the Process Manager project (CS311 Operating Systems).
 *
 * Sets up the signal handlers, then shows the text menu (./procman).
 */

#include <stdio.h>
#include "create.h"
#include "proclist.h"
#include "control.h"
#include "utils.h"

static void run_menu(void)
{
    while (1) {
        report_finished_jobs();
        printf("\n===== Process Manager =====\n");
        printf("1. Run a command (foreground)\n");
        printf("2. Run a command (background)\n");
        printf("3. Wait for a background job\n");
        printf("4. List all processes\n");
        printf("5. Show process details\n");
        printf("6. Show process tree\n");
        printf("7. Kill / stop / continue a process\n");
        printf("8. Change priority\n");
        printf("0. Exit\n");

        int choice, pid;
        int r = read_int("Choice: ", &choice);
        if (r == READ_INTERRUPTED)
            continue;
        if (r == READ_EOF)
            break;
        if (r != READ_OK) {
            printf("Please type a number from 0 to 8.\n");
            continue;
        }

        switch (choice) {
        case 0: printf("Bye.\n"); return;
        case 1: run_foreground_menu(); break;
        case 2: run_background_menu(); break;
        case 3: wait_menu();           break;
        case 4: list_processes();      break;
        case 5:
            r = read_int("Enter PID: ", &pid);
            if (r == READ_OK && pid > 0)
                show_process_details(pid);
            else if (!READ_CANCELLED(r))
                printf("Invalid PID.\n");
            break;
        case 6:
            r = read_int("Root PID (1 for the whole tree): ", &pid);
            if (r == READ_OK && pid > 0)
                show_process_tree(pid);
            else if (!READ_CANCELLED(r))
                printf("Invalid PID.\n");
            break;
        case 7: signal_menu();   break;
        case 8: priority_menu(); break;
        default: printf("Please type a number from 0 to 8.\n");
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc != 1) {
        fprintf(stderr, "Usage: %s   (no arguments)\n", argv[0]);
        return 1;
    }

    setup_sigint_handler();
    setup_sigchld_handler();
    run_menu();
    return 0;
}
