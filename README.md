# Process Manager

**CS311 Operating Systems, Fall 2025, Project #10**

Team: Zakarya Ahmad, Saadia Asghar, Ali Abbas

A menu-driven C program for Linux that creates, lists, watches and controls processes by calling Linux system calls directly, like a small mix of `ps`, `kill`, `nice` and `pstree`.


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
ui_create.c            Run panel (Zakarya)
ui_procs.c             Processes panel (Saadia)
ui_control.c           Control panel (Ali)
test_*.c               standalone test programs for the three modules
Makefile               build and test targets (Zakarya)
```

## Build and run

On Windows, double-click `Run-Linux.cmd` in the extracted project folder. It uses WSL if the required tools are installed, or Docker Desktop's Linux engine with a temporary Debian container. The first Docker run downloads the compiler image and any missing build dependencies. The launcher builds in a temporary directory, saves the checks in `linux-verification.log`, and opens the interactive C menu after success. Choose 0 to finish the menu and open the full-screen interface. Press Q to quit.

Requirements: Linux, `gcc`, `make`, and `libncurses-dev`. The default build includes the ncurses interface.

```bash
make
./procman            # menu version
./procman --ui       # optional ncurses UI
```

## Demo

1. Choose **1** and run `echo hello` to show foreground execution and its exit status.
2. Choose **2** and run `sleep 300`. Copy the displayed PID. The menu returns while the child keeps running.
3. Choose **4** to find that PID in the process list. Use **5** and enter its PID to show its command, state, parent PID, thread count, and memory fields. Use **6** and enter its PPID to show the manager and its child in the process tree.
4. Choose **7**, enter the same sleep PID, and select **3** to stop it. Use **5** to check for state `T`. Return to **7** and select **4** to continue it.
5. Choose **8** and increase the sleep process's nice value, for example from `0` to `5`. Option **4** shows the new value.
6. Choose **7**, select **1** for SIGTERM, and confirm. The manager reports the background child's termination. To demonstrate option **3** separately, start `sleep 10` in the background and wait for that job to finish.
7. Choose **0** to exit. For the ncurses version, start `./procman --ui` and press **1**, **2**, or **3** to switch panels. In Processes, press **T** for the tree and **Enter** for details.

## How the process tree works

Linux shows every running process as a folder in `/proc`, named by its PID. The file `/proc/[pid]/stat` holds the process name, its state and its parent PID (PPID). The program reads every PID folder with `opendir()` and `readdir()`, stores each process in an array, then prints the tree recursively: it prints a process, finds every process whose PPID equals its PID, and does the same for each child one level deeper. The tree starts at PID 1 by default, or at any PID the user chooses.

```
systemd (1)
  |- sshd (845)
    |- bash (1203)
      |- sleep (1290)
```

## Testing

`make test` requires Python 3. It builds the application and all three standalone test programs. The creation checks cover exit codes, invalid commands, background reaping, and overlapping foreground and background jobs. The integration test drives the compiled menu, cross-checks a real child's PID, parent, state and nice value against Linux, verifies termination and wait, and navigates the ncurses panels. `make clean` removes the generated binaries and objects.

### Standalone process listing tests

```bash
make test_proclist
./test_proclist list            # every process: PID, PPID, state, nice, name
./test_proclist details 1       # command line, state, parent, owner, threads, memory
./test_proclist tree 1          # process tree from PID 1 (try: ./test_proclist tree $$)
./test_proclist ui              # Processes panel: arrows, Enter, T, Q to quit
```

### Standalone process control tests

Start `sleep 300 &` in a second terminal and use its PID.

```bash
make test_control
./test_control signal
./test_control priority
./test_control ctrlc
./test_control ui
```

## Deadlines

| Who | Deadline |
|---|---|
| Each member's own part (code, UI panel, 2 report sections) | Sun 13 Dec |
| Shared work: merge, menu and UI frame, final report PDF, mock viva | **Tue 15 Dec (project complete)** |
| Buffer and viva practice | 16 to 21 Dec |
| Demo and viva | 22 or 23 Dec |
