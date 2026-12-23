#!/usr/bin/env python3
"""Run the TsuchiOS host test suite.

    python tools/tests/run_all.py              # all tests
    python tools/tests/run_all.py --quick      # host-only, skip Docker/qemu tests
    python tools/tests/run_all.py --filter ui  # names containing "ui"
    python tools/tests/run_all.py --list

The repository hygiene test runs first in this Python. Shell tests run
directly on POSIX; on Windows they run through WSL. A test that needs a
missing prerequisite prints SKIP and exits 0, so the summary distinguishes
"not applicable" from "broken" by its last output line.

Exit code 0 only when every test passed or skipped.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TESTS = os.path.join(ROOT, "tools", "tests")

# These need Docker and a built arm64 rootfs. --quick leaves them out instead
# of making every edit wait for an image build.
INTEGRATION = {"test-onecard-launch.sh", "test-portmaster.sh", "test-ssh-login.sh"}

def wsl_path(path: str) -> str:
    """C:\\dir -> /mnt/c/dir, the layout WSL uses by default."""
    path = os.path.abspath(path).replace("\\", "/")
    if len(path) > 1 and path[1] == ":":
        path = "/mnt/" + path[0].lower() + path[2:]
    return path


FORWARDED = (
    "TSUCHI_BIN", "TSUCHI_ASSETS", "TSUCHI_CONFIG", "TSUCHI_PLAY",
    "TSUCHI_LAUNCH", "QEMU", "TSUCHIOS_BUILD_DIR",
)


def shell_env() -> str:
    """Forward test-relevant host settings into WSL, converting drive paths."""
    parts = []
    for name in FORWARDED:
        value = os.environ.get(name)
        if not value:
            continue
        if len(value) > 1 and value[1] == ":":
            value = wsl_path(value)
        parts.append(f"{name}='{value}'")
    return " ".join(parts)


def shell_command(script: str) -> list[str] | None:
    if os.name != "nt":
        return ["sh", script]
    wsl = shutil.which("wsl")
    if not wsl:
        return None
    rel = os.path.relpath(script, ROOT).replace("\\", "/")
    env = shell_env()
    prefix = f"{env} " if env else ""
    return [wsl, "-e", "sh", "-lc", f"cd '{wsl_path(ROOT)}' && {prefix}sh '{rel}'"]


def run(command: list[str], timeout: int) -> tuple[int, str]:
    try:
        proc = subprocess.run(
            command, cwd=ROOT, capture_output=True, text=True,
            encoding="utf-8", errors="replace", timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return 124, f"TIMEOUT after {timeout}s"
    return proc.returncode, (proc.stdout or "") + (proc.stderr or "")


def last_line(text: str) -> str:
    for line in reversed(text.splitlines()):
        if line.strip():
            return line.strip()
    return ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--quick", action="store_true", help="skip Docker/rootfs integration tests")
    parser.add_argument("--filter", default="", help="only test names containing this text")
    parser.add_argument("--list", action="store_true", help="print the selected tests")
    parser.add_argument("--timeout", type=int, default=600, help="per-test timeout in seconds")
    parser.add_argument("--verbose", action="store_true", help="print successful test output too")
    args = parser.parse_args()

    shell_scripts = sorted(
        name for name in os.listdir(TESTS)
        if name.startswith("test-") and name.endswith(".sh")
    )
    py_scripts = sorted(
        name for name in os.listdir(TESTS)
        if name.startswith("test-") and name.endswith(".py")
        and name != "test-repo-hygiene.py"
    )
    if args.quick:
        shell_scripts = [name for name in shell_scripts if name not in INTEGRATION]
    if args.filter:
        shell_scripts = [name for name in shell_scripts if args.filter in name]
        py_scripts = [name for name in py_scripts if args.filter in name]
    if args.list:
        for name in py_scripts + shell_scripts:
            print(name)
        return 0

    failures = 0
    skipped = 0
    started = time.time()

    print("== test-repo-hygiene.py")
    rc, out = run([sys.executable, os.path.join(TESTS, "test-repo-hygiene.py")], args.timeout)
    print(f"{'PASS' if rc == 0 else 'FAIL'}  test-repo-hygiene.py  {last_line(out)[:120]}")
    if rc != 0:
        failures += 1
        print(out)

    for name in py_scripts:
        rc, out = run([sys.executable, os.path.join(TESTS, name)], args.timeout)
        text = last_line(out)
        if rc == 0:
            print(f"PASS  {name}  {text[:120]}")
            if args.verbose:
                print(out)
        else:
            failures += 1
            print(f"FAIL  {name}  {text[:120]}")
            print(out)

    for name in shell_scripts:
        command = shell_command(os.path.join(TESTS, name))
        if command is None:
            print(f"SKIP  {name}  (no WSL on this host)")
            skipped += 1
            continue
        rc, out = run(command, args.timeout)
        text = last_line(out)
        if rc == 0:
            if text.upper().startswith("SKIP"):
                skipped += 1
                status = "SKIP"
            else:
                status = "PASS"
            print(f"{status}  {name}  {text[:120]}")
            if args.verbose:
                print(out)
        else:
            failures += 1
            print(f"FAIL  {name}  {text[:120]}")
            print(out)

    elapsed = time.time() - started
    total = len(py_scripts) + len(shell_scripts) + 1
    print(f"\n{total} tests: {total - failures - skipped} passed, {skipped} skipped, "
          f"{failures} failed in {elapsed:.1f}s")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
