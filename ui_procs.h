/*
 * ui_procs.h
 * Processes panel of the optional ncurses UI.
 * Written by: Saadia Asghar
 */
#ifndef UI_PROCS_H
#define UI_PROCS_H

/* Shows the Processes panel until the user presses a key that leaves it.
   ncurses must already be started (initscr) by ui_main.c.
   Returns the key that was pressed to leave: '1', '2', '3' or 'q',
   so ui_main.c knows which panel to show next. */
int processes_panel(void);

#endif
