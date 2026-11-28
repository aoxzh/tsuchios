# 0002 — One canonical C utility module

## Context

The launcher modules had grown private copies of the same small helpers:

| Helper | Copies | Difference found |
|---|---|---|
| basename | 3 | identical |
| stem | 4 | two stripped only the extension, two also the directory |
| trim | 3 | identical |
| shell quote | 5 | identical logic with three different truncation bounds |
| URL encode | 2 | one returned the length, one did not |
| read file | 2 | one truncated at 8 MiB, one rejected larger files |
| regular file | 3 | one extra empty-string test |
| readable file | 2 | `R_OK` vs `F_OK` |

The copies were small, so the duplication looked harmless. In practice a fix
had to be repeated five times, and the `stem` copies had already diverged:
callers passed either a path or a basename depending on which copy they hit.

## Decision

`src/util.c` is the only implementation of these concepts. `src/util.h` is the
contract. Modules include it directly; `tsuchi.h` does not re-export it, so a
module's dependency on a helper stays visible.

Names describe the exact semantics:

- `path_basename` never strips an extension.
- `path_stem` always means “basename without its last extension”.
- `shell_quote` always produces one quoted shell word.
- `url_encode` always percent-encodes a query component and returns its length.
- `file_readable` requires `R_OK`; `file_is_regular` requires a regular file.
- `read_text_file` rejects empty and over-8-MiB files instead of silently
  truncating, so a partial XML/JSON document cannot be mistaken for a valid one.

A helper that is genuinely local stays `static`. A second copy of a `util`
concept is a review error; the host test `tools/tests/test-util.sh` is the
behaviour baseline.

## Consequences

- One place to fix a quoting or path bug.
- Module tests link `src/util.c`; the dependency is explicit in each test
  script.
- The stricter `read_text_file` rejects oversized metadata instead of parsing a
  truncated document. No caller depended on truncation.
