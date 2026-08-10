#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include "screen.h"
#include "receiver.h"

#define DEFAULT_PORT  5555
#define MAX_INPUT_LEN 512

/* socket fd, visible to the signal handler */
static volatile int sock_fd = -1;

static void usage(const char *prog) {
    fprintf(stderr, "Usage: %s <host> [port]\n", prog);
    fprintf(stderr, "  host          Server hostname or IP address\n");
    fprintf(stderr, "  port          Server port (default: %d)\n", DEFAULT_PORT);
    exit(EXIT_FAILURE);
}

static void shutdown_client(void) {
    if (sock_fd >= 0) {
        /* send /exit so the server does a clean teardown */
        const char *bye = "/exit\n";
        send(sock_fd, bye, strlen(bye), MSG_NOSIGNAL);
        shutdown(sock_fd, SHUT_RDWR);
        close(sock_fd);
        sock_fd = -1;
    }
    /* restore cursor / terminal state if needed */
    printf("\r\033[2KBye.\n");
    fflush(stdout);
}

static void handle_signal(int sig) {
    (void)sig;
    shutdown_client();
    _exit(0);
}

int main(int argc, char *argv[]) {
    if (argc < 2) usage(argv[0]);

    const char *host = argv[1];
    int port = (argc >= 3) ? atoi(argv[2]) : DEFAULT_PORT;
    if (port <= 0 || port > 65535) {
        fprintf(stderr, "Invalid port: %s\n", argv[2]);
        exit(EXIT_FAILURE);
    }

    /* resolve host */
    struct addrinfo hints = {0}, *res = NULL;
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%d", port);
    if (getaddrinfo(host, port_str, &hints, &res) != 0 || !res) {
        fprintf(stderr, "Could not resolve host '%s'\n", host);
        exit(EXIT_FAILURE);
    }

    sock_fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock_fd < 0) { perror("socket"); exit(EXIT_FAILURE); }

    if (connect(sock_fd, res->ai_addr, res->ai_addrlen) < 0) {
        perror("connect"); exit(EXIT_FAILURE);
    }
    freeaddrinfo(res);

    /* ignore SIGPIPE — handle broken pipe via send() return value instead */
    signal(SIGPIPE, SIG_IGN);

    /* Ctrl+C and SIGTERM do a clean disconnect */
    signal(SIGINT,  handle_signal);
    signal(SIGTERM, handle_signal);

    screen_init();

    /* start receiver thread — pass a plain (non-volatile) copy of the fd */
    int recv_fd = sock_fd;
    pthread_t recv_tid;
    if (pthread_create(&recv_tid, NULL, receiver_thread_fn, &recv_fd) != 0) {
        perror("pthread_create");
        exit(EXIT_FAILURE);
    }
    pthread_detach(recv_tid);

    /*
     * Main thread: stdin input loop.
     * Uses fgets so the user can edit the line before pressing Enter.
     * Ctrl+D (EOF) is treated the same as /exit.
     */
    char input[MAX_INPUT_LEN];

    while (!server_disconnected) {
        /* draw the prompt */
        printf("\r\033[2K> ");
        fflush(stdout);

        if (!fgets(input, sizeof(input), stdin)) {
            /* Ctrl+D or stdin closed */
            break;
        }

        /* strip trailing newline */
        size_t len = strlen(input);
        if (len > 0 && input[len - 1] == '\n') input[--len] = '\0';
        if (len > 0 && input[len - 1] == '\r') input[--len] = '\0';

        if (len == 0) continue;

        /* keep screen module in sync for prompt redraw */
        screen_set_input(input);

        /* local /exit handling — also recognised by the server via CMD_QUIT */
        if (strcmp(input, "/exit") == 0 || strcmp(input, "/quit") == 0) {
            screen_set_input("");
            break;
        }

        /* send the line to the server */
        char wire[MAX_INPUT_LEN + 2];
        snprintf(wire, sizeof(wire), "%s\n", input);
        if (send(sock_fd, wire, strlen(wire), MSG_NOSIGNAL) <= 0)
            break; /* server gone */

        /* clear input buffer after send so prompt redraws clean */
        screen_set_input("");
    }

    shutdown_client();
    return 0;
}
