#include "broadcast.h"
#include "user_mgmt.h"
#include "party_mgmt.h"
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

static void safe_send(int fd, const char *buf, size_t len) {
    send(fd, buf, len, MSG_NOSIGNAL);
}

void broadcast_global(int sender_fd, const char *message) {
    User *sender = get_user_by_fd(sender_fd);
    if (!sender) return;

    char buf[MAX_MSG_LEN + MAX_NAME_LEN + 64];
    snprintf(buf, sizeof(buf),
             COLOR_WHITE "[global][%s]: %s" COLOR_RESET "\n",
             sender->name, message);

    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) continue;
        if (clients[i].fd == sender_fd) {
            /* sender sees their own message as [you] */
            char own[MAX_MSG_LEN + 64];
            snprintf(own, sizeof(own),
                     COLOR_WHITE "[you]: %s" COLOR_RESET "\n", message);
            safe_send(clients[i].fd, own, strlen(own));
        } else if (!(clients[i].mute_mask & MUTE_GLOBAL)) {
            safe_send(clients[i].fd, buf, strlen(buf));
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

void broadcast_party(int sender_fd, const char *message) {
    User *sender = get_user_by_fd(sender_fd);
    if (!sender || sender->party_id < 0) return;

    Party *p = find_party_by_id(sender->party_id);
    if (!p) return;

    char buf[MAX_MSG_LEN + MAX_NAME_LEN + 64];
    snprintf(buf, sizeof(buf),
             COLOR_BLUE "[party][%s]: %s" COLOR_RESET "\n",
             sender->name, message);

    char own[MAX_MSG_LEN + 64];
    snprintf(own, sizeof(own),
             COLOR_BLUE "[you]: %s" COLOR_RESET "\n", message);

    pthread_mutex_lock(&parties_mutex);
    int member_count = p->member_count;
    int members[MAX_PARTY_MEMBERS];
    memcpy(members, p->members, member_count * sizeof(int));
    pthread_mutex_unlock(&parties_mutex);

    for (int i = 0; i < member_count; i++) {
        int fd = members[i];
        if (fd == sender_fd) {
            safe_send(fd, own, strlen(own));
        } else if (!is_muted(fd, MUTE_PARTY)) {
            safe_send(fd, buf, strlen(buf));
        }
    }
}

void send_private(int sender_fd, int target_fd, const char *message) {
    User *sender = get_user_by_fd(sender_fd);
    if (!sender) return;

    char buf[MAX_MSG_LEN + MAX_NAME_LEN + 64];
    snprintf(buf, sizeof(buf),
             COLOR_MAGENTA "[private][%s]: %s" COLOR_RESET "\n",
             sender->name, message);

    char own[MAX_MSG_LEN + MAX_NAME_LEN + 64];
    snprintf(own, sizeof(own),
             COLOR_MAGENTA "[you -> %s]: %s" COLOR_RESET "\n",
             sender->name, message);

    /* sender confirmation */
    safe_send(sender_fd, own, strlen(own));

    /* deliver to target if not muted */
    if (!is_muted(target_fd, MUTE_PRIVATE))
        safe_send(target_fd, buf, strlen(buf));
}

void send_server_notice(int target_fd, const char *message) {
    char buf[MAX_MSG_LEN + 64];
    snprintf(buf, sizeof(buf),
             COLOR_YELLOW "[server]: %s" COLOR_RESET "\n", message);
    safe_send(target_fd, buf, strlen(buf));
}

void broadcast_server_notice_party(int party_id, const char *message) {
    char buf[MAX_MSG_LEN + 64];
    snprintf(buf, sizeof(buf),
             COLOR_YELLOW "[server]: %s" COLOR_RESET "\n", message);

    pthread_mutex_lock(&parties_mutex);
    Party *p = NULL;
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active && parties[i].id == party_id) {
            p = &parties[i];
            break;
        }
    }
    if (!p) {
        pthread_mutex_unlock(&parties_mutex);
        return;
    }
    int member_count = p->member_count;
    int members[MAX_PARTY_MEMBERS];
    memcpy(members, p->members, member_count * sizeof(int));
    pthread_mutex_unlock(&parties_mutex);

    for (int i = 0; i < member_count; i++)
        safe_send(members[i], buf, strlen(buf));
}
