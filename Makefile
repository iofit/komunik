CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c99 -D_POSIX_C_SOURCE=200809L
LDFLAGS = -lpthread

SERVER_SRCS = $(wildcard src/server/*.c)
SERVER_OBJS = $(SERVER_SRCS:.c=.o)
SERVER_BIN  = komunik-server

CLIENT_SRCS = $(wildcard src/client/*.c)
CLIENT_OBJS = $(CLIENT_SRCS:.c=.o)
CLIENT_BIN  = komunik-client

.PHONY: all server client clean

all: server client

server: $(SERVER_BIN)

client: $(CLIENT_BIN)

$(SERVER_BIN): $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(CLIENT_BIN): $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

src/server/%.o: src/server/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

src/client/%.o: src/client/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(SERVER_OBJS) $(SERVER_BIN) $(CLIENT_OBJS) $(CLIENT_BIN)
