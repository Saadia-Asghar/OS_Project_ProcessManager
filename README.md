# Process Manager

**CS311 Operating Systems, Fall 2026, Project #10**

Team: Zakarya Ahmad, Saadia Asghar, Ali Abbas

A menu-driven C program for Linux that creates, lists, watches and controls processes by calling Linux system calls directly, like a small mix of `ps`, `kill`, `nice` and `pstree`.


## Features

| Feature | System calls / files | Owner |
|---|---|---|
| Create a process (foreground) | `fork()`, `execvp()`, `waitpid()` | Zakarya |
| Run a process in the background | `fork()`, `execvp()`, `setpgid()`, `SIGCHLD` handler with `waitpid(WNOHANG)` | Zakarya |
| Wait for a background job and show how it ended | `sigsuspend()`, `WIFEXITED` / `WEXITSTATUS`, `WIFSIGNALED` / `WTERMSIG` | Zakarya |
| List all processes | `opendir()` / `readdir()` on `/proc`, `/proc/[pid]/stat` | Saadia |
| Show details of one process | `/proc/[pid]/status`, `/proc/[pid]/cmdline` | Saadia |
| **Process tree (unique feature)** | parent PIDs from `/proc/[pid]/stat`, recursion | Saadia |
| Kill, stop, continue a process (asks y/n before SIGKILL) | `kill()` with `SIGTERM`, `SIGKILL`, `SIGSTOP`, `SIGCONT` | Ali |
| Change priority | `getpriority()`, `setpriority()` | Ali |
| Safe Ctrl+C | `sigaction(SIGINT)` | Ali |

## Project structure

```
main.c                 menu loop and signal setup (all)
create.c / create.h    foreground, background, wait, SIGCHLD handler (Zakarya)
proclist.c / proclist.h  list, details, process tree (Saadia)
control.c / control.h  signals, priority, Ctrl+C handler (Ali)
utils.c / utils.h      shared helpers: safe keyboard input, y/n questions, small /proc readers (Ali)
test_create.c          automatic tests for process creation (Zakarya)
test_proclist.c        runs list, details and tree on their own (Saadia)
test_control.c         runs signals, priority and Ctrl+C on their own (Ali)
Makefile               build file (Zakarya)
Process_Manager_Report.pdf  project report
```

## Build and run

On Windows, open Ubuntu (WSL) and run these commands inside it.

Requirements: Linux, `gcc` and `make` (`sudo apt install -y build-essential`). No other library is needed.

```bash
make
./procman
```

## Demo

1. Choose **1** and run `echo hello` to show foreground execution and its exit status.
2. Choose **2** and run `sleep 300`. Copy the displayed PID. The menu returns while the child keeps running.
3. Choose **4** to find that PID in the process list. Use **5** and enter its PID to show its command, state, parent PID, owner (Uid), thread count, and memory fields. Use **6** and enter its PPID to show the manager and its child in the process tree.
4. Choose **7**, enter the same sleep PID, and select **3** to stop it. Use **5** to check for state `T`. Return to **7** and select **4** to continue it.
5. Choose **8** and increase the sleep process's nice value, for example from `0` to `5`. Option **4** shows the new value. Lowering it again (for example back to `0`) is refused without `sudo`, because only root can raise a priority.
6. Choose **7**, select **1** for SIGTERM. The sleep process ends, and the next menu prints `[background] <pid> (sleep 300) was ended by signal 15 (Terminated)`. Only SIGKILL (**2**) asks for confirmation first. To demonstrate option **3** separately, start `sleep 10` in the background and wait for that job to finish.
7. Choose **0** to exit. Ctrl+C at the menu or while typing a PID only cancels the question; it does not close the manager.

To try the program, start a target process in another terminal, for example `sleep 300 &`, and use its PID. The menu options are: 1 run (foreground), 2 run (background), 3 wait for a background job, 4 list, 5 details, 6 tree, 7 kill/stop/continue, 8 priority, 0 exit. See Testing below for the automatic tests.

## How the process tree works

Linux shows every running process as a folder in `/proc`, named by its PID. The file `/proc/[pid]/stat` holds the process name, its state and its parent PID (PPID). The program reads every PID folder with `opendir()` and `readdir()`, stores each process in an array, then prints the tree recursively: it prints a process, finds every process whose PPID equals its PID, and does the same for each child one level deeper. The program asks for the root PID: type `1` for the whole system, or any other PID to see only that branch.

```
systemd (1)
  |- sshd (845)
    |- bash (1203)
      |- sleep (1290)
```

## Testing

Each member's part has its own test program, so it can be checked without the rest of the project. Make commands:

```bash
make             # build ./procman
make test        # build and run the automatic tests for process creation
make clean       # delete everything that was built
```

### Process creation (Zakarya)

`test_create.c` runs as part of `make test` and prints PASS or FAIL for each of its 14 checks: foreground exit codes (0, 7, 127), a child killed by SIGKILL, empty and badly quoted commands, background jobs being reaped by the `SIGCHLD` handler (no zombie left), a background exit status of 3, a background job in its own process group, a job ended by SIGTERM, and a background job ending while a foreground command runs. The last line should say `All tests passed (0 failed)`.

To try it by hand, run `./procman` and use menu options 1 to 3, for example `echo hello` (foreground) and `sleep 30` (background).

### Process listing (Saadia)

`test_proclist.c` runs the three features by themselves:

```bash
make test_proclist
./test_proclist list            # every process: PID, PPID, state, nice, name
./test_proclist details 1       # command line, state, parent, owner, threads, memory
./test_proclist tree 1          # process tree from PID 1 (try: ./test_proclist tree $$)
```

### Process control (Ali)

`test_control.c` runs kill/stop/continue, priority and the Ctrl+C handling by themselves. Start a target first in another terminal, for example `sleep 300 &`:

```bash
make test_control
./test_control signal           # kill / stop / continue menu
./test_control priority         # show and change the nice value
./test_control ctrlc            # small menu loop to try Ctrl+C; 0 to exit
```
