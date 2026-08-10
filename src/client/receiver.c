#include "receiver.h"
#include "screen.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#define RECV_BUF 1024

/* shared flag: set to 1 when the server closes the connection */
volatile int server_disconnected = 0;

void *receiver_thread_fn(void *arg) {
    int fd = *((int *)arg);
    char buf[RECV_BUF];
    char line[RECV_BUF];
    size_t line_len = 0;

    while (1) {
        int n = recv(fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            server_disconnected = 1;
            screen_print_message("\033[31m[disconnected from server]\033[0m");
            break;
        }
        buf[n] = '\0';

        /* server sends newline-delimited messages; buffer and flush per line */
        for (int i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\n') {
                line[line_len] = '\0';
                if (line_len > 0)
                    screen_print_message(line);
                line_len = 0;
            } else if (c != '\r' && line_len < sizeof(line) - 1) {
                line[line_len++] = c;
            }
        }
    }
    return NULL;
}
