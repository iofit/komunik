#include "screen.h"
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#define MAX_INPUT_DISPLAY 512

/* ANSI: move cursor to column 1, erase entire line */
#define ANSI_CLEAR_LINE "\r\033[2K"
#define PROMPT          "> "

static pthread_mutex_t screen_mutex = PTHREAD_MUTEX_INITIALIZER;
static char current_input[MAX_INPUT_DISPLAY] = {0};

void screen_init(void) {
    /* nothing to initialise beyond the static mutex */
}

void screen_set_input(const char *line) {
    pthread_mutex_lock(&screen_mutex);
    strncpy(current_input, line, MAX_INPUT_DISPLAY - 1);
    current_input[MAX_INPUT_DISPLAY - 1] = '\0';
    pthread_mutex_unlock(&screen_mutex);
}

void screen_print_message(const char *msg) {
    pthread_mutex_lock(&screen_mutex);
    /* erase the prompt line, print the message, then redraw the prompt */
    printf(ANSI_CLEAR_LINE "%s\n" PROMPT "%s", msg, current_input);
    fflush(stdout);
    pthread_mutex_unlock(&screen_mutex);
}
