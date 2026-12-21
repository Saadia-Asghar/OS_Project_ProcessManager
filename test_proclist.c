/*
 * test_proclist.c
 * Small program to test Saadia's part on its own, outside the main
 * menu (main.c).
 *
 * Build:  make test_proclist
 * Usage:
 *   ./test_proclist list
 *   ./test_proclist details <pid>
 *   ./test_proclist tree [pid]      (default pid is 1)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "proclist.h"

int main(int argc, char *argv[])
{
    if (argc >= 2 && strcmp(argv[1], "list") == 0) {
        list_processes();
    } else if (argc >= 3 && strcmp(argv[1], "details") == 0) {
        show_process_details(atoi(argv[2]));
    } else if (argc >= 2 && strcmp(argv[1], "tree") == 0) {
        int root = (argc >= 3) ? atoi(argv[2]) : 1;
        show_process_tree(root);
    } else {
        printf("Usage: %s list | details <pid> | tree [pid]\n", argv[0]);
        return 1;
    }
    return 0;
}
