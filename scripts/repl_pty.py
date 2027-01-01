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


def set_winsize(fd: int, rows: int = 30, cols: int = 120) -> None:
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


def copy_home(home: str) -> None:
    os.makedirs(os.path.join(home, ".ze"), exist_ok=True)
    shutil.copy(os.path.join(ROOT, "zerc.scm"), os.path.join(home, ".ze", "zerc.scm"))
    shutil.copytree(os.path.join(ROOT, "plugins"), os.path.join(home, ".ze", "plugins"))
    shutil.copytree(os.path.join(ROOT, "templates"), os.path.join(home, ".ze", "templates"))


def spawn(binary: str, home: str, cwd: str, argv: list[str]) -> tuple[int, int]:
    pid, fd = pty.fork()
    if pid == 0:
        os.chdir(cwd)
        os.environ["HOME"] = home
        os.environ["TERM"] = "xterm"
        os.execv(binary, [binary, *argv])
    set_winsize(fd)
    return pid, fd


def finish(pid: int, fd: int, dirty: bool = False) -> None:
    try:
        os.write(fd, b"\x11")  # C-q
        drain(fd, overall=0.6)
        if dirty:
            os.write(fd, b"\x11")
            drain(fd, overall=0.8)
    except OSError:
        pass
    try:
        os.waitpid(pid, 0)
    except ChildProcessError:
        pass
    try:
        os.close(fd)
    except OSError:
        pass


def after_form(text: str, form: str) -> str:
    return text.split(form)[-1]


def run_main_session(binary: str, tmp: str) -> dict[str, str]:
    home = os.path.join(tmp, "home")
    copy_home(home)
    with open(os.path.join(home, ".ze", "zerc.scm"), "a", encoding="utf-8") as fh:
        fh.write('\n(bind-key "C-z" (lambda () (ze-show-output! "demo" "alpha-output\\n")))\n')
    source = os.path.join(tmp, "src.c")
    with open(source, "w", encoding="utf-8") as fh:
        fh.write("int marker = 1;\n")

    pid, fd = spawn(binary, home, tmp, ["src.c"])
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
    os.write(fd, b"(get-filename)\r")
    raw += drain(fd, overall=1.5)
    filename_eval = visible_text(raw)
    os.write(fd, b"(toggle-comment)\r")
    raw += drain(fd, overall=1.5)
    comment_eval = visible_text(raw)
    os.write(fd, b'(ze-show-output! "eval-demo" "source-eval-output\\n")\r')
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(help)\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b'(display "hi")\r')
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
    finish(pid, fd, dirty=True)
    return {
        "text": visible_text(raw),
        "recalled": recalled,
        "filename_eval": filename_eval,
        "comment_eval": comment_eval,
        "continuation_eval": continuation_eval,
        "draft_eval": draft_eval,
        "source": "src.c",
        "before_history": str(before_history),
    }


