#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>
#include <time.h>

#define MAX_CLIENTS       256
#define MAX_PARTIES        64
#define MAX_STICKIES       64
#define MAX_PARTY_MEMBERS   5
#define MAX_NAME_LEN       32
#define MAX_MSG_LEN       512
#define MAX_PARTY_NAME_LEN 32
#define DEFAULT_PORT     5555

/* Mute bitmask flags */
#define MUTE_GLOBAL  (1 << 0)
#define MUTE_PARTY   (1 << 1)
#define MUTE_PRIVATE (1 << 2)

typedef struct {
    int         fd;
    char        name[MAX_NAME_LEN];
    int         party_id;   /* -1 = not in a party */
    int         mute_mask;  /* bitmask of MUTE_* flags */
    int         active;
    pthread_mutex_t lock;
} User;

typedef struct {
    int  id;
    char name[MAX_PARTY_NAME_LEN];
    int  members[MAX_PARTY_MEMBERS]; /* user fd values */
    int  member_count;
    int  admin_fd;
    int  active;
} Party;

typedef struct {
    int    party_id;
    char   message[MAX_MSG_LEN];
    time_t expires_at;
    int    active;
} Sticky;

/* Parsed command */
typedef enum {
    CMD_UNKNOWN = 0,
    CMD_SEND_GLOBAL,    /* /s <message>                  */
    CMD_SEND_PARTY,     /* /p <message>                  */
    CMD_SEND_PRIVATE,   /* /private <user> <message>     */
    CMD_JOIN_REQUEST,   /* /join <party>                 */
    CMD_JOIN_INVITE,    /* /join <name> <party>  (admin) */
    CMD_LEAVE,          /* /leave                        */
    CMD_MUTE,           /* /mute <channel>               */
    CMD_UNMUTE,         /* /unmute <channel>             */
    CMD_STICK,          /* /stick <message> <minutes>    */
    CMD_QUIT,           /* client disconnected           */
} CommandType;

typedef struct {
    CommandType type;
    char        arg1[MAX_NAME_LEN];   /* party name, target user, channel */
    char        arg2[MAX_NAME_LEN];   /* party name (for invite), minutes */
    char        body[MAX_MSG_LEN];    /* message body */
} Command;

#endif /* TYPES_H */
