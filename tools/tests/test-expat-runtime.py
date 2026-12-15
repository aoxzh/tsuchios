#!/usr/bin/env python3
"""The image build must ship the libexpat Python 3.10 now requires.

Ubuntu 22.04's python3.10 (3.10.12-1~22.04.19) calls XML_SetHashSalt16Bytes.
The stock harvest's libexpat.so.1 does not export it, so the rootfs check
dies with "undefined symbol" and the tag image job never publishes a release.
This does not download Ubuntu; it only checks the build scripts still close
that gap.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


def main():
    runtime = read("os/build-glibc-runtime.sh")
    rootfs = read("os/build-rootfs.sh")
    smoke = read("tools/tests/portmaster-smoke.inside.sh")
    problems = []
    if "libexpat1" not in runtime:
        problems.append("build-glibc-runtime.sh does not download libexpat1")
    if "libexpat.so.1" not in runtime:
        problems.append("build-glibc-runtime.sh does not install libexpat.so.1")
    if "XML_SetHashSalt16Bytes" not in runtime:
        problems.append("build-glibc-runtime.sh does not require XML_SetHashSalt16Bytes")
    if "xml.etree.ElementTree" not in rootfs:
        problems.append("build-rootfs.sh does not import xml.etree.ElementTree")
    if "xml.etree.ElementTree" not in smoke:
        problems.append("portmaster smoke does not import xml.etree.ElementTree")
    # The docker script is one single-quoted string. An apostrophe in a
    # comment closes it, and sh then dies at the next parenthesis. The tag
    # image job spends an hour in earlier builds before it reaches this file.
    syntax = subprocess.run(
        ["sh", "-n", os.path.join(ROOT, "os/build-glibc-runtime.sh")],
        capture_output=True,
        text=True,
    )
    if syntax.returncode != 0:
        detail = (syntax.stderr or syntax.stdout).strip()
        problems.append("build-glibc-runtime.sh is not valid sh: " + detail)
    if problems:
        print("FAIL test-expat-runtime")
        for line in problems:
            print("  " + line)
        return 1
    print("PASS test-expat-runtime")
    return 0


if __name__ == "__main__":
    sys.exit(main())