def run_two_pane_session(binary: str, tmp: str) -> str:
    home = os.path.join(tmp, "home-panes")
    copy_home(home)
    left = os.path.join(tmp, "left.c")
    right = os.path.join(tmp, "right.c")
    with open(left, "w", encoding="utf-8") as fh:
        fh.write("int left_unique = 1;\n")
    with open(right, "w", encoding="utf-8") as fh:
        fh.write("int right_unique = 2;\n")

    pid, fd = spawn(binary, home, tmp, ["left.c"])
    raw = drain(fd, overall=2.0)
    os.write(fd, b"\x1c")  # C-| vertical split
    raw += drain(fd, overall=1.0)
    os.write(fd, b"\x0f")  # C-o
    raw += drain(fd, overall=0.8)
    os.write(fd, b"right.c\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b"\x18")  # C-x replace focused pane with REPL
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(get-filename)\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(buffer->string)\r")
    raw += drain(fd, overall=1.5)
    finish(pid, fd)
    return visible_text(raw)


def run_shifted_index_session(binary: str, tmp: str) -> str:
    home = os.path.join(tmp, "home-shift")
    copy_home(home)
    first = os.path.join(tmp, "a.c")
    second = os.path.join(tmp, "b.c")
    with open(first, "w", encoding="utf-8") as fh:
        fh.write("int a_unique = 1;\n")
    with open(second, "w", encoding="utf-8") as fh:
        fh.write("int b_unique = 2;\n")

    pid, fd = spawn(binary, home, tmp, ["a.c"])
    raw = drain(fd, overall=2.0)
    os.write(fd, b"\x0f")  # C-o
    raw += drain(fd, overall=0.8)
    os.write(fd, b"b.c\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b"\x18")  # C-x
    raw += drain(fd, overall=1.5)
    os.write(fd, b'(begin (show-buffer! 1) (close-buffer!) "shifted")\r')
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(buffer-repl?)\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(+ 1 2)\r")
    raw += drain(fd, overall=1.5)
    finish(pid, fd)
    return visible_text(raw)


def run_collision_session(binary: str, tmp: str) -> str:
    home = os.path.join(tmp, "home-collision")
    copy_home(home)
    work = os.path.join(tmp, "collision")
    os.makedirs(work, exist_ok=True)
    real_name = "*Guile REPL*.scm"
    with open(os.path.join(work, real_name), "w", encoding="utf-8") as fh:
        fh.write("(define collision-source 'real-file)\n")

    pid, fd = spawn(binary, home, work, [real_name])
    raw = drain(fd, overall=2.0)
    os.write(fd, b"\x18")  # C-x
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(+ 1 2)\r")
    raw += drain(fd, overall=1.5)
    os.write(fd, b"(buffer->string)\r")
    raw += drain(fd, overall=1.5)
    finish(pid, fd)
    return visible_text(raw)


def main() -> int:
    binary = ZE_DEBUG if os.path.isfile(ZE_DEBUG) else ZE
    if not os.path.isfile(binary):
        print("ze is missing; run make first", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="ze-repl-") as tmp:
        main_result = run_main_session(binary, tmp)
        two_pane = run_two_pane_session(binary, tmp)
        collision = run_collision_session(binary, tmp)
        shifted = run_shifted_index_session(binary, tmp)

    text = main_result["text"]
    filename_result = after_form(main_result["filename_eval"], "(get-filename)")
    comment_result = after_form(main_result["comment_eval"], "(toggle-comment)")
    continuation_result = after_form(main_result["continuation_eval"], "(+ 1")
    two_pane_name = after_form(two_pane, "(get-filename)")
    two_pane_body = after_form(two_pane, "(buffer->string)")
    collision_body = after_form(collision, "(buffer->string)")
    shifted_result = after_form(shifted, '"shifted")')
    shifted_repl = after_form(shifted, "(buffer-repl?)")
    shifted_sum = after_form(shifted, "(+ 1 2)")
    checks = {
        "prompt": "scheme@(guile-user)>" in text,
        "eval result": "3" in text,
        "source filename": '"src.c"' in filename_result
        and '"*Guile REPL*.scm"' not in filename_result.split("scheme@(guile-user)>")[0],
        "source comment": "// int marker = 1;" in text
        and "scheme@(guile-user)>" in comment_result,
        "eval command output": "source-eval-output" in text,
        "history recall": main_result["recalled"].count("(+ 1 2)")
        > int(main_result["before_history"]),
        "help": "ze Guile REPL" in text and "(toggle-comment)" in text,
        "captured display": "hi" in text,
        "continuation": "... " in text,
        "continuation prefix protected": "3" in continuation_result
        and "Error" not in continuation_result,
        "draft preserved": "alpha-output" in main_result["draft_eval"]
        and "15" in main_result["draft_eval"],
        "save refused": "Cannot save the Guile REPL" in text,
        "two-pane source": '"right.c"' in two_pane_name
        and '"left.c"' not in two_pane_name.split("scheme@(guile-user)>")[0]
        and "right_unique" in two_pane_body,
        "filename collision": "scheme@(guile-user)>" in collision
        and "3" in collision
        and "collision-source" in collision_body,
        "shifted repl restore": '"shifted"' in shifted_result
        and "scheme@(guile-user)>" in shifted_result
        and "#t" in shifted_repl.split("scheme@(guile-user)>")[0]
        and "3" in shifted_sum,
    }
    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        print("REPL PTY checks failed: " + ", ".join(failed), file=sys.stderr)
        print(text[-2500:], file=sys.stderr)
        print("--- two-pane ---", file=sys.stderr)
        print(two_pane[-1500:], file=sys.stderr)
        print("--- collision ---", file=sys.stderr)
        print(collision[-1500:], file=sys.stderr)
        print("--- shifted ---", file=sys.stderr)
        print(shifted[-1500:], file=sys.stderr)
        return 1
    print("REPL PTY checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
