CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -O2 -g
SRCDIR = src
BINDIR = bin
SOURCES = $(SRCDIR)/mymalloc.c $(SRCDIR)/test.c
TEST_TARGET = $(BINDIR)/test_mymalloc

.PHONY: all clean test

all: $(TEST_TARGET)

$(TEST_TARGET): $(SOURCES) | $(BINDIR)
	$(CC) $(CFLAGS) -o $@ $^

$(BINDIR):
	mkdir -p $(BINDIR)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -rf $(BINDIR)
