CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -O2 -g
SRCDIR = src
BINDIR = bin
SOURCES = $(SRCDIR)/main.c $(SRCDIR)/fs.c
TARGET = $(BINDIR)/fs_sim

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SOURCES) | $(BINDIR)
	$(CC) $(CFLAGS) -o $@ $^

$(BINDIR):
	mkdir -p $(BINDIR)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(BINDIR)
