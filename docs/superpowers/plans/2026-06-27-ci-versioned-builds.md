# CI and Versioned Builds Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Adopt versioned binary naming and a GitHub Actions CI pipeline from the `qubit-aurora-template`.

**Architecture:** Four targeted file edits plus one new file. `config.mk` gains a `FIRMWARE_VERSION` variable derived from git tags; the root `Makefile` threads it through `build`/`flash`/`libdaisy` targets; the project `Makefile` exposes it as a C preprocessor define; a new workflow file runs tests, builds all projects, and publishes versioned release artifacts. The `run-aurora-morse` skill is updated to match the new binary naming and the now-unified `make libdaisy` command.

**Tech Stack:** GNU Make, GitHub Actions, bash, ARM GCC (`gcc-arm-none-eabi` via apt in CI; local toolchain path in `config.mk`)

## Global Constraints

- All Makefile recipe lines must use real tabs, not spaces — Make requires this
- `FIRMWARE_VERSION` resolves to bare semver (e.g. `1.0.0`) on exact git tags, `dev` on everything else
- CI workflow is adopted verbatim from the template except `hello-aurora/tests` → `aurora-morse/tests`
- Working in worktree at `.claude/worktrees/feature+ci-versioned-builds`; commit there

---

### Task 1: Versioned build system — config.mk + root Makefile

**Files:**
- Modify: `config.mk`
- Modify: `Makefile`

**Interfaces:**
- Produces: `FIRMWARE_VERSION` variable available to all included Makefiles; `build` passes `TARGET=$(PROJECT)-$(FIRMWARE_VERSION)` to sub-make; `flash` copies the versioned `.bin`; `libdaisy` builds both libDaisy and DaisySP

- [ ] **Step 1: Verify build target currently lacks version (expected no output)**

```bash
make -n build PROJECT=aurora-morse 2>&1 | grep "TARGET="
```
Expected: no output (TARGET is not currently passed)

- [ ] **Step 2: Add FIRMWARE_VERSION to config.mk**

Append one line to the end of `config.mk`:

```makefile
FIRMWARE_VERSION ?= $(shell (git describe --tags --exact-match 2>/dev/null || echo dev) | sed 's/^v//')
```

Full file after change:
```makefile
# ARM toolchain installed to ~/.local — not in system PATH, no .bashrc changes needed.
# Override from CLI: make GCC_PATH=/other/path build PROJECT=foo
GCC_PATH ?= $(HOME)/.local/share/gcc-arm-none-eabi/gcc-arm-none-eabi-10-2020-q4-major/bin

# Resolve SDK paths relative to this file's own location so they work correctly
# whether this file is included from a project subdirectory (../config.mk)
# or from the repo root (config.mk).
_CONFIG_MK_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))

AURORA_SDK_DIR ?= $(_CONFIG_MK_DIR)lib/Aurora-SDK
LIBDAISY_DIR   ?= $(AURORA_SDK_DIR)/libs/libDaisy

FIRMWARE_VERSION ?= $(shell (git describe --tags --exact-match 2>/dev/null || echo dev) | sed 's/^v//')
```

- [ ] **Step 3: Update root Makefile — build, flash, libdaisy targets**

Replace the full contents of `Makefile` with:

```makefile
include config.mk

.PHONY: build flash libdaisy

build:
ifndef PROJECT
	$(error PROJECT is not set. Usage: make build PROJECT=hello-aurora)
endif
	$(MAKE) -C $(PROJECT) TARGET=$(PROJECT)-$(FIRMWARE_VERSION)

flash:
ifndef PROJECT
	$(error PROJECT is not set. Usage: make flash PROJECT=hello-aurora MOUNT=/media/dave/AURORA)
endif
ifndef MOUNT
	$(error MOUNT is not set. Usage: make flash PROJECT=hello-aurora MOUNT=/media/dave/AURORA)
endif
	@test -d "$(MOUNT)" || (echo "Error: $(MOUNT) is not mounted or does not exist."; exit 1)
	cp "$(PROJECT)/build/$(PROJECT)-$(FIRMWARE_VERSION).bin" "$(MOUNT)/"
	sync
	@echo "Flashed $(PROJECT)-$(FIRMWARE_VERSION).bin to $(MOUNT)/"

libdaisy:
	$(MAKE) -C lib/Aurora-SDK/libs/libDaisy GCC_PATH=$(GCC_PATH)
	$(MAKE) -C lib/Aurora-SDK/libs/DaisySP GCC_PATH=$(GCC_PATH)
```

- [ ] **Step 4: Verify build target now passes versioned TARGET**

