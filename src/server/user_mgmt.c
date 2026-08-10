#include "user_mgmt.h"
#include <string.h>
#include <stdio.h>

User           clients[MAX_CLIENTS];
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

void user_mgmt_init(void) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd       = -1;
        clients[i].active   = 0;
        clients[i].party_id = -1;
        clients[i].mute_mask = 0;
        pthread_mutex_init(&clients[i].lock, NULL);
    }
    pthread_mutex_unlock(&clients_mutex);
}

int add_user(int fd, const char *name) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) {
            clients[i].fd        = fd;
            clients[i].active    = 1;
            clients[i].party_id  = -1;
            clients[i].mute_mask = 0;
            strncpy(clients[i].name, name, MAX_NAME_LEN - 1);
            clients[i].name[MAX_NAME_LEN - 1] = '\0';
            pthread_mutex_unlock(&clients_mutex);
            return 0;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
    return -1; /* no free slot */
}

void remove_user(int fd) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd == fd) {
            clients[i].active   = 0;
            clients[i].fd       = -1;
            clients[i].party_id = -1;
            clients[i].name[0]  = '\0';
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

User *get_user_by_fd(int fd) {
    /* caller should hold clients_mutex if iterating; safe for single lookup */
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd == fd) {
            pthread_mutex_unlock(&clients_mutex);
            return &clients[i];
        }
    }
    pthread_mutex_unlock(&clients_mutex);
    return NULL;
}

User *find_user_by_name(const char *name) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && strcmp(clients[i].name, name) == 0) {
            pthread_mutex_unlock(&clients_mutex);
            return &clients[i];
        }
    }
    pthread_mutex_unlock(&clients_mutex);
    return NULL;
}

void set_mute(int fd, int channel_flag) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd == fd) {
            clients[i].mute_mask |= channel_flag;
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

void clear_mute(int fd, int channel_flag) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd == fd) {
            clients[i].mute_mask &= ~channel_flag;
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

int is_muted(int fd, int channel_flag) {
    int result = 0;
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].fd == fd) {
            result = (clients[i].mute_mask & channel_flag) != 0;
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
    return result;
}
