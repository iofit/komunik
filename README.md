# komunik

A text-based multi-client chat server and client for Linux, written in C using POSIX sockets and pthreads. No external dependencies.

---

## Features

- Multi-client, single-server architecture — one thread per connected client via `pthread_create()`
- **Global channel** — everyone on the server reads and writes; scales to hundreds of users
- **Party channel** — small groups of up to 5 members, admin-approved membership
- **Private messages** — 1:1 direct messaging between any two users
- **Sticky messages** — party/raid leaders can pin a message at the top of the screen for a set duration
- Per-channel mute and unmute
- Colour-coded output: **white** = global, **blue** = party, **magenta** = private, **red** = raid *(future)*
- `/raid` command reserved for a future release — super-party of up to 40 members

---

## Requirements

- Linux (any modern distribution)
- `gcc` (C99 or later)
- `make`
- POSIX sockets and pthreads — link with `-lpthread` (no additional libraries needed)
- ANSI colour-capable terminal (`xterm`, `gnome-terminal`, `tmux`, etc.)

---

## Building

```bash
# Build both binaries
make

# Build individually
make server
make client

# Clean build artefacts
make clean
```

**Manual `gcc` fallback** (if `make` is unavailable):

```bash
gcc -Wall -Wextra -O2 -o komunik-server src/server/*.c -lpthread
gcc -Wall -Wextra -O2 -o komunik-client src/client/*.c -lpthread
```

---

## Running

**Start the server** (default port `5555`):

```bash
./komunik-server
```

**Start the server on a custom port:**

```bash
./komunik-server --port 6000
# or
./komunik-server -p 6000
```

**Connect a client:**

```bash
./komunik-client <host> [port]

# Examples:
./komunik-client 127.0.0.1
./komunik-client 127.0.0.1 6000
./komunik-client chat.example.com 5555
```

You will be prompted for a username after connecting.

---

## Command Reference

| Command | Description |
|---|---|
| `/s <message>` | Send a message to the **global** channel (visible to all users) |
| `/p <message>` | Send a message to your current **party** |
| `/p` | Enter party-default mode — subsequent messages go to your party without needing `/p` |
| `/private <user> <message>` | Send a **private** message to `<user>` |
| `/join <party>` | Request to join `<party>` — the party admin must accept |
| `/join <name> <party>` | *(Admin only)* Invite `<name>` to `<party>` |
| `/leave` | Leave your current party; you are returned to the global channel |
| `/mute <channel>` | Silence incoming messages from `<channel>` — valid values: `global`, `party`, `private` |
| `/unmute <channel>` | Re-enable incoming messages from `<channel>` |
| `/stick <message> <minutes>` | *(Admin only)* Pin a leader message at the top of every party member's screen for `<minutes>` minutes |
| `/raid <name>` | *(Future release)* Create or join a raid — a super-party of up to 40 members |

---

## Channel Model

| Channel | Max members | Who can write | Colour |
|---|---|---|---|
| Global | Unlimited | Everyone | White |
| Party | 5 | Party members | Blue |
| Private | 2 | The two participants | Magenta |
| Raid *(future)* | 40 | Raid members | Red |

### Party membership

- Any user can request to join a party with `/join <party>`
- The request appears to the party admin, who accepts or declines
- The admin can also proactively invite a user with `/join <name> <party>`
- A party is automatically disbanded when its last member leaves

### Muting

Muting a channel suppresses its incoming messages without disconnecting you from it. You can still send to a muted channel. Use `/unmute <channel>` to restore messages.

---

## Architecture

### Server — thread-per-client

```
main thread
└── socket() → bind() → listen() → accept() loop
    └── on each connection: pthread_create() → client_thread
        ├── recv() loop — parses commands, dispatches actions
        ├── broadcast: iterate channel member array, send() to each socket
        └── on disconnect: remove from all channels, close socket, exit

sticky_timer_thread  (background)
└── periodically scans stickies[], removes expired entries, notifies members
```

Shared state lives in global arrays protected by dedicated mutexes:

| Structure | Mutex |
|---|---|
| `clients[]` | `clients_mutex` |
| `parties[]` | `parties_mutex` |
| `stickies[]` | `stickies_mutex` |

### Client — two threads

```
main thread       reads stdin → sends commands to server
reader thread     recv() from server → renders messages above the prompt
```

