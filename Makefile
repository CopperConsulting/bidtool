CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2

bidtool: bidtool.c
	$(CC) $(CFLAGS) -o bidtool bidtool.c

test: bidtool
	./test.sh

clean:
	rm -f bidtool

.PHONY: test clean
