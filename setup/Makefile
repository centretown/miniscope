OBJS = setup.o
TARGETS = setup $(OBJS)
CFLAGS= -Wall -Wformat -DLOGLEVEL=1
# DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og
CC = gcc
LDFLAGS = -L../lib
LDLIBS = -lm -lminiscope

.PHONY: all clean

all: $(TARGETS)

setup: $(OBJS)
	$(CC) -o config $(OBJS) $(LDFLAGS) $(LDLIBS)

setup.o: setup.c setup.h
	$(CC) -c $(CFLAGS) $(DEVFLAG) setup.c -o setup.o

clean:
	-rm $(TARGETS)
