#ifndef COMMAND_DISPATCH_H
#define COMMAND_DISPATCH_H

#include "types.h"

/*
 * Route a parsed Command to the appropriate handler.
 * Returns 0 to keep the connection open, -1 to signal disconnect.
 */
int dispatch_command(int sender_fd, const Command *cmd);

#endif /* COMMAND_DISPATCH_H */
