OBJS=rtsp.o ../device/process.o ../device/device.o ../log/log.o ../flags/flags.o
TARGETS=rtsp $(OBJS)
CFLAGS=-xc -Wall -DLOGLEVEL=1
# DEVFLAG = -DDEV_DEBUG=1 -g -Og
CC=gcc

.PHONY: all clean

all: $(TARGETS)

rtsp: $(OBJS)
	$(CC) -o rtsp rtsp.o ../device/process.o ../device/device.o ../log/log.o  ../flags/flags.o  -lm

rtsp.o: rtsp.c
	$(CC) -c $(CFLAGS) rtsp.c

../device/device.o: ../device/device.c ../device/device.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/device.c -o ../device/device.o

../log/log.o: ../log/log.c ../log/log.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../log/log.c -o ../log/log.o

../device/process.o: ../device/process.c ../device/process.h
	$(CC) -c $(CFLAGS)  $(DEVFLAG) ../device/process.c -o ../device/process.o

../flags/flags.o: ../flags/flags.c ../flags/flags.h
	$(CC) -c $(CFLAGS) $(DEVFLAG) ../flags/flags.c -o ../flags/flags.o

clean:
	-rm $(TARGETS)
