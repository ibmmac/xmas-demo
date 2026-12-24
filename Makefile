# C64-style Christmas demo.  `make`, `make debug`, `make RADIO=0`
CC      ?= gcc
PKG     ?= pkg-config
OPT     ?= -O2 -march=native
CFLAGS  += $(OPT) -std=c11 -D_GNU_SOURCE -Wall -Wextra $(shell $(PKG) --cflags sdl2)
LDLIBS  += $(shell $(PKG) --libs sdl2) -lm -lpthread
RADIO   ?= $(shell $(PKG) --exists libcurl libmpg123 2>/dev/null && echo 1 || echo 0)
ifeq ($(RADIO),1)
CFLAGS  += -DHAVE_RADIO $(shell $(PKG) --cflags libcurl libmpg123)
LDLIBS  += $(shell $(PKG) --libs libcurl libmpg123)
endif
SRC := $(wildcard src/*.c)
BUILD ?= build
BIN   ?= xmas
OBJ := $(SRC:src/%.c=$(BUILD)/%.o)

all: $(BIN)
$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(LDLIBS)
	@echo "built $(BIN) (internet radio: $(if $(filter 1,$(RADIO)),yes,no - install libcurl4-openssl-dev libmpg123-dev and run make clean all))"
$(BUILD)/%.o: src/%.c $(wildcard src/*.h) Makefile
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<
debug:
	$(MAKE) BUILD=build-debug BIN=xmas-debug OPT="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
clean:
	rm -rf build build-debug xmas xmas-debug
.PHONY: all debug clean
