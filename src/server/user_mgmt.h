#ifndef USER_MGMT_H
#define USER_MGMT_H

#include "types.h"

void  user_mgmt_init(void);
int   add_user(int fd, const char *name);
void  remove_user(int fd);
User *get_user_by_fd(int fd);
User *find_user_by_name(const char *name);

/* Mute helpers */
void set_mute(int fd, int channel_flag);
void clear_mute(int fd, int channel_flag);
int  is_muted(int fd, int channel_flag);

/* Iterate active users; caller must hold clients_mutex */
extern User     clients[MAX_CLIENTS];
extern pthread_mutex_t clients_mutex;

#endif /* USER_MGMT_H */
