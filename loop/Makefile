OBJS=loop.o process.o device.o log.o flags.o loopback.o
TARGETS=loop $(OBJS)
CFLAGS= -Wall -DLOGLEVEL=1
$(CC)=gcc
# DEVFLAG = -DDEV_DEBUG=1 -ggdb -Og

.PHONY: all clean

all: $(TARGETS)

loop: $(OBJS)
	$(CC) -o loop loop.o ../device/process.o ../device/device.o ../log/log.o  ../flags/flags.o  -lm

loop.o: loop.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) loop.c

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

clean:
	-rm $(TARGETS)
