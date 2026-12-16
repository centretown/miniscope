OBJS=test.o ../device/process.o ../device/device.o ../log/log.o ../flags/flags.o ../device/loopback.o
TARGETS=tests $(OBJS)
CFLAGS=-xc -Wall -DLOGLEVEL=1
DEVFLAG = -DDEV_DEBUG=1 -g -Og
CC=gcc

.PHONY: all clean

all: $(TARGETS)

tests: $(OBJS)
	$(CC) -o tests $(OBJS) -lm

test.o: test.c
	$(CC) -c $(CFLAGS) $(DEVFLAG) test.c -o test.o

../device/device.o: ../device/device.c ../device/device.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/device.c -o ../device/device.o

../log/log.o: ../log/log.c ../log/log.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../log/log.c -o ../log/log.o

../device/process.o: ../device/process.c ../device/process.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/process.c -o ../device/process.o

../device/loopback.o: ../device/loopback.c ../device/loopback.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/loopback.c -o ../device/loopback.o

../flags/flags.o: ../flags/flags.c ../flags/flags.h
	$(CC) -c $(CFLAGS) $(DEVFLAG) ../flags/flags.c -o ../flags/flags.o

clean:
	-rm $(TARGETS)
