# Project 1 — Simple Shell

**Student:** Ananya Rajgaria  
**Course:** CSC 251 — Computer Systems II (Spring 2026)

## Assignment

Build a simple Unix shell in C that mimics the Bourne shell style.

### Requirements

- Parse and execute commands using `fork`, `execvp`, and `wait`
- Support background execution with `&`
- Support pipes (`|`) between up to 3 commands
- Support output redirection with `>`
- Implement a `history` command backed by a `.myhistory` file (max `MAX_HISTORY` entries)
- `history N` shows the last N commands
- `erase history` clears the history file
- Ignore `^C` (SIGINT) in the shell process
- Exit cleanly with the `exit` command

## Files

- `shell.c` — full shell implementation

## Build & Run

```bash
cc -Wall -Wextra -std=c11 -o prog2 prog2.c
./prog2
```
