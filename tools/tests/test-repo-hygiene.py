#!/usr/bin/env python3
"""Repository hygiene gate for TsuchiOS.

Run from anywhere:

    python tools/tests/test-repo-hygiene.py

It checks rules that are cheap to verify and expensive to remember:

  * no tracked build debris or one-off probe scripts;
  * one copy of each vendored stb header, under src/;
  * no internal progress notes or private absolute paths in tracked files;
  * the device matrix and the prepared manifests describe the same targets;
  * the card-side files named by tools/make_dist.py exist;
  * the required canonical files are present.

Exit code 0 means clean. The checks read `git ls-files`, so an untracked local
scratch file never fails the gate.
"""

from __future__ import annotations

import ast
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# Paths that must never be tracked. Keep this list about the shape of a file,
# not about one historical cleanup.
FORBIDDEN_PATH = [
    (re.compile(r"(^|/)__pycache__/"), "Python bytecode cache"),
    (re.compile(r"\.(pyc|pyo)$"), "Python bytecode"),
    (re.compile(r"(^|/)(_p_|_probe|p_)[^/]*\.sh$"), "one-off device probe script"),
    (re.compile(r"\.(orig|rej|swp)$"), "merge/editor leftover"),
    (re.compile(r"~$"), "editor backup"),
    (re.compile(r"(^|/)PROGRESS\.md$"), "internal progress notes"),
    (re.compile(r"(^|/)(PROJECT-)?HANDOFF\.md$"), "internal handoff notes"),
    (re.compile(r"(^|/)handoff-\d{8}/"), "internal handoff notes"),
    (re.compile(r"(^|/)docs/status-[^/]*\.md$"), "internal status snapshot"),
    (re.compile(r"(^|/)search\.bin$"), "superseded generated search index"),
    (re.compile(r"(^|/)id_(?:rsa|ed25519|ecdsa)$"), "private SSH key"),
]

# Secrets and developer-machine paths. Tests may use documentation addresses
# such as 10.0.0.2; absolute home directories may not appear at all.
FORBIDDEN_CONTENT = [
    (re.compile(r"[A-Za-z]:\\\\Users\\\\"), "Windows user path"),
    (re.compile(r"/mnt/[a-z]/Users/"), "WSL user path"),
    (re.compile(r"(?<![\w.-])/(?:Users|home)/[A-Za-z0-9_.-]+/"), "absolute home directory"),
    (re.compile(r"-----BEGIN (?:OPENSSH|RSA|EC|DSA) PRIVATE KEY-----"), "private key"),
    (
        re.compile(
            r"(?<![\d.])(?:192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}(?![\d.])"
        ),
        "private LAN address",
    ),
]

REQUIRED = [
    "README.md",
    "README.zh-CN.md",
    "LICENSE",
    "src/tsuchi.h",
    "src/main.c",
    "docs/architecture.md",
    "os/devices.json",
    "os/TSUCHIOS_VERSION",
    "os/VERSION",
    "os/build-tsuchios.sh",
    "tools/make_dist.py",
    "tools/tests/test-repo-hygiene.py",
    "tools/tests/test-util.sh",
    "tools/tests/util_test.c",
    "src/util.c",
    "src/util.h",
    "src/paths.h",
]

UTIL_SYMBOLS = {
    "path_basename", "path_stem", "str_trim", "shell_quote", "url_encode",
    "read_text_file", "file_readable", "file_is_regular",
}

TEXT_SUFFIXES = {
    ".c", ".h", ".sh", ".py", ".md", ".txt", ".json", ".conf", ".service",
    ".rules", ".yml", ".yaml", ".toml", ".ini", ".cfg", ".example", ".list",
}


def fail(message: str) -> None:
    print("FAIL: " + message, file=sys.stderr)
    raise SystemExit(1)


def tracked_files() -> list[str]:
    out = subprocess.check_output(["git", "-C", ROOT, "ls-files", "-z"])
    return [p.decode("utf-8") for p in out.split(b"\0") if p]


