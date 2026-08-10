#ifndef STICKY_H
#define STICKY_H

#include "types.h"

void sticky_init(void);
int  sticky_add(int party_id, const char *message, int minutes);
void sticky_remove(int party_id);
int  sticky_get_active(int party_id, char *out_msg, size_t out_len);

/* Background timer thread: expires stickies and notifies members */
void *sticky_timer_fn(void *arg);

#endif /* STICKY_H */
