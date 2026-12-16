CC = gcc
CFLAGS = -Wall -Wextra -Isrc/include -g $(shell pkg-config --cflags libcjson fuse3 libcurl)
LIBS = $(shell pkg-config --libs libcjson fuse3 libcurl)
SRC = $(wildcard src/*.c)
HDR = $(wildcard src/include/*.h)

vkfs: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o vkfs $(SRC) $(LIBS)

test_vk: tests/test_vk.c src/vk_api.c $(HDR)
	$(CC) $(CFLAGS) -o test_vk tests/test_vk.c src/vk_api.c $(LIBS)

clean:
	rm -f vkfs