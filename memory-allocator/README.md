# Memory Allocator

A custom `malloc`/`free` implementation in C using a free-list approach with explicit memory management from `mmap()`. Designed for learning how heap memory allocators work internally.

## Features

- `mymalloc()` / `myfree()` / `mycalloc()` / `myrealloc()` API
- Free-list management with coalescing of adjacent free blocks
- Splitting blocks to minimize internal fragmentation
- Backed by `mmap()` system calls for heap expansion
- Thread-safe via mutex locking
- Debug logging to track allocations

## Building

```bash
make
make test    # Build and run unit tests
```

## Usage

Link `mymalloc.o` with your program and replace `malloc`/`free` calls with `mymalloc`/`myfree`.

## Project Structure

```
memory-allocator/
├── src/
│   ├── mymalloc.h    # Public API declarations
│   ├── mymalloc.c    # Allocator implementation
│   └── test.c        # Unit tests
├── Makefile
└── README.md
```

## How It Works

Each allocated block has a header containing:
- `size`: usable size of the block
- `free`: flag indicating if the block is free
- `next`: pointer to the next block in the free list

When `mymalloc()` is called, the allocator searches the free list for a suitable block (first-fit). If found, it may split the block if the remainder is large enough. If no block is found, it extends the heap via `mmap()`.

When `myfree()` is called, the block is marked as free and adjacent free blocks are coalesced to prevent fragmentation.
