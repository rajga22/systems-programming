# Project 2 — Pipes & Output Redirection

**Student:** Ananya Rajgaria  
**Course:** CSC 251 — Computer Systems II (Spring 2026)

## Assignment

Extend the simple shell (Project 1) to support Unix pipes and output redirection.

### Requirements

- Support up to 2 pipes (3 chained commands): `A | B | C`
- Support output redirection with `>`: `A | B > file`
- Support background execution with `&`
- Maintain history via `.myhistory` file
- Ignore `^C` (SIGINT) in the shell process
- Exit cleanly with `exit`

### Supported Command Forms

```
A | B
A | B > aFile
A | B | C
A | B | C > myFile
```

## Files

- `shell.c` — full shell implementation

## Build & Run

```bash
cc -Wall -Wextra -std=c11 -o prog2 prog2.c
./prog2
```
