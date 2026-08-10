#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#include "types.h"

/*
 * Parse a raw line of input from the client into a Command struct.
 * Returns CMD_UNKNOWN if the input doesn't match any known command.
 */
Command parse_command(const char *input);

#endif /* COMMAND_PARSER_H */
