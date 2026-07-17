CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -O2
LDFLAGS =
SRCDIR = src
BINDIR = bin
SOURCES = $(SRCDIR)/main.c $(SRCDIR)/parser.c $(SRCDIR)/executor.c
TARGET = $(BINDIR)/shell

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SOURCES) | $(BINDIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BINDIR):
	mkdir -p $(BINDIR)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(BINDIR)
