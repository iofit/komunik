#ifndef BROADCAST_H
#define BROADCAST_H

#include "types.h"

/* ANSI colour codes */
#define COLOR_RESET   "\033[0m"
#define COLOR_WHITE   "\033[37m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_MAGENTA "\033[35m"
#define COLOR_RED     "\033[31m"
#define COLOR_YELLOW  "\033[33m"

void broadcast_global(int sender_fd, const char *message);
void broadcast_party(int sender_fd, const char *message);
void send_private(int sender_fd, int target_fd, const char *message);
void send_server_notice(int target_fd, const char *message);
void broadcast_server_notice_party(int party_id, const char *message);

#endif /* BROADCAST_H */
