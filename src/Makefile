
CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wno-stringop-truncation -Wno-type-limits -Wno-unused-function -O2
LDFLAGS :=

SRC := lpstr.c ui_validation.c session.c ports_stdio.c ports_tcp.c ports_telnet.c ports_factory.c protocol.c routines.c main.c bbs_core.c bbs_commands.c bbs_server.c
OBJ := $(SRC:.c=.o)
BIN := sts-linux

INCLUDE := -Iinclude

.PHONY: all clean run

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

clean:
	rm -f $(OBJ) $(BIN)

run: $(BIN)
	./$(BIN)
