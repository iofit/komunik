#ifndef PARTY_MGMT_H
#define PARTY_MGMT_H

#include "types.h"

void   party_mgmt_init(void);
int    create_party(const char *name, int admin_fd);
Party *find_party_by_name(const char *name);
Party *find_party_by_id(int id);
int    party_join_request(const char *party_name, int requester_fd);
int    party_approve_join(const char *party_name, int admin_fd, int new_member_fd);
int    party_invite(const char *party_name, int admin_fd, int invitee_fd);
int    party_leave(int user_fd);
int    party_is_admin(int party_id, int user_fd);

extern Party          parties[MAX_PARTIES];
extern pthread_mutex_t parties_mutex;

#endif /* PARTY_MGMT_H */
