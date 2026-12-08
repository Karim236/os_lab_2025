
CC = gcc
AR = ar
CFLAGS = -Wall -Wextra -pthread

SRC_DIR = src
BIN_DIR = bin

LIB = $(BIN_DIR)/libcommon.a

.PHONY: all clean

all: $(BIN_DIR)/client $(BIN_DIR)/server

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BIN_DIR)/common.o: $(SRC_DIR)/common.c $(SRC_DIR)/common.h | $(BIN_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB): $(BIN_DIR)/common.o
	$(AR) rcs $@ $^

$(BIN_DIR)/client: $(SRC_DIR)/client.c $(SRC_DIR)/common.h $(LIB) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(LIB) -o $@

$(BIN_DIR)/server: $(SRC_DIR)/server.c $(SRC_DIR)/common.h $(LIB) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(LIB) -o $@

clean:
	rm -rf $(BIN_DIR)
