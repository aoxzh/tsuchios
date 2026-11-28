# 0001 — Delete superseded code; git history is the archive

## Context

The repository accumulated one-off device probes (`tools/_p_*`,
`tools/_probe*`, `tools/p_*`), their private C helpers, a duplicate vendored
`third_party/stb_*` tree, a legacy frontend stub and stale screenshot/report
files. None had a caller in the build, the tests, the docs or the device
runtime. They made every search noisier and implied several parallel ways to
do the same thing.

Keeping “just in case” copies is not free: a future reader cannot tell whether
a file is current, historical or load-bearing, and an agent may edit the wrong
copy.

## Decision

When a file has no caller and its content is either duplicated elsewhere or
only useful as history, delete it. Git history preserves it; a note in
The internal cleanup log records why it went.

A file stays when at least one of these is true:

1. the build, a test, a documented workflow or the runtime reads it;
2. it is the single source of truth for a concept (see
   `docs/architecture.md`);
3. it is user-supplied input that cannot be regenerated (never committed
   anyway).

“Might be useful later” is not a reason to keep a file. Re-adding a deleted
probe from history is cheap; auditing a tree of dead probes is not.

## Consequences

- Searches and reviews see only live code.
- `tools/tests/test-repo-hygiene.py` rejects the return of the same debris
  patterns.
- Historical investigations that are still valuable belong in `docs/` as a
  written result, not as an executable one-off.
