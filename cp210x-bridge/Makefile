# cp210x-bridge: CP210x (Link G4/G4+ ECU) <-> pty bridge for PCLink under Wine
PKG_CFLAGS := $(shell pkg-config --cflags libusb-1.0)
PKG_LIBS   := $(shell pkg-config --libs libusb-1.0)
CFLAGS     ?= -O2
CFLAGS     += -Wall -Wextra -Wshadow

CORE := src/proto.c src/ring.c
SRCS := src/main.c src/usbdev.c src/log.c $(CORE)
HDRS := $(wildcard src/*.h)

cp210x-bridge: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(PKG_CFLAGS) -o $@ $(SRCS) $(PKG_LIBS) -lpthread

tests/run-tests: tests/tests.c $(CORE) $(HDRS)
	$(CC) $(CFLAGS) -o $@ tests/tests.c $(CORE) -lpthread

.PHONY: test clean
test: tests/run-tests
	./tests/run-tests

clean:
	rm -f cp210x-bridge tests/run-tests
