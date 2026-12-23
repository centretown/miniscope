OBJS=rtsp.o
TARGETS=rtsp $(OBJS)
CFLAGS= -Wall -Wformat -DLOGLEVEL=1
# DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og
CC=gcc
LDFLAGS=-L../lib
LDLIBS=-lm -lminiscope

.PHONY: all clean

all: $(TARGETS)

rtsp: $(OBJS) ../lib/libminiscope.a
	$(CC) -o rtsp $(OBJS) $(LDFLAGS) $(LDLIBS)

rtsp.o: rtsp.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) rtsp.c

clean:
	-rm $(TARGETS)
