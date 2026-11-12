
CC = gcc
CFLAGS = -Wall -Wextra
LAB3 = ../lab3/src
OUT = bin

.PHONY: all clean

all: $(OUT)/parallel_min_max $(OUT)/process_memory $(OUT)/psum

$(OUT):
	mkdir -p $(OUT)

$(OUT)/parallel_min_max: src/parallel_min_max.c $(LAB3)/find_min_max.c $(LAB3)/utils.c | $(OUT)
	$(CC) $(CFLAGS) -I$(LAB3) src/parallel_min_max.c $(LAB3)/find_min_max.c $(LAB3)/utils.c -o $@

$(OUT)/process_memory: src/process_memory.c | $(OUT)
	$(CC) $(CFLAGS) -std=gnu89 src/process_memory.c -o $@

$(OUT)/sum.o: src/sum.c src/sum.h | $(OUT)
	$(CC) $(CFLAGS) -c src/sum.c -o $@

$(OUT)/libsum.a: $(OUT)/sum.o
	ar rcs $@ $<

$(OUT)/psum: src/parallel_sum.c src/sum.h $(LAB3)/utils.c $(LAB3)/utils.h $(OUT)/libsum.a | $(OUT)
	$(CC) $(CFLAGS) -pthread -I$(LAB3) src/parallel_sum.c $(LAB3)/utils.c $(OUT)/libsum.a -o $@

clean:
	rm -rf $(OUT)
