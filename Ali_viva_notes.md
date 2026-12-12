# Viva notes: Ali Abbas (control.c, utils.c, Control panel)

## Signals and their numbers (Linux x86/ARM)
| Signal | No. | Default action | Can be caught? |
|---|---|---|---|
| SIGHUP | 1 | end | yes |
| SIGINT | 2 | end (Ctrl+C) | yes |
| SIGKILL | 9 | end | **no** |
| SIGTERM | 15 | end | yes |
| SIGCHLD | 17 | ignore | yes |
| SIGCONT | 18 | resume | yes (but it always resumes) |
| SIGSTOP | 19 | stop | **no** |
| SIGTSTP | 20 | stop (Ctrl+Z) | yes |

Numbers can differ on other CPUs, so the code always uses the names.

## Why SIGKILL and SIGSTOP cannot be caught
The kernel must always have a sure way to end or pause any process. If a buggy or
malicious program could catch or ignore them, nobody (not even root) could stop it.
So the kernel acts on them directly and never runs a handler.

## kill()
- `kill(pid, sig)`: send `sig` to one process. Returns 0, or -1 with errno.
- `kill(0, sig)`: our whole process group. `kill(-1, sig)`: every process we may signal.
  That is why `send_signal()` refuses pid <= 0.
- `kill(pid, 0)`: sends nothing, only checks the process exists (used in `pid_exists()`).
- Errors: ESRCH (no such process), EPERM (another user's process), EINVAL (bad signal).
- SIGTERM vs SIGKILL: SIGTERM lets the program clean up (save files, close sockets) and
  can be caught or ignored; SIGKILL ends it at once. Try SIGTERM first.

## Nice value
- Range -20 (highest priority) to 19 (lowest). Default 0. Children inherit it.
- Lower nice = bigger share of CPU time from the scheduler (CFS uses it as a weight).
- Any user may RAISE the nice value of their own process. Lowering needs root
  (CAP_SYS_NICE): otherwise every user would set -20 and priority would mean nothing.
  The error is EACCES; changing another user's process is EPERM.
- `getpriority()` can return -1 as a real value, so set `errno = 0` first and treat
  "-1 and errno != 0" as the error.

## sigaction vs signal
- `signal()` is old and behaves differently between systems (on some, the handler is reset
  to default after one signal; whether system calls restart is not fixed).
- `sigaction()` is POSIX and exact: we choose the handler, which signals to block while it
  runs (`sa_mask`) and flags such as `SA_RESTART`.
- We leave out `SA_RESTART` on purpose, so the `read()` waiting for the keyboard fails with
  EINTR when Ctrl+C is pressed, and the question is cancelled.
- In the handler we only set a `volatile sig_atomic_t` flag and call `write()`;
  `printf()` is not async-signal-safe.
- After `execvp()`, caught signals go back to default, so Ctrl+C still ends a foreground
  child but not the manager.

## Likely questions
- What happens to a stopped process when you send SIGTERM? It stays stopped until SIGCONT,
  then gets SIGTERM (SIGKILL ends it even while stopped).
- Why is a killed child shown as Z? It has ended but its parent has not called waitpid()
  yet. Zakarya's SIGCHLD handler reaps it.
- Why read a line with fgets + strtol and not scanf("%d")? scanf leaves "abc" in the buffer
  and the menu loops forever; strtol tells us exactly where the number ends.
