.PHONY: all run clean

CC = gcc
CFLAGS = -Wall -Wextra -Iinclude

SRC = src/main.c src/scanner.c src/banner.c

all: build/main

build/main: $(SRC)
	mkdir -p build
	$(CC) $(CFLAGS) $(SRC) -o build/main

run: build/main
	./build/main $(IP) $(START) $(END)

clean:
	rm -rf build
