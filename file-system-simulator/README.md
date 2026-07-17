# File System Simulator

A simulated Unix-like file system implemented in C. Operates entirely in memory with a virtual disk, inodes, directories, and file operations.

## Features

- Virtual disk backed by a memory buffer
- Inode-based file system with block allocation
- Directory tree with absolute path navigation
- File operations: create, delete, read, write, rename
- Directory operations: mkdir, rmdir, ls, cd, pwd
- File descriptor table with open/close/read/write
- Simple block allocation bitmap

## Building

```bash
make
```

## Usage

```bash
./bin/fs_sim
```

## Project Structure

```
file-system-simulator/
├── src/
│   ├── main.c       # Interactive shell for the simulated FS
│   ├── fs.h         # FS data structures and API
│   └── fs.c         # FS implementation
├── Makefile
└── README.md
```

## Supported Commands

| Command | Description |
|---------|-------------|
| `ls [path]` | List directory contents |
| `cd <path>` | Change current directory |
| `pwd` | Print working directory |
| `mkdir <path>` | Create directory |
| `rmdir <path>` | Remove empty directory |
| `touch <path>` | Create empty file |
| `cat <path>` | Display file contents |
| `echo <text> > <path>` | Write text to file (overwrite) |
| `echo <text> >> <path>` | Append text to file |
| `rm <path>` | Delete file |
| `stat <path>` | Show file/directory info |
| `help` | Show this help |
| `exit` | Exit simulator |
