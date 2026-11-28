# Architecture decision records

One short file per decision that constrains future code. Format:

- **Context** — the forces and the observable problem.
- **Decision** — what is now canonical.
- **Consequences** — what becomes easier, what becomes harder, and how the
  rule is enforced.

Index:

| ADR | Decision |
|---|---|
| [0001](0001-delete-instead-of-archive.md) | Delete superseded code; git history is the archive |
| [0002](0002-canonical-c-utilities.md) | One canonical C utility module |
| [0003](0003-runtime-control-paths.md) | Runtime control paths live in one header |
| [0004](0004-rootfs-control-plane.md) | The rootfs control plane does not depend on the card |
| [0005](0005-ui-composition-root.md) | UI screens stay in one composition root until a contract earns its keep |
