#ifndef SCREEN_H
#define SCREEN_H

#include <stddef.h>

/*
 * Initialise the screen mutex and store the current input line so the
 * prompt can be redrawn after each incoming message.
 */
void screen_init(void);

/*
 * Print an incoming message from the server.
 * Clears the current prompt line, prints the message, then redraws the prompt
 * with whatever the user has typed so far.  Thread-safe.
 */
void screen_print_message(const char *msg);

/*
 * Update the locally buffered input line (used when redrawing the prompt).
 * Call this from the stdin reader thread whenever the input buffer changes.
 */
void screen_set_input(const char *line);

#endif /* SCREEN_H */