def read_text(rel: str) -> str:
    path = os.path.join(ROOT, rel)
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read()


def check_paths(files: list[str]) -> None:
    problems = []
    for rel in files:
        for pattern, why in FORBIDDEN_PATH:
            if pattern.search(rel):
                problems.append(f"{rel}: {why}")
    if problems:
        fail("tracked build debris:\n  " + "\n  ".join(problems))


def check_content(files: list[str]) -> None:
    problems = []
    for rel in files:
        if os.path.splitext(rel)[1].lower() not in TEXT_SUFFIXES:
            continue
        text = read_text(rel)
        for pattern, why in FORBIDDEN_CONTENT:
            match = pattern.search(text)
            if match:
                line = text.count("\n", 0, match.start()) + 1
                problems.append(f"{rel}:{line}: {why}")
    if problems:
        fail("private data in tracked files:\n  " + "\n  ".join(problems))


def check_history() -> None:
    """Scan every blob reachable from any ref, not only the checked-out files."""
    listing = subprocess.check_output(
        ["git", "-C", ROOT, "rev-list", "--objects", "--all"], text=True
    )
    blobs: dict[str, str] = {}
    for line in listing.splitlines():
        sha, _, rel = line.partition(" ")
        blobs.setdefault(sha, rel)

    if not blobs:
        return

    proc = subprocess.Popen(
        ["git", "-C", ROOT, "cat-file", "--batch"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
    )
    assert proc.stdin is not None and proc.stdout is not None
    problems = []
    try:
        for sha, rel in blobs.items():
            proc.stdin.write(sha.encode("ascii") + b"\n")
            proc.stdin.flush()
            header = proc.stdout.readline().decode("ascii", "replace").split()
            if len(header) != 3:
                continue
            kind, size = header[1], int(header[2])
            data = proc.stdout.read(size)
            proc.stdout.read(1)  # trailing newline from --batch
            if kind != "blob" or size > 4 * 1024 * 1024:
                continue
            try:
                text = data.decode("utf-8")
            except UnicodeDecodeError:
                continue
            for pattern, why in FORBIDDEN_CONTENT:
                match = pattern.search(text)
                if match:
                    problems.append(f"{rel or sha}: {why}")
                    break
    finally:
        proc.stdin.close()
        proc.wait()

    if problems:
        fail("private data in git history:\n  " + "\n  ".join(sorted(set(problems))))


def check_exec_bits() -> None:
    """Every tracked script with a shebang must be executable in git."""
    listing = subprocess.check_output(["git", "-C", ROOT, "ls-files", "-s", "-z"])
    problems = []
    for entry in listing.split(b"\0"):
        if not entry:
            continue
        meta, rel = entry.split(b"\t", 1)
        mode = meta.split()[0].decode("ascii")
        path = os.path.join(ROOT, rel.decode("utf-8"))
        try:
            with open(path, "rb") as handle:
                first = handle.readline(120)
        except OSError:
            continue
        if first.startswith(b"#!") and mode != "100755":
            problems.append(rel.decode("utf-8"))
    if problems:
        fail("scripts are not executable in git:\n  " + "\n  ".join(problems))


def check_vendored_headers(files: list[str]) -> None:
    copies: dict[str, list[str]] = {}
    for rel in files:
        name = os.path.basename(rel)
        if re.fullmatch(r"stb_[a-z_]+\.h", name):
            copies.setdefault(name, []).append(rel)
    problems = []
    for name, paths in sorted(copies.items()):
        if len(paths) > 1:
            problems.append(f"{name}: " + ", ".join(paths))
        elif not paths[0].startswith("src/"):
            problems.append(f"{name}: canonical copy must live in src/, found {paths[0]}")
    if problems:
        fail("duplicate or misplaced vendored header:\n  " + "\n  ".join(problems))


def check_required() -> None:
    missing = [rel for rel in REQUIRED if not os.path.isfile(os.path.join(ROOT, rel))]
    if missing:
        fail("missing canonical file(s): " + ", ".join(missing))


def check_device_matrix() -> None:
    matrix_path = os.path.join(ROOT, "os", "devices.json")
    with open(matrix_path, encoding="utf-8") as handle:
        matrix = json.load(handle)
    ids = sorted(target["id"] for target in matrix["targets"])

    prepared_dir = os.path.join(ROOT, "os", "manifest", "prepared")
    prepared = sorted(
        name[:-5]
        for name in os.listdir(prepared_dir)
        if name.endswith(".json") and not name.startswith("bundle.")
    )
    if ids != prepared:
        fail(
            "device matrix and prepared manifests disagree:\n"
            f"  devices.json: {ids}\n  prepared/:    {prepared}"
        )


def check_pack_files() -> None:
    source = read_text("tools/make_dist.py")
    tree = ast.parse(source)
    names = None
    for node in tree.body:
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name) and target.id == "SYSTEM_FILES":
                    names = ast.literal_eval(node.value)
    if not isinstance(names, list) or not names:
        fail("tools/make_dist.py no longer defines a non-empty SYSTEM_FILES list")

    base = os.path.join(ROOT, "tools", "baseos", "System")
    missing = [name for name in names if not os.path.isfile(os.path.join(base, name))]
    if missing:
        fail("make_dist.py names missing card-side files: " + ", ".join(missing))


