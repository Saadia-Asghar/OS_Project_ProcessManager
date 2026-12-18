/*
 * ui_create.h
 * Run panel of the optional ncurses UI.
 * Written by: Zakarya Ahmad
 */
#ifndef UI_CREATE_H
#define UI_CREATE_H

/* Shows the Run panel until the user presses a key that leaves it.
   ncurses must already be started (initscr).
   Returns the key that was pressed to leave: '2', '3' or 'q',
   so the caller knows which panel to show next. */
int run_panel(void);

#endif
