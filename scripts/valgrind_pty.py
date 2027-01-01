#!/usr/bin/env python3
"""Run ze-debug under Valgrind in a PTY and drive a short edit session."""

from __future__ import annotations

import fcntl
import os
import pty
import select
import shutil
import struct
import sys
import tempfile
import termios
import time


ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ZE_DEBUG = os.path.join(ROOT, "ze-debug")
SUPPRESSIONS = os.path.join(ROOT, "suppressions", "macos-runtime.supp")


def set_winsize(fd: int, rows: int = 24, cols: int = 80) -> None:
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))


_EXIT_STATUS: int | None = None


def child_exited(pid: int) -> int | None:
    global _EXIT_STATUS
    if _EXIT_STATUS is not None:
        return _EXIT_STATUS
    try:
        waited_pid, status = os.waitpid(pid, os.WNOHANG)
    except ChildProcessError:
        return _EXIT_STATUS
    if waited_pid != pid:
        return None
    if os.WIFEXITED(status):
        _EXIT_STATUS = os.WEXITSTATUS(status)
    elif os.WIFSIGNALED(status):
        _EXIT_STATUS = 128 + os.WTERMSIG(status)
    else:
        _EXIT_STATUS = 1
    return _EXIT_STATUS


def drain(fd: int, pid: int, timeout: float = 0.4, overall: float = 8.0) -> tuple[bytes, int | None]:
    end = time.time() + overall
    last = time.time()
    buf = b""
    got = False
    while time.time() < end:
        exited = child_exited(pid)
        if exited is not None:
            return buf, exited
        ready, _, _ = select.select([fd], [], [], 0.05)
        if ready:
            try:
                chunk = os.read(fd, 65536)
            except OSError:
                return buf, child_exited(pid)
            if not chunk:
                return buf, child_exited(pid)
            buf += chunk
            last = time.time()
            got = True
        elif got and time.time() - last >= timeout:
            break
    return buf, child_exited(pid)


def send(fd: int, data: bytes | str) -> bool:
    if isinstance(data, str):
        data = data.encode()
    try:
        os.write(fd, data)
        return True
    except OSError:
        return False


def wait_for_exit(pid: int, fd: int, timeout: float = 90.0) -> int:
    end = time.time() + timeout
    while time.time() < end:
        exited = child_exited(pid)
        if exited is not None:
            return exited
        drain(fd, pid, timeout=0.2, overall=0.4)
    try:
        os.kill(pid, 9)
        os.waitpid(pid, 0)
    except (ProcessLookupError, ChildProcessError):
        pass
    return 124


def main() -> int:
    if not os.path.isfile(ZE_DEBUG):
        print("ze-debug is missing; run make ze-debug first", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="ze-valgrind-") as tmp:
        first = os.path.join(tmp, "first.txt")
        second = os.path.join(tmp, "second.txt")
        log_path = os.path.join(tmp, "valgrind.log")
        home = os.path.join(tmp, "home")
        os.makedirs(os.path.join(home, ".ze"), exist_ok=True)
        shutil.copy(os.path.join(ROOT, "zerc.scm"), os.path.join(home, ".ze", "zerc.scm"))
        shutil.copytree(os.path.join(ROOT, "plugins"), os.path.join(home, ".ze", "plugins"))
        shutil.copytree(os.path.join(ROOT, "templates"), os.path.join(home, ".ze", "templates"))
        with open(first, "w", encoding="utf-8") as fh:
            fh.write("alpha line\nbeta line\n")
        with open(second, "w", encoding="utf-8") as fh:
            fh.write("second pane\n")

        pid, fd = pty.fork()
        if pid == 0:
            os.chdir(ROOT)
            os.environ["HOME"] = home
            os.execvp(
                "valgrind",
                [
                    "valgrind",
                    "--leak-check=full",
                    "--show-leak-kinds=definite,indirect",
                    "--errors-for-leak-kinds=definite,indirect",
                    "--track-origins=yes",
                    "--error-exitcode=99",
                    f"--suppressions={SUPPRESSIONS}",
                    f"--log-file={log_path}",
                    ZE_DEBUG,
                    first,
                ],
            )

        set_winsize(fd)
        _, exited = drain(fd, pid, timeout=1.0, overall=25.0)
        if exited is not None:
            print(f"ze-debug exited during startup with status {exited}", file=sys.stderr)

        steps = [
            b"x",
            b"\x13",  # C-s
            b"alpha\r",
            b"\x17",  # C-w
            b"\x1c",  # C-|
            b"\x0f",  # C-o
            second.encode() + b"\r",
            b"\x03",  # C-c close buffer
            b"\x1b[61;6u",  # Ctrl-+ close pane
            b"\x18",  # C-x REPL
            b"(+ 1 2)\r",
            b"\x10",  # C-p history
            b"\r",
            b"(help)\r",
            b"\x11",  # C-q
        ]
        for step in steps:
            if child_exited(pid) is not None:
                break
            if not send(fd, step):
                break
            drain(fd, pid)

        if child_exited(pid) is None:
            send(fd, b"\x11")

        status = wait_for_exit(pid, fd)
        try:
            os.close(fd)
        except OSError:
            pass

        if not os.path.isfile(log_path):
            print("Valgrind did not write a log file", file=sys.stderr)
            return status if status != 0 else 1

        with open(log_path, encoding="utf-8", errors="replace") as fh:
            sys.stdout.write(fh.read())
        return status


if __name__ == "__main__":
    sys.exit(main())