A single screen mutex ensures incoming messages and the input prompt never interleave mid-line.

### Why pthreads?

The global channel is designed to support hundreds of concurrent users, each receiving every message broadcast by any single user. pthreads share the process address space, so a broadcast is a plain `for` loop over `clients[]` with a direct `send()` on each socket — no IPC overhead.

---

## Screen Layout

```
┌──────────────────────────────────────────────────────────┐
│ [ LEADER: rally at the south gate in 2 minutes ]         │  ← sticky (when active)
│                                                          │
│ [global][alice]: anyone seen bob?                        │
│ [global][carol]: not since yesterday                     │  ← message log
│ [party][bob]: I'm here, just went quiet                  │    (newest just above prompt,
│ [private][dave]: hey, got a sec?                         │     older lines scroll up)
│ [you]: sure, one moment                                  │
│                                                          │
│ > _                                                      │  ← input prompt
└──────────────────────────────────────────────────────────┘
```

- **Sticky banner** — shown only when an active `/stick` message is set for your party. Cleared automatically when the timer expires.
- **Message log** — most recent message sits immediately above the prompt; older messages scroll upward.
- **Message prefix** — every line is labelled `[channel][username]:` so you always know the source. Your own outgoing messages appear as `[you]:`.
- **Input prompt** — fixed at the bottom of the screen (`> `).

---

## Sample Session

### 1 — Start the server and connect two clients

**Terminal 1 (server):**
```
$ ./komunik-server
komunik server listening on port 5555
```

**Terminal 2 (alice):**
```
$ ./komunik-client 127.0.0.1
Connected to komunik server at 127.0.0.1:5555
Username: alice
Welcome, alice. You are in the global channel.
> _
```

**Terminal 3 (bob):**
```
$ ./komunik-client 127.0.0.1
Username: bob
Welcome, bob. You are in the global channel.
> _
```

---

### 2 — Chat on the global channel

**alice types:**
```
> /s hey everyone
```

**bob sees:**
```
[global][alice]: hey everyone
```

**bob replies:**
```
> /s hey alice!
```

**alice sees:**
```
[global][bob]: hey alice!
```

---

### 3 — Create and join a party

**alice creates and becomes admin of party `weekend`:**
```
> /join weekend
Party 'weekend' created. You are the admin.
```

**bob requests to join:**
```
> /join weekend
Join request sent to party 'weekend'. Waiting for admin approval.
```

**alice sees:**
```
[server]: bob has requested to join 'weekend'. Use /join bob weekend to accept.
```

**alice accepts:**
```
> /join bob weekend
bob has been added to 'weekend'.
```

**bob sees:**
```
[server]: You have joined party 'weekend'.
```

---

### 4 — Party chat

**alice types:**
```
> /p are we on for Saturday?
```

**bob sees (in blue):**
```
[party][alice]: are we on for Saturday?
```

**bob replies:**
```
> /p absolutely
```

---

### 5 — Sticky message (admin only)

**alice pins a message for 2 minutes:**
```
> /stick meet at the fountain 2
```

**All party members see at the top of their screen:**
```
[ LEADER: meet at the fountain ]
```

The banner disappears automatically after 2 minutes.

---

### 6 — Private message

**alice sends a private message to bob:**
```
> /private bob are you bringing snacks?
```

**bob sees (in magenta):**
```
[private][alice]: are you bringing snacks?
```

**bob replies:**
```
> /private alice obviously, lots of them
```

---

### 7 — Mute and unmute

**bob mutes the global channel to focus on party chat:**
```
> /mute global
Global channel muted.
```

Global messages no longer appear for bob. Party and private messages continue normally.

**bob unmutes later:**
```
> /unmute global
Global channel unmuted.
```

---

### 8 — Leave the party

**bob leaves:**
```
> /leave
You have left party 'weekend'. Returning to global channel.
```

**alice sees:**
```
[server]: bob has left the party.
```

---

## Roadmap

- `/raid` — super-party of up to 40 members with its own broadcast scope and red colouring
- Message persistence — replay recent history on connect
- TLS encryption — secure the socket transport
- Richer permissions — deputy admins, read-only members
- `/kick` and `/ban` commands for party admins

---

## License

See [LICENSE](LICENSE).