```bash
make -n build PROJECT=aurora-morse 2>&1 | grep "TARGET="
```
Expected:
```
make -C aurora-morse TARGET=aurora-morse-dev
```

- [ ] **Step 5: Verify flash target references versioned binary**

```bash
make -n flash PROJECT=aurora-morse MOUNT=/tmp/fake 2>&1 | grep "cp "
```
Expected:
```
cp "aurora-morse/build/aurora-morse-dev.bin" "/tmp/fake/"
```

- [ ] **Step 6: Verify libdaisy now includes DaisySP**

```bash
make -n libdaisy 2>&1 | grep -E "libDaisy|DaisySP"
```
Expected (two lines):
```
make -C lib/Aurora-SDK/libs/libDaisy GCC_PATH=...
make -C lib/Aurora-SDK/libs/DaisySP GCC_PATH=...
```

- [ ] **Step 7: Commit**

```bash
git add config.mk Makefile
git commit -m "feat: add FIRMWARE_VERSION and versioned build/flash/libdaisy targets"
```

---

### Task 2: Expose FIRMWARE_VERSION as C preprocessor define

**Files:**
- Modify: `aurora-morse/Makefile`

**Interfaces:**
- Consumes: `FIRMWARE_VERSION` from `config.mk` (included via `../config.mk`)
- Produces: `FIRMWARE_VERSION` available in C++ source as a string literal (e.g. `"dev"` or `"1.0.0"`)

- [ ] **Step 1: Verify C_DEFS line is absent (expected no output)**

```bash
grep "FIRMWARE_VERSION" aurora-morse/Makefile
```
Expected: no output

- [ ] **Step 2: Add C_DEFS line to aurora-morse/Makefile**

Insert `C_DEFS += -DFIRMWARE_VERSION=\"$(FIRMWARE_VERSION)\"` immediately after `include ../config.mk`. Full file after change:

```makefile
include ../config.mk

C_DEFS += -DFIRMWARE_VERSION=\"$(FIRMWARE_VERSION)\"

TARGET   = aurora-morse
APP_TYPE = BOOT_SRAM

CPP_SOURCES = main.cpp

C_INCLUDES += -I$(AURORA_SDK_DIR)/include/

LIBDAISY_DIR ?= $(AURORA_SDK_DIR)/libs/libDaisy
DAISYSP_DIR  ?= $(AURORA_SDK_DIR)/libs/DaisySP

SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile
```

- [ ] **Step 3: Verify C_DEFS line is present**

```bash
grep "FIRMWARE_VERSION" aurora-morse/Makefile
```
Expected:
```
C_DEFS += -DFIRMWARE_VERSION=\"$(FIRMWARE_VERSION)\"
```

- [ ] **Step 4: Commit**

```bash
git add aurora-morse/Makefile
git commit -m "feat: expose FIRMWARE_VERSION as C preprocessor define in aurora-morse"
```

---

### Task 3: GitHub Actions CI workflow

**Files:**
- Create: `.github/workflows/ci.yml`

**Interfaces:**
- Consumes: `aurora-morse/tests/Makefile` (test job), root `make libdaisy` + `make build PROJECT=…` (build job)
- Produces: `firmware` artifact containing all `.bin` files; GitHub Release on `v*` tags

- [ ] **Step 1: Verify workflow file does not exist (expected error)**

```bash
ls .github/workflows/ci.yml 2>&1
```
Expected: `ls: cannot access '.github/workflows/ci.yml': No such file or directory`

- [ ] **Step 2: Create directory and write workflow file**

```bash
mkdir -p .github/workflows
```

Write `.github/workflows/ci.yml` with this exact content:

