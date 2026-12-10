# Process Manager

**CS311 Operating Systems, Fall 2025, Project #10**

Team: Zakarya Ahmad, Saadia Asghar, Ali Abbas

A menu-driven C program for Linux that creates, lists, watches and controls processes by calling Linux system calls directly, like a small mix of `ps`, `kill`, `nice` and `pstree`.

> Note: the course requires the repository to be named `OS_Project_ProcessManager`. Rename it (Settings, then Repository name) before submission.

## Features

| Feature | System calls / files | Owner |
|---|---|---|
| Create a process (foreground) | `fork()`, `execvp()`, `waitpid()` | Zakarya |
| Run a process in the background | `fork()`, `execvp()`, `waitpid(WNOHANG)`, `SIGCHLD` | Zakarya |
| Wait for a child and show its exit status | `waitpid()`, `WIFEXITED`, `WEXITSTATUS` | Zakarya |
| List all processes | `opendir()` / `readdir()` on `/proc`, `/proc/[pid]/stat` | Saadia |
| Show details of one process | `/proc/[pid]/status`, `/proc/[pid]/cmdline` | Saadia |
| **Process tree (unique feature)** | parent PIDs from `/proc/[pid]/stat`, recursion | Saadia |
| Kill, stop, continue a process | `kill()` with `SIGTERM`, `SIGKILL`, `SIGSTOP`, `SIGCONT` | Ali |
| Change priority | `getpriority()`, `setpriority()` | Ali |
| Safe Ctrl+C | `sigaction(SIGINT)` | Ali |

Optional: a full-screen text UI built with ncurses (`./procman --ui`).

## Project structure

```
main.c                 menu loop and signal setup (all)
create.c / create.h    create, background, wait (Zakarya)
proclist.c / proclist.h  list, details, process tree (Saadia)
control.c / control.h  signals and priority (Ali)
utils.c / utils.h      shared helpers (Ali)
ui_*.c                 optional ncurses UI panels (one per member)
Makefile               build file (Zakarya)
report/                final report PDF and screenshots
```

## Build and run

Requirements: Linux, `gcc`, `make` (and `libncurses-dev` for the optional UI).

```bash
make
./procman            # menu version
./procman --ui       # optional ncurses UI
sudo ./procman       # needed to control other users' processes or set a negative nice value
```

To test, start a target process in another terminal, for example `sleep 300 &`, and use its PID.

## Deadlines

| Who | Deadline |
|---|---|
| Each member's own part (code, UI panel, 2 report sections) | Sun 13 Dec |
| Shared work: merge, menu and UI frame, final report PDF, mock viva | **Tue 15 Dec (project complete)** |
| Buffer and viva practice | 16 to 21 Dec |
| Demo and viva | 22 or 23 Dec |
