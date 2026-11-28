# 0004 — The rootfs control plane does not depend on the card

## Context

`osctl` is shipped in the rootfs and is advertised as usable when the launcher
has crashed, the games card is missing or the system card did not mount. Yet
`osctl power`, `osctl apps` and `osctl cores` delegated to the card-side
`tsuchi-ctl`. `osctl cores` also relied on `tsuchi-ctl`'s search of
`/mnt/system/Emus/h700`, while the stock runtime actually keeps its cores in
`/mnt/system/stock/deep/retro/cores`; the launcher and `play.sh` used the latter.

The launcher's app page (`apps_scan()` in `src/ui.c`) and `tsuchi-ctl apps`
also carried separate copies of the same five app roots.

## Decision

Commands that only need rootfs state are implemented in `osctl`:

- `power status|sleep|wake` signals the power daemon and reads the standby
  marker directly;
- `apps` scans the card roots;
- `cores` scans the runtime trees used by `play.sh` and the stock layout.

`tsuchi-ctl` remains the upstream-BaseOS compatibility interface. On TsuchiOS
it delegates `apps`, `cores`, `power`, `sleep` and `wake` to `osctl`; its old
code stays only as the fallback for a rootfs without `osctl`.

The launcher remains the authority for which app roots exist. `osctl cmd_apps`
must scan the same set, and the hygiene gate compares the two lists so a new
root cannot be added to only one side.

## Consequences

- Power, app and core queries work without a card script.
- The stale core path is gone; the CLI and `play.sh` see the same runtime.
- A new app root is a two-file change (launcher + osctl) plus the hygiene test,
  which is the intended cost of a cross-language contract.