```yaml
name: CI

on:
  push:
    branches: ["**"]
    tags: ["v*"]
  pull_request:

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Build and run host tests
        run: make -C aurora-morse/tests

  build:
    needs: test
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
        with:
          submodules: recursive
      - name: Install ARM toolchain
        run: |
          sudo apt-get update -y && sudo apt-get install -y gcc-arm-none-eabi
          echo "GCC_PATH=$(dirname $(which arm-none-eabi-gcc))" >> "$GITHUB_ENV"
      - name: Derive version
        id: version
        run: |
          if [[ "${GITHUB_REF}" == refs/tags/v* ]]; then
            echo "version=${GITHUB_REF_NAME#v}" >> "$GITHUB_OUTPUT"
          else
            echo "version=dev" >> "$GITHUB_OUTPUT"
          fi
      - name: Build libDaisy
        run: make libdaisy
      - name: Discover and build projects
        run: |
          PROJECTS=$(find . -maxdepth 1 -mindepth 1 -type d \
            | while read dir; do [ -f "$dir/Makefile" ] && echo "${dir#./}"; done \
            | grep -v -E '^(lib|docs|\.)')
          FAILED=0
          for PROJECT in $PROJECTS; do
            make build PROJECT="$PROJECT" \
              FIRMWARE_VERSION="${{ steps.version.outputs.version }}" \
              || { echo "BUILD FAILED: $PROJECT"; FAILED=1; }
          done
          [ $FAILED -eq 0 ]
      - name: Collect artifacts
        run: |
          mkdir -p dist
          find . -path '*/build/*.bin' -exec cp {} dist/ \;
      - uses: actions/upload-artifact@v4
        with:
          name: firmware
          path: dist/*.bin

  release:
    if: startsWith(github.ref, 'refs/tags/v')
    needs: build
    runs-on: ubuntu-latest
    permissions:
      contents: write
    steps:
      - uses: actions/download-artifact@v4
        with:
          name: firmware
          path: dist
      - name: Create GitHub Release
        env:
          GH_TOKEN: ${{ github.token }}
          TAG_NAME: ${{ github.ref_name }}
        run: |
          gh release create "$TAG_NAME" \
            --repo "${{ github.repository }}" \
            --generate-notes \
            dist/*.bin
```

- [ ] **Step 3: Validate YAML is well-formed**

```bash
python3 -c "import yaml; yaml.safe_load(open('.github/workflows/ci.yml')); print('YAML valid')"
```
Expected: `YAML valid`

- [ ] **Step 4: Verify test job references aurora-morse, not hello-aurora**

```bash
grep "aurora-morse/tests" .github/workflows/ci.yml
```
Expected:
```
        run: make -C aurora-morse/tests
```

- [ ] **Step 5: Confirm no hello-aurora references remain**

```bash
grep -c "hello-aurora" .github/workflows/ci.yml
```
Expected: `0`

- [ ] **Step 6: Commit**

```bash
git add .github/workflows/ci.yml
git commit -m "feat: add GitHub Actions CI workflow with test, build, and release jobs"
```

---

### Task 4: Update run-aurora-morse skill — fix stale binary path and DaisySP docs

**Files:**
- Modify: `.claude/skills/run-aurora-morse/SKILL.md`

**Interfaces:**
- Documentation only — no code interfaces

- [ ] **Step 1: Verify stale content exists (expected matches)**

```bash
grep -n "does not build DaisySP\|<PROJECT>/build/<PROJECT>\.bin\|make -C lib/Aurora-SDK/libs/DaisySP" .claude/skills/run-aurora-morse/SKILL.md
```
Expected: lines matching all three patterns

- [ ] **Step 2: Rewrite .claude/skills/run-aurora-morse/SKILL.md**

Replace the full file with:

