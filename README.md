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

## How the process tree works

Linux shows every running process as a folder in `/proc`, named by its PID. The file `/proc/[pid]/stat` holds the process name, its state and its parent PID (PPID). The program reads every PID folder with `opendir()` and `readdir()`, stores each process in an array, then prints the tree recursively: it prints a process, finds every process whose PPID equals its PID, and does the same for each child one level deeper. The tree starts at PID 1 by default, or at any PID the user chooses.

```
systemd (1)
  |- sshd (845)
    |- bash (1203)
      |- sleep (1290)
```

## Testing the process listing module on its own

Until `main.c` joins everything, `test_proclist.c` runs the three features and the Processes panel by themselves:

```bash
gcc -Wall -o test_proclist test_proclist.c proclist.c ui_procs.c -lncurses
./test_proclist list            # every process: PID, PPID, state, nice, name
./test_proclist details 1       # command line, state, parent, owner, threads, memory
./test_proclist tree 1          # process tree from PID 1 (try: ./test_proclist tree $$)
./test_proclist ui              # Processes panel: arrows, Enter, T, Q to quit
```

## Deadlines

| Who | Deadline |
|---|---|
| Each member's own part (code, UI panel, 2 report sections) | Sun 13 Dec |
| Shared work: merge, menu and UI frame, final report PDF, mock viva | **Tue 15 Dec (project complete)** |
| Buffer and viva practice | 16 to 21 Dec |
| Demo and viva | 22 or 23 Dec |
