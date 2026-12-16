CC = gcc
CFLAGS = -Wall -Wextra -Isrc/include -g $(shell pkg-config --cflags libcjson fuse3 libcurl)
LIBS = $(shell pkg-config --libs libcjson fuse3 libcurl)
SRC = $(wildcard src/*.c)
HDR = $(wildcard src/include/*.h)

vkfs: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o vkfs $(SRC) $(LIBS)

clean:
	rm -f vkfs