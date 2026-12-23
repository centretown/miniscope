OBJS = test.o
TARGETS = tests $(OBJS)
CFLAGS = -Wall -DLOGLEVEL=1
# DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og
CC = gcc
LDFLAGS += -L../lib
LDLIBS += -lm -lminiscope

.PHONY: all clean

all: $(TARGETS)

tests: $(OBJS) ../lib/libminiscope.a
	$(CC) -o tests $(OBJS) $(LDFLAGS) $(LDLIBS)

test.o: test.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) test.c -o test.o

clean:
	-rm $(TARGETS)
