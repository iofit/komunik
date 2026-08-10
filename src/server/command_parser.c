#include "command_parser.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>

/* Strip leading/trailing whitespace in-place */
static void trim(char *s) {
    char *end;
    while (isspace((unsigned char)*s)) s++;
    if (*s == '\0') return;
    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';
}

/*
 * Copy up to `dest_len-1` characters of the next whitespace-delimited token
 * from *src into dest, advance *src past the token and any trailing spaces.
 * Returns 1 if a token was found, 0 if the string was empty.
 */
static int next_token(const char **src, char *dest, size_t dest_len) {
    while (**src && isspace((unsigned char)**src)) (*src)++;
    if (**src == '\0') { dest[0] = '\0'; return 0; }

    size_t i = 0;
    while (**src && !isspace((unsigned char)**src) && i < dest_len - 1)
        dest[i++] = *(*src)++;
    dest[i] = '\0';

    while (**src && isspace((unsigned char)**src)) (*src)++;
    return 1;
}

Command parse_command(const char *input) {
    Command cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.type = CMD_UNKNOWN;

    if (!input || *input == '\0') return cmd;

    /* work on a mutable copy */
    char buf[MAX_MSG_LEN];
    strncpy(buf, input, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    trim(buf);

    if (buf[0] != '/') {
        /* bare text with no command — treat as global send */
        cmd.type = CMD_SEND_GLOBAL;
        strncpy(cmd.body, buf, MAX_MSG_LEN - 1);
        return cmd;
    }

    const char *p = buf;
    char verb[MAX_NAME_LEN];
    next_token(&p, verb, sizeof(verb));

    if (strcmp(verb, "/s") == 0) {
        cmd.type = CMD_SEND_GLOBAL;
        strncpy(cmd.body, p, MAX_MSG_LEN - 1);

    } else if (strcmp(verb, "/p") == 0) {
        if (strncmp(p, "/private", 8) == 0) {
            /* /p /private <user> <message> */
            char sub[MAX_NAME_LEN];
            next_token(&p, sub, sizeof(sub)); /* consume "/private" */
            next_token(&p, cmd.arg1, sizeof(cmd.arg1)); /* target user */
            strncpy(cmd.body, p, MAX_MSG_LEN - 1);
            cmd.type = CMD_SEND_PRIVATE;
        } else if (*p == '\0') {
            /* /p with no args — enter party-default mode (handled by dispatcher) */
            cmd.type = CMD_SEND_PARTY;
        } else {
            cmd.type = CMD_SEND_PARTY;
            strncpy(cmd.body, p, MAX_MSG_LEN - 1);
        }

    } else if (strcmp(verb, "/private") == 0) {
        /* /private <user> <message> */
        next_token(&p, cmd.arg1, sizeof(cmd.arg1));
        strncpy(cmd.body, p, MAX_MSG_LEN - 1);
        cmd.type = CMD_SEND_PRIVATE;

    } else if (strcmp(verb, "/join") == 0) {
        char first[MAX_NAME_LEN], second[MAX_NAME_LEN];
        int has_first  = next_token(&p, first,  sizeof(first));
        int has_second = next_token(&p, second, sizeof(second));

        if (has_first && has_second) {
            /* /join <name> <party>  — admin invite */
            strncpy(cmd.arg1, first,  sizeof(cmd.arg1) - 1);
            strncpy(cmd.arg2, second, sizeof(cmd.arg2) - 1);
            cmd.type = CMD_JOIN_INVITE;
        } else if (has_first) {
            /* /join <party>  — join request */
            strncpy(cmd.arg1, first, sizeof(cmd.arg1) - 1);
            cmd.type = CMD_JOIN_REQUEST;
        }

    } else if (strcmp(verb, "/leave") == 0) {
        cmd.type = CMD_LEAVE;

    } else if (strcmp(verb, "/mute") == 0) {
        next_token(&p, cmd.arg1, sizeof(cmd.arg1));
        cmd.type = CMD_MUTE;

    } else if (strcmp(verb, "/unmute") == 0) {
        next_token(&p, cmd.arg1, sizeof(cmd.arg1));
        cmd.type = CMD_UNMUTE;

    } else if (strcmp(verb, "/stick") == 0) {
        /* /stick <message> <minutes> — minutes is last token */
        char tmp[MAX_MSG_LEN];
        strncpy(tmp, p, sizeof(tmp) - 1);
        /* find last whitespace-delimited token as minutes */
        char *last_space = strrchr(tmp, ' ');
        if (last_space) {
            strncpy(cmd.arg1, last_space + 1, sizeof(cmd.arg1) - 1); /* minutes */
            *last_space = '\0';
            strncpy(cmd.body, tmp, MAX_MSG_LEN - 1);
        } else {
            /* no minutes provided — default to 5 */
            strncpy(cmd.body, tmp, MAX_MSG_LEN - 1);
            strncpy(cmd.arg1, "5", sizeof(cmd.arg1) - 1);
        }
        cmd.type = CMD_STICK;

    } else if (strcmp(verb, "/quit") == 0 || strcmp(verb, "/exit") == 0) {
        cmd.type = CMD_QUIT;
    }

    return cmd;
}
