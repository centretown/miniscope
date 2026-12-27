.PHONY: all clean

# DEVFLAG += -DDEV_DEBUG=1 -ggdb -Og
export DEVFLAG

all:
	$(MAKE) -C lib
	$(MAKE) -C test
	$(MAKE) -C setup
	$(MAKE) -C rtsp
	$(MAKE) -C loop
	$(MAKE) -C scope

clean:
	$(MAKE) -C lib clean
	$(MAKE) -C test clean
	$(MAKE) -C setup clean
	$(MAKE) -C rtsp clean
	$(MAKE) -C loop clean
	$(MAKE) -C scope clean
