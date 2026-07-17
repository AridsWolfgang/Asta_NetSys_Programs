# Custom Shell

A simple Unix-like shell implemented in C from scratch. Supports command execution, piping, I/O redirection, background processes, and built-in commands.

## Features

- Execute external commands via `fork()` and `execvp()`
- Built-in commands: `cd`, `exit`, `echo`, `pwd`, `help`
- Input/output redirection (`>`, `>>`, `<`)
- Command piping (`|`)
- Background process execution (`&`)
- Command-line history
- `PATH` environment variable resolution

## Building

```bash
make
```

## Usage

```bash
./bin/shell
```

## Project Structure

```
custom-shell/
├── src/
│   ├── main.c       # Entry point, REPL loop
│   ├── parser.c     # Command line parsing
│   ├── parser.h
│   ├── executor.c   # Fork, exec, piping, redirection
│   └── executor.h
├── Makefile
└── README.md
```

## Example

```
$ ./bin/shell
osh> ls -la
osh> pwd
/home/user
osh> echo "hello world" > output.txt
osh> cat < output.txt | wc -c
osh> sleep 5 &
[1] 12345
osh> cd /tmp
osh> exit
```
