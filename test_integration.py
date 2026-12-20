"""Drive the compiled Linux program through its menu and ncurses interface."""
import os
from pathlib import Path
import pty
import re
import select
import signal
import subprocess
import time


def expect(fd, marker, timeout=6):
    output = bytearray()
    deadline = time.monotonic() + timeout
    while marker not in output:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([fd], [], [], remaining)[0]:
            raise TimeoutError(f"Waiting for {marker!r}, last output {output[-300:]!r}")
        data = os.read(fd, 8192)
        if not data:
            raise RuntimeError(f"Unexpected exit: {output[-300:]!r}")
        output.extend(data)
    return output.decode(errors="replace")


def verify(condition, message):
    if not condition:
        raise AssertionError(message)
    print("PASS", message, flush=True)


def check_menu(manager):
    fd = manager.stdout.fileno()

    def menu(*answers):
        manager.stdin.write(("\n".join(map(str, answers)) + "\n").encode())
        manager.stdin.flush()
        return expect(fd, b"0. Exit\nChoice: ")

    def start_job(seconds):
        output = menu(2, f"sleep {seconds}")
        match = re.search(r"background with PID (\d+)\.", output)
        if not match:
            raise RuntimeError(output)
        pid = int(match[1])
        for _ in range(100):
            status = Path(f"/proc/{pid}/status").read_text()
            if f"PPid:\t{manager.pid}\n" in status and "Name:\tsleep\n" in status:
                return pid
            time.sleep(0.01)
        raise RuntimeError(f"Could not verify sleep {pid} as a child of {manager.pid}")

    expect(fd, b"0. Exit\nChoice: ")
    output = menu(1, "echo procman-live")
    verify("procman-live\n" in output and "exited with status 0" in output,
           "foreground command executed successfully")
    verify("Invalid PID" in menu(7, -1), "rejected a negative PID")
    pid = start_job(60)
    print(f"Linux assigned manager PID {manager.pid} and sleep PID {pid}.", flush=True)
    row = rf"(?m)^{pid}\s+{manager.pid}\s+(\w)\s+(-?\d+)\s+sleep$"
    listing = re.search(row, menu(4))
    verify(listing is not None, "process list shows the child and its real parent")
    print(listing.group())
    details = menu(5, pid)
    verify("sleep 60" in details and f"PPid:\t{manager.pid}\n" in details,
           "details show the live command and parent PID")
    tree = menu(6, manager.pid)
    verify(f"procman ({manager.pid})\n  |- sleep ({pid})" in tree,
           "tree connects the manager to the same child")
    print(tree.split("tree): ")[-1].split("\n=====")[0].strip())
    for choice, name, stopped in [(3, "SIGSTOP", True), (4, "SIGCONT", False)]:
        result = menu(7, pid, choice)
        state = re.search(row, menu(4)).group(1)
        kernel_state = Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[0]
        verify(f"Sent {name}" in result and (state == "T") == stopped
               and (kernel_state == "T") == stopped,
               f"{name} confirmed in the list and /proc, state {state}")

    before = os.getpriority(os.PRIO_PROCESS, pid)
    wanted = min(before + 5, 19)
    menu(8, pid, wanted)
    observed = int(re.search(row, menu(4)).group(2))
    verify(before < wanted == observed == os.getpriority(os.PRIO_PROCESS, pid),
           f"nice value changed from {before} to {observed}")
    result = menu(7, pid, 1)
    for _ in range(100):
        if not Path(f"/proc/{pid}").exists():
            break
        time.sleep(0.01)
    verify("Sent SIGTERM" in result and not Path(f"/proc/{pid}").exists()
           and not re.search(row, menu(4)), f"child {pid} terminated and was reaped")
    short_pid = start_job(1)
    verify(f"Process {short_pid} exited with status 0" in menu(3, short_pid),
           "wait collected the second child's exit status")
    manager.send_signal(signal.SIGINT)
    expect(fd, b"0. Exit\nChoice: ")
    verify(manager.poll() is None, "Ctrl+C returned to the menu")
    manager.stdin.write(b"0\n")
    manager.stdin.flush()
    verify(manager.wait(timeout=3) == 0, "menu exited cleanly")


def check_ui():
    master, slave = pty.openpty()
    try:
        with subprocess.Popen(["./procman", "--ui"], stdin=slave, stdout=slave,
                              stderr=slave, env=dict(os.environ, TERM="xterm")) as ui:
            try:
                expect(master, b"foreground")
                for key, label in [(b"2", b"PPID"), (b"t", b"PROCESS TREE"),
                                   (b"3", b"Target PID"), (b"1", b"foreground")]:
                    os.write(master, key)
                    expect(master, label)
                os.write(master, b"q")
                verify(ui.wait(timeout=3) == 0, "ncurses Run, Processes, Tree and Control panels")
            finally:
                if ui.poll() is None:
                    ui.kill()
    finally:
        os.close(master)
        os.close(slave)


if __name__ == "__main__":
    with subprocess.Popen(["./procman"], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        try:
            check_menu(process)
        finally:
            if process.poll() is None:
                children = Path(f"/proc/{process.pid}/task/{process.pid}/children")
                for child in children.read_text().split():
                    try:
                        os.kill(int(child), signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                process.kill()
    check_ui()
