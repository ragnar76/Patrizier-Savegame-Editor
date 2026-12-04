CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra
GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS   := $(shell pkg-config --libs gtk+-3.0)

all: psdedit test_core

psdedit: main_gtk.c patrizier.c patrizier.h
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -o $@ main_gtk.c patrizier.c $(GTK_LIBS)

test_core: test_core.c patrizier.c patrizier.h
	$(CC) $(CFLAGS) -o $@ test_core.c patrizier.c

test: test_core
	./test_core $(SAVE)

clean:
	rm -f psdedit test_core
