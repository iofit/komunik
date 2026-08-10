#include "party_mgmt.h"
#include "user_mgmt.h"
#include <string.h>
#include <stdio.h>

Party          parties[MAX_PARTIES];
pthread_mutex_t parties_mutex = PTHREAD_MUTEX_INITIALIZER;

static int next_party_id = 1;

void party_mgmt_init(void) {
    pthread_mutex_lock(&parties_mutex);
    memset(parties, 0, sizeof(parties));
    for (int i = 0; i < MAX_PARTIES; i++)
        parties[i].active = 0;
    pthread_mutex_unlock(&parties_mutex);
}

int create_party(const char *name, int admin_fd) {
    pthread_mutex_lock(&parties_mutex);
    /* check name not already taken */
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active && strcmp(parties[i].name, name) == 0) {
            pthread_mutex_unlock(&parties_mutex);
            return -1; /* already exists */
        }
    }
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (!parties[i].active) {
            parties[i].id            = next_party_id++;
            parties[i].active        = 1;
            parties[i].admin_fd      = admin_fd;
            parties[i].member_count  = 1;
            parties[i].members[0]    = admin_fd;
            strncpy(parties[i].name, name, MAX_PARTY_NAME_LEN - 1);
            parties[i].name[MAX_PARTY_NAME_LEN - 1] = '\0';

            /* update user record */
            User *u = get_user_by_fd(admin_fd);
            if (u) u->party_id = parties[i].id;

            int id = parties[i].id;
            pthread_mutex_unlock(&parties_mutex);
            return id;
        }
    }
    pthread_mutex_unlock(&parties_mutex);
    return -1; /* no free slot */
}

Party *find_party_by_name(const char *name) {
    pthread_mutex_lock(&parties_mutex);
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active && strcmp(parties[i].name, name) == 0) {
            pthread_mutex_unlock(&parties_mutex);
            return &parties[i];
        }
    }
    pthread_mutex_unlock(&parties_mutex);
    return NULL;
}

Party *find_party_by_id(int id) {
    pthread_mutex_lock(&parties_mutex);
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active && parties[i].id == id) {
            pthread_mutex_unlock(&parties_mutex);
            return &parties[i];
        }
    }
    pthread_mutex_unlock(&parties_mutex);
    return NULL;
}

/* User requests to join; returns party id on success, -1 on error.
 * Actual admission requires admin approval via party_approve_join(). */
int party_join_request(const char *party_name, int requester_fd) {
    (void)requester_fd; /* admission is handled by the caller after admin approval */
    Party *p = find_party_by_name(party_name);
    if (!p) return -2; /* party not found */
    if (p->member_count >= MAX_PARTY_MEMBERS) return -3; /* full */
    return p->id; /* caller must notify admin */
}

/* Admin approves a pending join request */
int party_approve_join(const char *party_name, int admin_fd, int new_member_fd) {
    pthread_mutex_lock(&parties_mutex);
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (!parties[i].active || strcmp(parties[i].name, party_name) != 0)
            continue;
        if (parties[i].admin_fd != admin_fd) {
            pthread_mutex_unlock(&parties_mutex);
            return -1; /* not admin */
        }
        if (parties[i].member_count >= MAX_PARTY_MEMBERS) {
            pthread_mutex_unlock(&parties_mutex);
            return -2; /* full */
        }
        parties[i].members[parties[i].member_count++] = new_member_fd;

        User *u = get_user_by_fd(new_member_fd);
        if (u) u->party_id = parties[i].id;

        pthread_mutex_unlock(&parties_mutex);
        return 0;
    }
    pthread_mutex_unlock(&parties_mutex);
    return -3; /* party not found */
}

/* Admin directly invites a user (skips approval step) */
int party_invite(const char *party_name, int admin_fd, int invitee_fd) {
    return party_approve_join(party_name, admin_fd, invitee_fd);
}

/* Remove a user from their current party */
int party_leave(int user_fd) {
    User *u = get_user_by_fd(user_fd);
    if (!u || u->party_id < 0) return -1;

    pthread_mutex_lock(&parties_mutex);
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (!parties[i].active || parties[i].id != u->party_id) continue;

        /* remove from members list */
        for (int m = 0; m < parties[i].member_count; m++) {
            if (parties[i].members[m] == user_fd) {
                parties[i].members[m] = parties[i].members[--parties[i].member_count];
                break;
            }
        }

        /* disband if empty, or reassign admin to first remaining member */
        if (parties[i].member_count == 0) {
            parties[i].active = 0;
        } else if (parties[i].admin_fd == user_fd) {
            parties[i].admin_fd = parties[i].members[0];
        }

        u->party_id = -1;
        pthread_mutex_unlock(&parties_mutex);
        return 0;
    }
    pthread_mutex_unlock(&parties_mutex);
    return -1;
}

int party_is_admin(int party_id, int user_fd) {
    pthread_mutex_lock(&parties_mutex);
    for (int i = 0; i < MAX_PARTIES; i++) {
        if (parties[i].active && parties[i].id == party_id) {
            int result = (parties[i].admin_fd == user_fd);
            pthread_mutex_unlock(&parties_mutex);
            return result;
        }
    }
    pthread_mutex_unlock(&parties_mutex);
    return 0;
}
