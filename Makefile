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
bdturing/$(SO): src/flies.c src/flies.h src/world.c src/world_mt.c
	$(CC) $(CFLAGS) $(SOFLAGS) -o $@.$$$$.tmp src/flies.c src/world.c src/world_mt.c -lpthread && mv -f $@.$$$$.tmp $@
check-mt: checks/check_world_mt.c src/world.c src/world_mt.c
	$(CC) $(CFLAGS) -o check_world_mt checks/check_world_mt.c src/world.c src/world_mt.c -lpthread
	./check_world_mt 300
clean:
	rm -f bdsim check_world_mt bdturing/libflies.so bdturing/libflies.dylib
.PHONY: all clean check-mt
