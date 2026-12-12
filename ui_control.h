/*
 * ui_control.h
 * Control panel of the optional ncurses UI.
 * Written by: Ali Abbas
 */
#ifndef UI_CONTROL_H
#define UI_CONTROL_H

/* Shows the Control panel until the user presses a key that leaves it.
   ncurses must already be started (initscr) by ui_main.c.
   Returns the key that was pressed to leave: '1', '2' or 'q',
   so ui_main.c knows which panel to show next. */
int control_panel(void);

#endif
