#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>

#include "types.h"
#include "user_mgmt.h"
#include "party_mgmt.h"
#include "sticky.h"
#include "client_thread.h"

static void usage(const char *prog) {
    fprintf(stderr, "Usage: %s [-p port]\n", prog);
    fprintf(stderr, "  -p, --port <port>   Port to listen on (default: %d)\n", DEFAULT_PORT);
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--port") == 0) && i + 1 < argc) {
            port = atoi(argv[++i]);
            if (port <= 0 || port > 65535) {
                fprintf(stderr, "Invalid port: %s\n", argv[i]);
                exit(EXIT_FAILURE);
            }
        } else {
            usage(argv[0]);
        }
    }

    /* ignore SIGPIPE so a broken client socket doesn't kill the server */
    signal(SIGPIPE, SIG_IGN);

    /* initialise shared state */
    user_mgmt_init();
    party_mgmt_init();
    sticky_init();

    /* start sticky expiry background thread */
    pthread_t sticky_tid;
    if (pthread_create(&sticky_tid, NULL, sticky_timer_fn, NULL) != 0) {
        perror("pthread_create (sticky_timer)");
        exit(EXIT_FAILURE);
    }
    pthread_detach(sticky_tid);

    /* create listening socket */
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(EXIT_FAILURE); }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {
        .sin_family      = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port        = htons((uint16_t)port),
    };

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); exit(EXIT_FAILURE);
    }
    if (listen(server_fd, 64) < 0) {
        perror("listen"); exit(EXIT_FAILURE);
    }

    printf("komunik server listening on port %d\n", port);

    /* accept loop */
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len);
        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        /* pass fd to the new thread via heap int to avoid race on stack variable */
        int *fd_ptr = malloc(sizeof(int));
        if (!fd_ptr) { close(client_fd); continue; }
        *fd_ptr = client_fd;

        pthread_t tid;
        if (pthread_create(&tid, NULL, client_thread_fn, fd_ptr) != 0) {
            perror("pthread_create (client)");
            free(fd_ptr);
            close(client_fd);
            continue;
        }
        pthread_detach(tid);
    }

    close(server_fd);
    return 0;
}
