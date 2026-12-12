
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2

SRC = src
BIN = bin

TARGETS = $(BIN)/tcpclient $(BIN)/tcpserver \
          $(BIN)/udpclient $(BIN)/udpserver

.PHONY: all clean

all: $(TARGETS)

$(BIN)/%: $(SRC)/%.c
	mkdir -p $(BIN)
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(BIN)