def check_canonical_c_helpers(files: list[str]) -> None:
    problems = []
    for rel in files:
        if not rel.startswith("src/") or not rel.endswith(".c") or rel == "src/util.c":
            continue
        text = read_text(rel)
        for symbol in sorted(UTIL_SYMBOLS):
            if re.search(rf"static\s+[^\n;]*\b{re.escape(symbol)}\s*\(", text):
                problems.append(f"{rel}: private copy of {symbol}")
    if problems:
        fail("parallel implementation of a canonical helper:\n  " + "\n  ".join(problems))


def check_control_paths() -> None:
    source = read_text("src/paths.h")
    defines = dict(re.findall(r'^#define\s+(TS_\w+)\s+"([^"]+)"$', source, re.M))
    for macro in ("TS_STATE", "TS_INPUT", "TS_ACK", "TS_POWERD_PID", "TS_STANDBY"):
        if macro not in defines:
            fail(f"src/paths.h is missing {macro}")
    values = list(defines.values())
    if len(values) != len(set(values)):
        fail("src/paths.h defines two names for the same path")

    expected = {
        "os/overlay/usr/bin/osctl": {
            "FIFO": defines["TS_INPUT"],
            "STATE": defines["TS_STATE"],
            "ACK": defines["TS_ACK"],
            "POWERD_PID": defines["TS_POWERD_PID"],
            "STANDBY": defines["TS_STANDBY"],
        },
        "tools/baseos/System/tsuchi-ctl": {
            "FIFO": defines["TS_INPUT"],
            "STATE": defines["TS_STATE"],
            "POWERD_PID": defines["TS_POWERD_PID"],
            "STANDBY": defines["TS_STANDBY"],
        },
    }
    problems = []
    for rel, wanted in expected.items():
        text = read_text(rel)
        for name, path in wanted.items():
            match = re.search(rf"^{name}=(\S+)\s*$", text, re.M)
            if not match:
                problems.append(f"{rel}: no {name}= assignment")
            elif match.group(1) != path:
                problems.append(f"{rel}: {name}={match.group(1)} != {path}")
    if problems:
        fail("control-path contract drifted:\n  " + "\n  ".join(problems))


OSCTL_ALIASES = {
    "log", "collection", "saves", "ingame", "screenshot", "guide", "-h", "--help",
}


