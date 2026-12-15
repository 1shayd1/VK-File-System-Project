CC = gcc
CFLAGS = -Wall -Wextra -Iinclude -g $(shell pkg-config --cflags libcjson fuse3 libcurl)
LIBS = $(shell pkg-config --libs libcjson fuse3 libcurl)

vkfs: src/main.c
	$(CC) $(CFLAGS) -o vkfs src/main.c $(LIBS)

clean:
	rm -f vkfs