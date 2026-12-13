# Makefile for rgssdecrypter (Arch Linux, Termux on Android, & cross-platform)

VERSION ?= 1.1

UNAME_O := $(shell uname -o 2>/dev/null)

ifeq ($(UNAME_O),Android)
    CC ?= clang
    STRIP ?= strip
    PREFIX ?= /data/data/com.termux/files/usr
else
    CC ?= cc
    STRIP ?= strip
    PREFIX ?= /usr/local
endif

BINDIR ?= $(PREFIX)/bin

CFLAGS ?= -O2 -Wall -Wextra -Wpedantic
ALL_CFLAGS = -std=c11 -D_FILE_OFFSET_BITS=64 $(CFLAGS)
CPPFLAGS += -DAPP_VERSION=\"$(VERSION)\"
LDFLAGS ?=
LDLIBS ?=

TARGET = rgssdecrypter
SRCS = main.c rgss_lib.c
OBJS = $(SRCS:.c=.o)

ifeq ($(OS),Windows_NT)
    TARGET := $(TARGET).exe
endif

STRIP_CMD ?= $(STRIP) $(TARGET)

.PHONY: all clean debug install uninstall

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)
	$(STRIP_CMD)

%.o: %.c rgss_lib.h
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) -c -o $@ $<

debug: CFLAGS = -g -O0 -Wall -Wextra -Wpedantic -fsanitize=address,undefined
debug: LDFLAGS += -fsanitize=address,undefined
debug: STRIP_CMD = @:
debug: clean $(TARGET)

install: all
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 $(TARGET) "$(DESTDIR)$(BINDIR)/$(TARGET)"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/$(TARGET)"

clean:
	rm -f $(OBJS) $(TARGET)