def check_osctl_help() -> None:
    text = read_text("os/overlay/usr/bin/osctl")
    block = re.search(r"^HELP='(.*?)'$", text, re.S | re.M)
    dispatch = re.search(r'^case "\$cmd" in\n(.*?)^esac$', text, re.S | re.M)
    if not block or not dispatch:
        fail("osctl help block or dispatch case not found")
    documented: set[str] = set()
    for line in block.group(1).splitlines():
        if not line.strip():
            continue
        usage = line.split("  ")[0]
        match = re.match(r"^([a-z-]+)(?: \| ([a-z-]+))?", usage)
        if match:
            documented.update(group for group in match.groups() if group)
    labels: set[str] = set()
    for line in dispatch.group(1).splitlines():
        match = re.match(r"\s*([a-z|_-]+)\)", line)
        if match:
            labels.update(match.group(1).split("|"))
    missing = sorted(labels - OSCTL_ALIASES - documented)
    phantom = sorted(documented - labels)
    if missing or phantom:
        fail(
            "osctl help/dispatch drift:\n"
            f"  dispatch without help: {missing}\n"
            f"  help without dispatch: {phantom}"
        )


def check_firmware_model_ids() -> None:
    import importlib.util

    path = os.path.join(ROOT, "os", "tools", "boot_payload.py")
    spec = importlib.util.spec_from_file_location("tsuchi_boot_payload", path)
    if spec is None or spec.loader is None:
        fail("cannot load os/tools/boot_payload.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)

    with open(os.path.join(ROOT, "os", "devices.json"), encoding="utf-8") as handle:
        matrix = json.load(handle)
    device_ids = {target["id"] for target in matrix["targets"]}
    model_ids = set(module.MODEL_IDS)
    if device_ids != model_ids:
        fail(
            "devices.json and the bootloader model IDs disagree:\n"
            f"  only in devices.json: {sorted(device_ids - model_ids)}\n"
            f"  only in boot_payload: {sorted(model_ids - device_ids)}"
        )
    if sorted(module.MODEL_IDS.values()) != list(range(1, len(model_ids) + 1)):
        fail("bootloader model IDs must be contiguous starting at 1")


def check_release_version() -> None:
    version = read_text("os/TSUCHIOS_VERSION").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        fail(f"os/TSUCHIOS_VERSION is not x.y.z: {version!r}")
    for rel in ("README.md", "README.zh-CN.md"):
        if f"**{version}**" not in read_text(rel):
            fail(f"{rel} does not state the current version **{version}**")


def check_core_roots() -> None:
    data = read_text("src/data.c")
    match = re.search(r"int cores_installed_count\(void\)\s*\{(.*?)\n\}", data, re.S)
    if not match:
        fail("cannot find cores_installed_count in src/data.c")
    c_dirs = set(re.findall(r'"(/mnt/[^"]+)"', match.group(1)))

    osctl = read_text("os/overlay/usr/bin/osctl")
    match = re.search(r"^cmd_cores\(\) \{(.*?)^\}", osctl, re.S | re.M)
    if not match:
        fail("cannot find cmd_cores in osctl")
    shell_dirs = {
        root.rstrip("/;\"'")
        for root in re.findall(r"(/mnt/[^\s]+)", match.group(1))
        if root.startswith("/mnt/")
    }
    if c_dirs != shell_dirs:
        fail(
            "core roots differ between src/data.c and osctl:\n"
            f"  data.c: {sorted(c_dirs)}\n  osctl:  {sorted(shell_dirs)}"
        )


def check_screen_registry() -> None:
    table = read_text("src/screens.c")
    entries = re.findall(
        r'\{SCR_\w+,\s*"([^"]+)",\s*(?:NULL|"([^"]+)"),\s*([01])\}', table
    )
    if not entries:
        fail("cannot parse the screen registry in src/screens.c")
    remote = set()
    for name, alias, is_remote in entries:
        if is_remote == "1":
            remote.add(name)
            if alias:
                remote.add(alias)

    help_text = read_text("os/overlay/usr/bin/osctl")
    block = re.search(r"^HELP='(.*?)'$", help_text, re.S | re.M)
    if not block:
        fail("cannot find the osctl HELP block")
    line = re.search(r"^ui screen <page>\s+(.+)$", block.group(1), re.M)
    if not line:
        fail("osctl help has no 'ui screen <page>' line")
    documented = set(line.group(1).split())
    if remote != documented:
        fail(
            "screen registry and osctl help disagree:\n"
            f"  only in screens.c: {sorted(remote - documented)}\n"
            f"  only in osctl:     {sorted(documented - remote)}"
        )


def check_app_roots() -> None:
    ui = read_text("src/ui.c")
    blocks = re.findall(r"const char\*roots\[\]\s*=\s*\{(.*?)\};", ui, re.S)
    app_block = next((block for block in blocks if "/apps" in block or "APPS" in block), None)
    if app_block is None:
        fail("cannot find the app roots in src/ui.c")
    c_roots = set(re.findall(r'"(/mnt/[^"]+)"', app_block))

    osctl = read_text("os/overlay/usr/bin/osctl")
    match = re.search(r"^cmd_apps\(\) \{(.*?)^\}", osctl, re.S | re.M)
    if not match:
        fail("cannot find cmd_apps in osctl")
    shell_roots = set(re.findall(r'"(/mnt/[^"]+)"', match.group(1)))
    shell_roots.update(re.findall(r"(/mnt/[^\s]+)", match.group(1)))
    # The C array is the launcher page; osctl must scan exactly the same roots.
    shell_roots = {root.rstrip("/;\"'") for root in shell_roots if root.startswith("/mnt/")}
    if c_roots != shell_roots:
        fail(
            "app roots differ between src/ui.c and osctl:\n"
            f"  ui.c:  {sorted(c_roots)}\n  osctl: {sorted(shell_roots)}"
        )


def check_translations() -> None:
    import importlib.util

    path = os.path.join(ROOT, "tools", "lang", "extract.py")
    spec = importlib.util.spec_from_file_location("tsuchi_lang_extract", path)
    if spec is None or spec.loader is None:
        fail("cannot load tools/lang/extract.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)

    keys = module.source_keys()
    table = module.load(os.path.join(ROOT, "lang", "en.txt"))
    missing = [key for key in keys if key not in table]
    stale = [key for key in table if key not in keys]
    bad = [key for key in table if key in keys and module.FMT.findall(key) != module.FMT.findall(table[key])]
    if missing or stale or bad:
        fail(
            "lang/en.txt is out of date: "
            f"{len(missing)} missing, {len(stale)} stale, {len(bad)} format mismatches"
        )


def check_generated_skill() -> None:
    import importlib.util

    path = os.path.join(ROOT, "tools", "os", "sync_skill.py")
    spec = importlib.util.spec_from_file_location("tsuchi_sync_skill", path)
    if spec is None or spec.loader is None:
        fail("cannot load tools/os/sync_skill.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)

    actual = read_text(".claude/skills/tsuchi-device/SKILL.md")
    if actual != module.build():
        fail("Claude skill is stale: run sh tools/os/sync-skill.sh")


def main() -> int:
    if not os.path.isdir(os.path.join(ROOT, ".git")):
        # A worktree has .git as a file, not a directory.
        if not os.path.isfile(os.path.join(ROOT, ".git")):
            fail(f"{ROOT} is not a git checkout")
    files = tracked_files()
    check_paths(files)
    check_exec_bits()
    check_content(files)
    check_history()
    check_vendored_headers(files)
    check_canonical_c_helpers(files)
    check_control_paths()
    check_osctl_help()
    check_release_version()
    check_app_roots()
    check_core_roots()
    check_screen_registry()
    check_translations()
    check_generated_skill()
    check_required()
    check_device_matrix()
    check_firmware_model_ids()
    check_pack_files()
    print(f"PASS test-repo-hygiene ({len(files)} tracked files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
