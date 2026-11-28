#pragma once
#include <stddef.h>

/* Small, dependency-free helpers shared by the launcher modules.
 *
 * These are the canonical implementations. Do not add a private copy to a
 * module: if the semantics differ, give the new behaviour a new name here so
 * the difference is visible at the call site. */

/* Basename of a '/'-separated path. Returns a pointer into path. */
const char *path_basename(const char *path);

/* Copy the basename of path into out and drop its last extension.
 * "/a/b/Game (USA).gba" -> "Game (USA)"; ".hidden" stays ".hidden". */
void path_stem(const char *path, char *out, size_t cap);

/* POSIX-style dirname: "/a/b" -> "/a", "/a" -> "/", "a" -> ".". */
void path_dirname(const char *path, char *out, size_t cap);

/* Trim spaces, tabs, CR and LF from both ends, in place. */
void str_trim(char *s);

/* Quote one argument for /bin/sh. Output is always NUL-terminated; a result
 * that does not fit is truncated. Size the buffer as if every byte became
 * four (quote, backslash, quote, quote). */
void shell_quote(const char *s, char *out, size_t cap);

/* Percent-encode for a URL query. Returns the number of bytes written. */
size_t url_encode(const char *s, char *out, size_t cap);

/* Both return 1 only for a non-empty path that passes the check. */
int file_readable(const char *path);
int file_is_regular(const char *path);

/* Read a whole file (at most 8 MiB) and NUL-terminate it. Returns 0 on
 * success; the caller owns *out. Empty and oversized files are rejected. */
int read_text_file(const char *path, char **out, size_t *len);
