OBJS=config.o process.o device.o log.o flags.o loopback.o flags_mod.o
TARGETS=config $(OBJS)
CFLAGS= -Wall -Wformat -DLOGLEVEL=1
DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og
CC=gcc

.PHONY: all clean

all: $(TARGETS)

config: $(OBJS)
	$(CC) -o config $(OBJS) -lm

config.o: config.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) config.c

device.o: ../device/device.c ../device/device.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/device.c -o device.o

log.o: ../log/log.c ../log/log.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../log/log.c -o log.o

process.o: ../device/process.c ../device/process.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/process.c -o process.o

loopback.o: ../device/loopback.c ../device/loopback.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/loopback.c -o loopback.o

flags.o: ../flags/flags.c ../flags/flags.h
	$(CC) -c $(CFLAGS) $(DEVFLAG) ../flags/flags.c -o flags.o

flags_mod.o: ../flags/flags_mod.c ../flags/flags_mod.h
	$(CC) -c $(CFLAGS) $(DEVFLAG) ../flags/flags_mod.c -o flags_mod.o

clean:
	-rm $(TARGETS)
