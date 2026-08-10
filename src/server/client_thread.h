#ifndef CLIENT_THREAD_H
#define CLIENT_THREAD_H

/*
 * Entry point for each client's pthread.
 * arg is a heap-allocated int* containing the client's socket fd.
 * The thread frees it before returning.
 */
void *client_thread_fn(void *arg);

#endif /* CLIENT_THREAD_H */
