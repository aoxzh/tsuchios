# 0003 — Runtime control paths live in one header

## Context

The launcher, the power daemon, `osctl` and the card-side `tsuchi-ctl` exchange
state through files under `/tmp` and through a FIFO. The names were string
literals in every module and in two shell scripts. `power.c` even had a second
layer of local macros (`PIDFILE`, `INGAME`, ...) over the literals.

The bug this invites is already visible in the tree: the PIN pairing code wrote
`/tmp/tsuchi-bt-pin.in` through one literal and told `bluetoothctl` to read the
same path through another. A rename in one place would silently break pairing,
and the shell endpoint would fail only on a device.

## Decision

`src/paths.h` names every runtime file that the launcher owns. C modules use
the macros directly; no local alias macros. The cross-language endpoints
(`TS_STATE`, `TS_INPUT`, `TS_ACK`, `TS_POWERD_PID`, `TS_STANDBY`) are a
contract with `osctl` and `tsuchi-ctl`, and `tools/tests/test-repo-hygiene.py`
parses both sides and fails when they differ. `osctl` owns power control
directly, so those two endpoints work without a card-side script.

Paths used by one module only (the Wi-Fi supplicant socket, the next-action
marker) stay local. The scrape temp file and the Bluetooth PIN files are
included because each was already repeated as a literal.

## Consequences

- Renaming a control file is one edit plus the shell side, with a test that
  catches a missed half.
- The FIFO/state protocol is discoverable from one small header rather than by
  grepping five modules.
- Mount roots (`/mnt/sdcard`, `/mnt/system`, `/data`) intentionally stay as
  literals for now: they are fixed by the OS image and naming them would make
  ordinary path expressions harder to read without removing a real hazard.
