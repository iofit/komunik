#include "command_dispatch.h"
#include "broadcast.h"
#include "user_mgmt.h"
#include "party_mgmt.h"
#include "sticky.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int channel_flag_from_name(const char *name) {
    if (strcmp(name, "global")  == 0) return MUTE_GLOBAL;
    if (strcmp(name, "party")   == 0) return MUTE_PARTY;
    if (strcmp(name, "private") == 0) return MUTE_PRIVATE;
    return 0;
}

int dispatch_command(int sender_fd, const Command *cmd) {
    User *sender = get_user_by_fd(sender_fd);
    if (!sender) return -1;

    switch (cmd->type) {

    case CMD_SEND_GLOBAL:
        if (cmd->body[0] == '\0') {
            send_server_notice(sender_fd, "Usage: /s <message>");
            return 0;
        }
        broadcast_global(sender_fd, cmd->body);
        break;

    case CMD_SEND_PARTY:
        if (sender->party_id < 0) {
            send_server_notice(sender_fd, "You are not in a party. Use /join <party> first.");
            return 0;
        }
        if (cmd->body[0] == '\0') {
            send_server_notice(sender_fd, "Usage: /p <message>");
            return 0;
        }
        broadcast_party(sender_fd, cmd->body);
        break;

    case CMD_SEND_PRIVATE: {
        if (cmd->arg1[0] == '\0' || cmd->body[0] == '\0') {
            send_server_notice(sender_fd, "Usage: /private <user> <message>");
            return 0;
        }
        User *target = find_user_by_name(cmd->arg1);
        if (!target) {
            char notice[MAX_MSG_LEN];
            snprintf(notice, sizeof(notice), "User '%s' not found.", cmd->arg1);
            send_server_notice(sender_fd, notice);
            return 0;
        }
        send_private(sender_fd, target->fd, cmd->body);
        break;
    }

    case CMD_JOIN_REQUEST: {
        /* Check if party already exists; if not, create it (requester becomes admin) */
        Party *p = find_party_by_name(cmd->arg1);
        if (!p) {
            int id = create_party(cmd->arg1, sender_fd);
            if (id < 0) {
                send_server_notice(sender_fd, "Could not create party.");
            } else {
                char notice[MAX_MSG_LEN];
                snprintf(notice, sizeof(notice),
                         "Party '%s' created. You are the admin.", cmd->arg1);
                send_server_notice(sender_fd, notice);
            }
        } else {
            /* Party exists — send join request, notify admin */
            int rc = party_join_request(cmd->arg1, sender_fd);
            if (rc == -3) {
                char notice[MAX_MSG_LEN];
                snprintf(notice, sizeof(notice),
                         "Party '%s' is full (%d/%d members).",
                         cmd->arg1, MAX_PARTY_MEMBERS, MAX_PARTY_MEMBERS);
                send_server_notice(sender_fd, notice);
            } else if (rc >= 0) {
                char notice[MAX_MSG_LEN];
                snprintf(notice, sizeof(notice),
                         "Join request sent to party '%s'. Waiting for admin approval.",
                         cmd->arg1);
                send_server_notice(sender_fd, notice);

                /* notify the admin */
                User *admin = get_user_by_fd(p->admin_fd);
                if (admin) {
                    char admin_notice[MAX_MSG_LEN];
                    snprintf(admin_notice, sizeof(admin_notice),
                             "%s has requested to join '%s'. Use /join %s %s to accept.",
                             sender->name, cmd->arg1, sender->name, cmd->arg1);
                    send_server_notice(admin->fd, admin_notice);
                }
            }
        }
        break;
    }

    case CMD_JOIN_INVITE: {
        /* /join <name> <party> — admin inviting a user */
        User *invitee = find_user_by_name(cmd->arg1);
        if (!invitee) {
            char notice[MAX_MSG_LEN];
            snprintf(notice, sizeof(notice), "User '%s' not found.", cmd->arg1);
            send_server_notice(sender_fd, notice);
            return 0;
        }
        int rc = party_invite(cmd->arg2, sender_fd, invitee->fd);
        if (rc == -1) {
            send_server_notice(sender_fd, "Only the party admin can invite members.");
        } else if (rc == -2) {
            char notice[MAX_MSG_LEN];
            snprintf(notice, sizeof(notice),
                     "Party '%s' is full (%d/%d members).",
                     cmd->arg2, MAX_PARTY_MEMBERS, MAX_PARTY_MEMBERS);
            send_server_notice(sender_fd, notice);
        } else if (rc == -3) {
            char notice[MAX_MSG_LEN];
            snprintf(notice, sizeof(notice), "Party '%s' not found.", cmd->arg2);
            send_server_notice(sender_fd, notice);
        } else {
            char notice[MAX_MSG_LEN];
            snprintf(notice, sizeof(notice),
                     "%s has been added to '%s'.", cmd->arg1, cmd->arg2);
            send_server_notice(sender_fd, notice);

            snprintf(notice, sizeof(notice),
                     "You have joined party '%s'.", cmd->arg2);
            send_server_notice(invitee->fd, notice);

            broadcast_server_notice_party(invitee->party_id, notice);
        }
        break;
    }

    case CMD_LEAVE: {
        int party_id = sender->party_id;
        if (party_id < 0) {
            send_server_notice(sender_fd, "You are not in a party.");
            return 0;
        }
        Party *p = find_party_by_id(party_id);
        char party_name[MAX_PARTY_NAME_LEN] = {0};
        if (p) strncpy(party_name, p->name, sizeof(party_name) - 1);

        /* notify remaining members before actually leaving */
        char notice[MAX_MSG_LEN];
        snprintf(notice, sizeof(notice), "%s has left the party.", sender->name);
        broadcast_server_notice_party(party_id, notice);

        party_leave(sender_fd);

        snprintf(notice, sizeof(notice),
                 "You have left party '%s'. Returning to global channel.", party_name);
        send_server_notice(sender_fd, notice);
        break;
    }

    case CMD_MUTE: {
        int flag = channel_flag_from_name(cmd->arg1);
        if (!flag) {
            send_server_notice(sender_fd, "Usage: /mute <global|party|private>");
            return 0;
        }
        set_mute(sender_fd, flag);
        char notice[MAX_MSG_LEN];
        snprintf(notice, sizeof(notice), "%s channel muted.", cmd->arg1);
        send_server_notice(sender_fd, notice);
        break;
    }

    case CMD_UNMUTE: {
        int flag = channel_flag_from_name(cmd->arg1);
        if (!flag) {
            send_server_notice(sender_fd, "Usage: /unmute <global|party|private>");
            return 0;
        }
        clear_mute(sender_fd, flag);
        char notice[MAX_MSG_LEN];
        snprintf(notice, sizeof(notice), "%s channel unmuted.", cmd->arg1);
        send_server_notice(sender_fd, notice);
        break;
    }

    case CMD_STICK: {
        if (sender->party_id < 0) {
            send_server_notice(sender_fd, "You must be in a party to use /stick.");
            return 0;
        }
        if (!party_is_admin(sender->party_id, sender_fd)) {
            send_server_notice(sender_fd, "Only the party admin can set a sticky message.");
            return 0;
        }
        int minutes = atoi(cmd->arg1);
        if (minutes <= 0) minutes = 5;

        sticky_add(sender->party_id, cmd->body, minutes);

        char banner[MAX_MSG_LEN + 32];
        snprintf(banner, sizeof(banner),
                 "[ LEADER: %s ]", cmd->body);
        broadcast_server_notice_party(sender->party_id, banner);
        break;
    }

    case CMD_QUIT:
        return -1;

    case CMD_UNKNOWN:
    default:
        send_server_notice(sender_fd,
            "Unknown command. Available: /s /p /private /join /leave /mute /unmute /stick");
        break;
    }

    return 0;
}