```markdown
---
name: run-aurora-morse
description: Build and flash Aurora eurorack firmware. Use when asked to build, compile, flash, or load firmware onto the Aurora USB drive.
---

This project builds ARM Cortex-M7 firmware for the Qu-Bit Aurora eurorack module (Daisy/STM32H750 platform). "Running" means compiling a project subdirectory and copying the resulting `.bin` to a USB drive that the Aurora bootloader reads on next power-cycle.

The toolchain path is defined in `config.mk` (`GCC_PATH`). The default is `~/.local/share/gcc-arm-none-eabi/gcc-arm-none-eabi-10-2020-q4-major/bin` but this will vary by machine — check `config.mk` for the current value rather than assuming.

## Prerequisites

ARM GCC toolchain must be present at the path set in `config.mk` (`GCC_PATH`). Read the current value, then verify the binary exists:

```bash
grep GCC_PATH config.mk
ls <GCC_PATH>/arm-none-eabi-gcc
```

The two SDK libraries (libDaisy and DaisySP) must be built before the first project build, and after any SDK update. Check whether they exist:

```bash
ls lib/Aurora-SDK/libs/libDaisy/build/libdaisy.a
ls lib/Aurora-SDK/libs/DaisySP/build/libdaisysp.a
```

If either is missing, build them (one-time, takes ~2 minutes):

```bash
make libdaisy
```

## Build

```bash
make build PROJECT=aurora-morse
```

The output binary is `<PROJECT>/build/<PROJECT>-<FIRMWARE_VERSION>.bin`. On untagged commits `FIRMWARE_VERSION` is `dev`, so local builds produce `aurora-morse/build/aurora-morse-dev.bin`. On a commit tagged `v1.0.0`, the binary would be `aurora-morse-1.0.0.bin`.

## Flash

### Step 1 — Find the mount point

The Aurora USB drive auto-mounts when inserted. Find it:

```bash
lsblk -o NAME,MOUNTPOINT,LABEL,SIZE | grep -v loop
```

If not mounted, identify the device from `lsblk` output (look for a ~1 GB FAT volume) and mount it:

```bash
udisksctl mount -b /dev/<DEVICE>
```

The resulting mount point (shown in the `udisksctl` output) will be something like `/media/<USER>/<LABEL>` — use that path as `<MOUNT>` in the steps below. Do not assume a fixed label or username.

### Step 2 — Check for existing firmware (REQUIRED before flashing)

The Aurora bootloader flashes only the **first** `.bin` file it finds in the root of the USB drive. If multiple `.bin` files are present, which one gets flashed depends on filesystem ordering — not which was copied most recently.

Before copying, check what's already there:

```bash
ls <MOUNT>/*.bin 2>/dev/null
```

**If existing `.bin` files are found, stop and ask the user:**
- Abort the flash (user will manually remove old firmware first), or
- Delete the conflicting file(s) and proceed

Do not proceed with two `.bin` files on the drive without explicit instruction.

### Step 3 — Flash

```bash
make flash PROJECT=<PROJECT> MOUNT=<MOUNT>
```

This copies `<PROJECT>/build/<PROJECT>-<FIRMWARE_VERSION>.bin` to the USB root and calls `sync`. The version is resolved automatically from the current git state.

### Step 4 — Eject

Find the device node for the mount point (the `NAME` column from `lsblk`), then unmount the partition and power off the device:

```bash
udisksctl unmount -b /dev/<PARTITION>
udisksctl power-off -b /dev/<DEVICE>
```

For example, if `lsblk` showed `sdb1` mounted at `<MOUNT>`, the device is `sdb` and the partition is `sdb1`. Always eject before removing the drive — skipping this risks the bootloader not seeing the file if writes weren't flushed.

## Boot log (troubleshooting)

After a boot cycle, the Aurora writes to `<MOUNT>/daisy_boot_log.txt` (where `<MOUNT>` is the USB mount point). Each successful flash appends a numbered line:

```
1. Successfully flashed file "aurora-morse-dev.bin" to address 0x90040000
```

If the line for your `.bin` doesn't appear after power-cycling, the bootloader did not see the file. Common causes:
- Drive was not ejected cleanly before power-cycling (`sync` may not have flushed)
- The `.bin` was placed in a subdirectory instead of the root
- Multiple `.bin` files on the drive; check which one the log shows

`Aurora_Version.txt` on the drive is written by official Aurora firmware; it will be empty or absent when running custom firmware.

## Gotchas

- **The USB label and mount path vary.** Do not assume a fixed label (e.g. `AURORA`) or username in the mount path. Always use `lsblk` to find the current mount point and treat it as `<MOUNT>`.
- **Trash counts.** Files in `.Trash-1000/` on the USB are not in the root and do not affect flashing, but they do consume space on the 953 MB drive.
- **`BOOT_SRAM` app type.** Projects use `APP_TYPE = BOOT_SRAM`, meaning firmware runs from SRAM after the bootloader copies it. The linker script is `STM32H750IB_sram.lds`. Do not use the QSPI flash linker script for these projects.
```

- [ ] **Step 3: Verify stale content is gone**

```bash
grep -c "does not build DaisySP" .claude/skills/run-aurora-morse/SKILL.md
```
Expected: `0`

```bash
grep -c "make -C lib/Aurora-SDK/libs/DaisySP" .claude/skills/run-aurora-morse/SKILL.md
```
Expected: `0`

- [ ] **Step 4: Verify updated binary path description is present**

```bash
grep "FIRMWARE_VERSION" .claude/skills/run-aurora-morse/SKILL.md
```
Expected: multiple lines referencing `<FIRMWARE_VERSION>` in the binary path and build output descriptions

- [ ] **Step 5: Run host tests to confirm nothing regressed**

```bash
make -C aurora-morse/tests
```
Expected: 21 tests, 0 failures across test_envelope, test_clock, test_pattern

- [ ] **Step 6: Commit**

```bash
git add .claude/skills/run-aurora-morse/SKILL.md
git commit -m "docs(skill): update run-aurora-morse for versioned binary names and unified libdaisy target"
```

---

## Final Verification

After all tasks complete, confirm the branch has four feature commits on top of the spec doc:

```bash
git log --oneline -5
```

Expected (most recent first):
```
<sha> docs(skill): update run-aurora-morse for versioned binary names and unified libdaisy target
<sha> feat: add GitHub Actions CI workflow with test, build, and release jobs
<sha> feat: expose FIRMWARE_VERSION as C preprocessor define in aurora-morse
<sha> feat: add FIRMWARE_VERSION and versioned build/flash/libdaisy targets
<sha> docs: add CI and versioned builds design spec
```
