OBJS=loop.o ../device/process.o ../device/device.o ../device/log.o ../flags/flags.o
TARGETS=loop $(OBJS)
CFLAGS=-Wall -DLOGLEVEL=1
$(CC)=gcc
DEVFLAG = -DDEV_DEBUG=1 -g -Og

.PHONY: all clean

all: $(TARGETS)

loop: $(OBJS)
	$(CC) -o loop loop.o ../device/process.o ../device/device.o ../device/log.o  ../flags/flags.o  -lm

loop.o: loop.c
	$(CC) -c $(CFLAGS) loop.c

../device/device.o: ../device/device.c ../device/device.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/device.c -o ../device/device.o

../device/log.o: ../device/log.c ../device/log.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/log.c -o ../device/log.o

../device/process.o: ../device/process.c ../device/process.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/process.c -o ../device/process.o

../flags/flags.o: ../flags/flags.c ../flags/flags.h
	$(CC) -c $(CFLAGS) ../flags/flags.c -o ../flags/flags.o

clean:
	-rm $(TARGETS)
