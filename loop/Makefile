OBJS = loop.o
TARGETS = loop $(OBJS)
CFLAGS = -Wall -DLOGLEVEL=1
CC=gcc
# DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og
LDFLAGS += -L../lib
LDLIBS += -lm -lminiscope

.PHONY: all clean

all: $(TARGETS)

loop: $(OBJS) ../lib/libminiscope.a
	$(CC) -o loop $(OBJS) $(LDFLAGS) $(LDLIBS)

loop.o: loop.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) loop.c

clean:
	-rm $(TARGETS)
