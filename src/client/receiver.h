#ifndef RECEIVER_H
#define RECEIVER_H

/*
 * Background thread: reads lines from the server socket and passes them
 * to screen_print_message().  Exits when the connection drops.
 * arg is an int* pointing to the socket fd (not heap-allocated; owned by main).
 */
void *receiver_thread_fn(void *arg);

/* Set to 1 by the receiver thread when the server closes the connection */
extern volatile int server_disconnected;

#endif /* RECEIVER_H */
