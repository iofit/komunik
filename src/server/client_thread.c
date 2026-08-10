#include "client_thread.h"
#include "types.h"
#include "user_mgmt.h"
#include "party_mgmt.h"
#include "broadcast.h"
#include "command_parser.h"
#include "command_dispatch.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>

#define PROMPT_ASK_NAME "[server]: Enter your username: "

static int recv_line(int fd, char *buf, size_t len) {
    size_t i = 0;
    char c;
    while (i < len - 1) {
        int n = recv(fd, &c, 1, 0);
        if (n <= 0) return -1; /* disconnect or error */
        if (c == '\n') break;
        if (c != '\r') buf[i++] = c;
    }
    buf[i] = '\0';
    return (int)i;
}

static int negotiate_username(int fd, char *name_out) {
    char buf[MAX_NAME_LEN * 2];

    send(fd, PROMPT_ASK_NAME, strlen(PROMPT_ASK_NAME), MSG_NOSIGNAL);

    if (recv_line(fd, buf, sizeof(buf)) < 0) return -1;

    /* sanitise: only printable ASCII, strip spaces */
    size_t j = 0;
    for (size_t i = 0; buf[i] && j < MAX_NAME_LEN - 1; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c > 32 && c < 127) name_out[j++] = buf[i];
    }
    name_out[j] = '\0';

    if (j == 0) {
        const char *err = "[server]: Invalid username. Disconnecting.\n";
        send(fd, err, strlen(err), MSG_NOSIGNAL);
        return -1;
    }

    /* reject duplicate names */
    if (find_user_by_name(name_out)) {
        const char *err = "[server]: Username already taken. Disconnecting.\n";
        send(fd, err, strlen(err), MSG_NOSIGNAL);
        return -1;
    }

    return 0;
}

void *client_thread_fn(void *arg) {
    int fd = *((int *)arg);
    free(arg);

    char name[MAX_NAME_LEN];
    if (negotiate_username(fd, name) < 0) {
        close(fd);
        return NULL;
    }

    if (add_user(fd, name) < 0) {
        const char *err = "[server]: Server is full. Try again later.\n";
        send(fd, err, strlen(err), MSG_NOSIGNAL);
        close(fd);
        return NULL;
    }

    /* welcome message */
    char welcome[MAX_MSG_LEN];
    snprintf(welcome, sizeof(welcome),
             "[server]: Welcome, %s. You are in the global channel.\n", name);
    send(fd, welcome, strlen(welcome), MSG_NOSIGNAL);

    /* announce to global */
    char announce[MAX_MSG_LEN];
    snprintf(announce, sizeof(announce), "%s has joined the server.", name);
    broadcast_global(fd, announce); /* goes to everyone else; sender sees [you] */

    /* main recv loop */
    char line[MAX_MSG_LEN];
    while (1) {
        int n = recv_line(fd, line, sizeof(line));
        if (n < 0) break; /* client disconnected */
        if (n == 0) continue; /* empty line */

        Command cmd = parse_command(line);
        int rc = dispatch_command(fd, &cmd);
        if (rc < 0) break; /* /quit or fatal error */
    }

    /* teardown */
    User *u = get_user_by_fd(fd);
    if (u) {
        snprintf(announce, sizeof(announce), "%s has left the server.", u->name);
        int party_id = u->party_id;
        if (party_id >= 0) {
            broadcast_server_notice_party(party_id, announce);
            party_leave(fd);
        }
        broadcast_global(fd, announce);
    }
    remove_user(fd);
    close(fd);
    return NULL;
}
