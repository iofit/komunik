#include "sticky.h"
#include "broadcast.h"
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

static Sticky          stickies[MAX_STICKIES];
static pthread_mutex_t stickies_mutex = PTHREAD_MUTEX_INITIALIZER;

void sticky_init(void) {
    pthread_mutex_lock(&stickies_mutex);
    memset(stickies, 0, sizeof(stickies));
    pthread_mutex_unlock(&stickies_mutex);
}

int sticky_add(int party_id, const char *message, int minutes) {
    pthread_mutex_lock(&stickies_mutex);

    /* replace existing sticky for this party, or find an empty slot */
    int slot = -1;
    for (int i = 0; i < MAX_STICKIES; i++) {
        if (stickies[i].active && stickies[i].party_id == party_id) {
            slot = i;
            break;
        }
        if (!stickies[i].active && slot < 0)
            slot = i;
    }
    if (slot < 0) {
        pthread_mutex_unlock(&stickies_mutex);
        return -1;
    }

    stickies[slot].party_id  = party_id;
    stickies[slot].active    = 1;
    stickies[slot].expires_at = time(NULL) + minutes * 60;
    strncpy(stickies[slot].message, message, MAX_MSG_LEN - 1);
    stickies[slot].message[MAX_MSG_LEN - 1] = '\0';

    pthread_mutex_unlock(&stickies_mutex);
    return 0;
}

void sticky_remove(int party_id) {
    pthread_mutex_lock(&stickies_mutex);
    for (int i = 0; i < MAX_STICKIES; i++) {
        if (stickies[i].active && stickies[i].party_id == party_id) {
            stickies[i].active = 0;
            break;
        }
    }
    pthread_mutex_unlock(&stickies_mutex);
}

int sticky_get_active(int party_id, char *out_msg, size_t out_len) {
    int found = 0;
    pthread_mutex_lock(&stickies_mutex);
    for (int i = 0; i < MAX_STICKIES; i++) {
        if (stickies[i].active && stickies[i].party_id == party_id) {
            strncpy(out_msg, stickies[i].message, out_len - 1);
            out_msg[out_len - 1] = '\0';
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&stickies_mutex);
    return found;
}

/* Background thread: wakes every 10 seconds, expires overdue stickies */
void *sticky_timer_fn(void *arg) {
    (void)arg;
    while (1) {
        sleep(10);

        time_t now = time(NULL);
        pthread_mutex_lock(&stickies_mutex);

        for (int i = 0; i < MAX_STICKIES; i++) {
            if (stickies[i].active && stickies[i].expires_at <= now) {
                int party_id = stickies[i].party_id;
                stickies[i].active = 0;
                pthread_mutex_unlock(&stickies_mutex);

                /* notify party members that the sticky has expired */
                broadcast_server_notice_party(party_id,
                    "Leader sticky message has expired.");

                pthread_mutex_lock(&stickies_mutex);
            }
        }

        pthread_mutex_unlock(&stickies_mutex);
    }
    return NULL;
}
