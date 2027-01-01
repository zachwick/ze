#!/usr/bin/env python3
"""Drive the Guile REPL in a PTY and check transcript output."""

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
ZE = os.path.join(ROOT, "ze")


def set_winsize(fd: int, rows: int = 24, cols: int = 80) -> None:
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))


def drain(fd: int, timeout: float = 0.25, overall: float = 2.0) -> bytes:
    end = time.time() + overall
    chunks: list[bytes] = []
    last = time.time()
    got = False
    while time.time() < end:
        ready, _, _ = select.select([fd], [], [], 0.05)
        if ready:
            try:
                data = os.read(fd, 8192)
            except OSError:
                break
            if not data:
                break
            chunks.append(data)
            last = time.time()
            got = True
        elif got and time.time() - last >= timeout:
            break
    return b"".join(chunks)


def visible_text(raw: bytes) -> str:
    text = raw.decode("utf-8", "replace")
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == "\x1b":
            i += 1
            if i < len(text) and text[i] == "[":
                i += 1
                while i < len(text) and not ("@" <= text[i] <= "~"):
                    i += 1
                i += 1
                continue
            if i < len(text):
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def main() -> int:
    binary = ZE_DEBUG if os.path.isfile(ZE_DEBUG) else ZE
    if not os.path.isfile(binary):
        print("ze is missing; run make first", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="ze-repl-") as tmp:
        home = os.path.join(tmp, "home")
        os.makedirs(os.path.join(home, ".ze"), exist_ok=True)
        shutil.copy(os.path.join(ROOT, "zerc.scm"), os.path.join(home, ".ze", "zerc.scm"))
        shutil.copytree(os.path.join(ROOT, "plugins"), os.path.join(home, ".ze", "plugins"))
        shutil.copytree(os.path.join(ROOT, "templates"), os.path.join(home, ".ze", "templates"))
        with open(os.path.join(home, ".ze", "zerc.scm"), "a", encoding="utf-8") as fh:
            fh.write('\n(bind-key "C-z" (lambda () (ze-show-output! "demo" "alpha-output\\n")))\n')
        source = os.path.join(tmp, "hello.txt")
        with open(source, "w", encoding="utf-8") as fh:
            fh.write("hello file\n")

        pid, fd = pty.fork()
        if pid == 0:
            os.chdir(ROOT)
            os.environ["HOME"] = home
            os.environ["TERM"] = "xterm"
            os.execv(binary, [binary, source])

        set_winsize(fd)
        raw = drain(fd, overall=2.0)
        os.write(fd, b"\x18")  # C-x
        raw += drain(fd, overall=1.5)
        os.write(fd, b"(+ 1 2)\r")
        raw += drain(fd, overall=1.5)
        before_history = visible_text(raw).count("(+ 1 2)")
        os.write(fd, b"\x10")  # C-p
        raw += drain(fd, overall=1.0)
        recalled = visible_text(raw)
        os.write(fd, b"\x01\x0b")  # C-a C-k
        raw += drain(fd, overall=0.8)
        os.write(fd, b"(help)\r")
        raw += drain(fd, overall=1.5)
        os.write(fd, b"(display \"hi\")\r")
        raw += drain(fd, overall=1.0)
        os.write(fd, b"(define n\r")
        raw += drain(fd, overall=1.0)
        os.write(fd, b"4)\r")
        raw += drain(fd, overall=1.0)
        os.write(fd, b"(+ 1\r")
        raw += drain(fd, overall=1.0)
        os.write(fd, b"\x01")  # C-a onto the continuation prefix
        raw += drain(fd, overall=0.6)
        os.write(fd, b"2)\r")
        raw += drain(fd, overall=1.0)
        continuation_eval = visible_text(raw)
        os.write(fd, b"(+ 7 8)")
        raw += drain(fd, overall=0.8)
        os.write(fd, b"\x15")  # C-u file pane
        raw += drain(fd, overall=0.6)
        os.write(fd, b"\x1a")  # C-z show output while REPL is visible
        raw += drain(fd, overall=1.0)
        os.write(fd, b"\x18")  # C-x focus REPL
        raw += drain(fd, overall=0.8)
        os.write(fd, b"\r")
        raw += drain(fd, overall=1.0)
        draft_eval = visible_text(raw)
        os.write(fd, b"\x17")  # C-w
        raw += drain(fd, overall=0.8)
        os.write(fd, b"\x11")  # C-q
        raw += drain(fd, overall=1.0)
        try:
            os.waitpid(pid, 0)
        except ChildProcessError:
            pass
        try:
            os.close(fd)
        except OSError:
            pass

    text = visible_text(raw)
    checks = {
        "prompt": "scheme@(guile-user)>" in text,
        "eval result": "3" in text,
        "history recall": recalled.count("(+ 1 2)") > before_history,
        "help": "ze Guile REPL" in text and "(toggle-comment)" in text,
        "captured display": "hi" in text,
        "continuation": "... " in text,
        "continuation prefix protected": "3" in continuation_eval.split("(+ 1")[-1]
        and "Error" not in continuation_eval.split("(+ 1")[-1],
        "draft preserved": "alpha-output" in draft_eval and "15" in draft_eval,
        "save refused": "Cannot save the Guile REPL" in text,
    }
    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        print("REPL PTY checks failed: " + ", ".join(failed), file=sys.stderr)
        print(text[-2500:], file=sys.stderr)
        return 1
    print("REPL PTY checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
