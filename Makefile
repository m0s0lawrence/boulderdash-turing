CC ?= cc
CFLAGS ?= -O2 -Wall
UNAME := $(shell uname)
ifeq ($(UNAME),Darwin)
  SO = libflies.dylib
  SOFLAGS = -dynamiclib
else
  SO = libflies.so
  SOFLAGS = -shared -fPIC
endif
all: bdsim bdturing/$(SO)
bdsim: src/bdsim.c src/flies.c src/flies.h
	$(CC) $(CFLAGS) -o $@ src/bdsim.c src/flies.c
bdturing/$(SO): src/flies.c src/flies.h src/world.c
	$(CC) $(CFLAGS) $(SOFLAGS) -o $@ src/flies.c src/world.c
clean:
	rm -f bdsim bdturing/libflies.so bdturing/libflies.dylib
.PHONY: all clean
