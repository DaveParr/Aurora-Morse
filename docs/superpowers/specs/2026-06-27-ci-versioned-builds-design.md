---
date: 2026-06-27
status: approved
---

# CI and Versioned Builds Design

## Goal

Adopt the changes from the `qubit-aurora-template` repo to give Aurora-Morse versioned build artifacts and a GitHub Actions CI pipeline.

## What Changes

### `config.mk`

Add a `FIRMWARE_VERSION` variable that resolves to the exact git tag (e.g. `1.0.0`) on tagged commits, or `dev` on everything else. CI can override it on the command line.

```makefile
FIRMWARE_VERSION ?= $(shell (git describe --tags --exact-match 2>/dev/null || echo dev) | sed 's/^v//')
```

### Root `Makefile`

Three targets change:

- **`build`** — passes `TARGET=$(PROJECT)-$(FIRMWARE_VERSION)` so the output binary is named `aurora-morse-1.0.0.bin` (or `aurora-morse-dev.bin` locally).
- **`flash`** — copies the versioned `.bin` file to the USB mount and echoes the versioned name.
- **`libdaisy`** — also builds DaisySP alongside libDaisy (previously DaisySP required a separate manual command; now both are covered by one target).

### `aurora-morse/Makefile`

Add `C_DEFS += -DFIRMWARE_VERSION=\"$(FIRMWARE_VERSION)\"` immediately after `include ../config.mk`. This exposes the version string to C++ code (currently unused but available for future debug output).

### `.github/workflows/ci.yml`

New file. Three jobs:

1. **test** — runs `make -C aurora-morse/tests` (host-native g++ build and doctest suite, no ARM toolchain needed).
2. **build** — installs `gcc-arm-none-eabi` via apt, builds libDaisy+DaisySP, then discovers and builds all project subdirectories dynamically. Uploads `.bin` files as a `firmware` artifact.
3. **release** — runs only on `v*` tags. Downloads the firmware artifact and creates a GitHub Release with auto-generated notes and the `.bin` files attached.

Triggers: all branch pushes, all PRs, all `v*` tags.

The template's `ci.yml` is adopted verbatim except the test job references `aurora-morse/tests` instead of `hello-aurora/tests`.

### `run-aurora-morse` skill

Two stale facts must be corrected:

- Binary path: was `<PROJECT>/build/<PROJECT>.bin`, is now `<PROJECT>/build/<PROJECT>-<FIRMWARE_VERSION>.bin`.
- DaisySP setup: the skill documents a manual `make -C lib/Aurora-SDK/libs/DaisySP` workaround. After this change `make libdaisy` covers both libraries; the workaround and its gotcha note are removed.

## Local Dev Impact

- `make build PROJECT=aurora-morse` produces `aurora-morse/build/aurora-morse-dev.bin` on untagged commits.
- `make flash PROJECT=aurora-morse MOUNT=<MOUNT>` still works unchanged — it resolves the versioned path internally.
- First setup: `make libdaisy` now also builds DaisySP, so no separate command is needed.

## Release Flow

```
git tag v1.0.0
git push origin v1.0.0
```

GitHub Actions builds all projects, names the artifact `aurora-morse-1.0.0.bin`, and publishes a GitHub Release with it attached.

## Out of Scope

- Using `FIRMWARE_VERSION` in C++ code (just defined, not used).
- Multiple project subdirectories (only `aurora-morse/` exists today; CI discovery handles any future additions automatically).
