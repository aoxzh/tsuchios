# Contributing

Thanks for helping TsuchiOS. This repository is a complete handheld system:
the `src/` launcher, the `os/` BaseOS-derived image/build tree, the card-side
`tools/baseos/System/` scripts, and the release tooling.

## Ground rules

- One canonical implementation per concept. Do not add a second copy of a
  helper, path constant, screen name or build step.
- Keep `src/` headless modules free of UI dependencies; the host tests compile
  them without a display.
- Build changes must preserve the card-side contract in `src/paths.h` and the
  generated Claude skill.
- Do not commit ROMs, BIOS files, vendor firmware, Wi-Fi credentials, private
  IPs, SSH keys or machine-specific absolute paths.
- Run the hygiene gate before opening a PR.

## Local checks

```sh
python tools/tests/test-repo-hygiene.py
python tools/tests/run_all.py --quick
python -m pip install -r site/requirements.txt && python -m mkdocs build --strict -f site/mkdocs.yml
```

The last command builds the user guide. GitHub Actions does the same on pull
requests and publishes the site from `main`.

`--quick` runs the host suite and skips the Docker/rootfs integration tests.
Tests that need a built launcher, qemu or Docker skip themselves rather than
failing.

Build the static aarch64 launcher:

```sh
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
python tools/build_cross.py --smoke
```

or directly:

```sh
aarch64-linux-gnu-gcc -O2 -static -Isrc -o work/cross/tsuchi src/*.c -lm -lpthread
```

## Build a card pack

`tools/make_dist.py` expects a card (or a directory) with `tsuchi/font.ttf`
and the launcher assets. From the repository, stage the tracked assets:

```sh
mkdir -p /tmp/tsuchi-card/tsuchi
cp assets/default.ttf /tmp/tsuchi-card/tsuchi/font.ttf
cp -r assets/appicons /tmp/tsuchi-card/tsuchi/icons
cp -r assets/sfx /tmp/tsuchi-card/tsuchi/sfx
python tools/make_dist.py --from /tmp/tsuchi-card
```

The pack is written to `work/dist/tsuchi`.

## Build the image

```sh
BASEOS_BUILD=$(git rev-parse --short HEAD) \
TSUCHI_PACK=$PWD/work/dist/tsuchi \
sh os/build-tsuchios.sh rgcubexx
```

The first run downloads the public prepared bundle into the build mirror; no
vendor image is needed. Requires Linux or WSL with Docker and QEMU/binfmt. The
build assembles the rootfs, boots it under QEMU, injects the launcher, and
writes:

```text
os/work/rgcubexx/tsuchios-rgcubexx-<version>.img.zip
os/work/rgcubexx/tsuchios-rgcubexx-<version>.bosupd
```

The prepared bundle URL is public; vendor images are not required.

## CI

`.github/workflows/build.yml` runs the host tests and cross build on every
push/PR. A tag or manual dispatch builds the pack, image and update payload
with Docker/QEMU and attaches them to the GitHub Release. No secrets are
required.

## Commits

- One coherent change per commit; include the verification command and result
  in the message when it is not obvious.
- Prefer deleting an obsolete path to keeping a compatibility layer.
- Update `docs/architecture.md` or an ADR when a boundary moves.

## Licence

By contributing you agree that your changes are licensed under the repository
licence (see `LICENSE`).
