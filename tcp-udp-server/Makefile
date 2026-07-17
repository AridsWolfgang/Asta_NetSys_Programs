CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -O2
SRCDIR = src
BINDIR = bin
TCP_TARGET = $(BINDIR)/tcp_server
UDP_TARGET = $(BINDIR)/udp_server

.PHONY: all clean

all: $(TCP_TARGET) $(UDP_TARGET)

$(TCP_TARGET): $(SRCDIR)/tcp_server.c | $(BINDIR)
	$(CC) $(CFLAGS) -o $@ $^

$(UDP_TARGET): $(SRCDIR)/udp_server.c | $(BINDIR)
	$(CC) $(CFLAGS) -o $@ $^

$(BINDIR):
	mkdir -p $(BINDIR)

clean:
	rm -rf $(BINDIR)
