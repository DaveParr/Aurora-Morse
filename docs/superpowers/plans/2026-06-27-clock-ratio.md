# Clock Ratio Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a `ClockRatio` component that multiplies or divides the incoming clock by powers of two (/8 → ×8), selected via SHIFT+FREEZE and shown via the FREEZE LED colour.

**Architecture:** A new `ClockRatio` struct sits between `Clock` and `PatternPlayer`. Division counts external ticks and passes every Nth. Multiplication uses the measured period to fire synthetic ticks between external ticks. `main.cpp` drives the pattern player from `ratio.hasTicked()` and sizes envelopes from `ratio.effectivePeriodSamples()`.

**Tech Stack:** C++14, doctest 2.5.0, Daisy/Aurora SDK, Make

## Global Constraints

- C++14 (`-std=c++14`) — no C++17 features
- Header-only implementation in `aurora-morse/` (no separate `.cpp` source files)
- Tests live in `aurora-morse/tests/`, compiled and run with `make -C aurora-morse/tests`
- One test binary per test file, using doctest `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN`
- No dynamic allocation in `ClockRatio` (no `std::vector`, no `new`)
- `Rgb` struct and `hsvToRgb` are available from `#include "colour.h"`
- Aurora hardware constants: `SW_SHIFT`, `SW_FREEZE`, `LED_FREEZE`, `GATE_FREEZE`

---

## File Map

| Action | Path | Responsibility |
|--------|------|----------------|
| Create | `aurora-morse/clock_ratio.h` | `ClockRatio` struct — division, multiplication, ratio stepping |
| Create | `aurora-morse/tests/test_clock_ratio.cpp` | doctest unit tests for `ClockRatio` |
| Modify | `aurora-morse/tests/Makefile` | Add `test_clock_ratio` to `TESTS` |
| Modify | `aurora-morse/main.cpp` | Wire `ClockRatio`, SHIFT+FREEZE control, FREEZE LED colour |

---

## Task 1: `ClockRatio` struct with tests

**Files:**
- Create: `aurora-morse/clock_ratio.h`
- Create: `aurora-morse/tests/test_clock_ratio.cpp`
- Modify: `aurora-morse/tests/Makefile`

**Interfaces:**
- Produces:
  - `ClockRatio::ClockRatio()` — default-constructs at ratio index 3 (×1)
  - `void ClockRatio::setRatioIndex(int index)` — sets ratio 0–6, resets division counter
  - `void ClockRatio::stepRatio()` — increments index, wraps at 7
  - `int ClockRatio::ratioIndex() const`
  - `void ClockRatio::update(bool externalTicked, size_t periodSamples, size_t blockSize)`
  - `bool ClockRatio::hasTicked() const`
  - `size_t ClockRatio::effectivePeriodSamples() const`
  - `static constexpr int ClockRatio::kNumRatios = 7`

- [ ] **Step 1: Write failing tests**

Create `aurora-morse/tests/test_clock_ratio.cpp`:

```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "clock_ratio.h"

// ── Unity ────────────────────────────────────────────────────────────────────

TEST_CASE("unity: default ratio index is 3") {
    ClockRatio r;
    CHECK(r.ratioIndex() == 3);
}

TEST_CASE("unity: passes every external tick") {
    ClockRatio r;
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("unity: effectivePeriodSamples equals external period") {
    ClockRatio r;
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 480);
}

TEST_CASE("effectivePeriodSamples is zero when no period measured") {
    ClockRatio r;
    r.update(true, 0, 96);
    CHECK(r.effectivePeriodSamples() == 0);
}

// ── Division ─────────────────────────────────────────────────────────────────

TEST_CASE("divide by 2: first tick suppressed, second fires") {
    ClockRatio r;
    r.setRatioIndex(2); // /2
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("divide by 2: effectivePeriodSamples doubles") {
    ClockRatio r;
    r.setRatioIndex(2); // /2
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 960);
}

TEST_CASE("divide by 4: fires on every 4th external tick") {
    ClockRatio r;
    r.setRatioIndex(1); // /4
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("divide by 8: fires on every 8th external tick") {
    ClockRatio r;
    r.setRatioIndex(0); // /8
    for (int i = 0; i < 7; i++) {
        r.update(true, 480, 96);
        CHECK(r.hasTicked() == false);
    }
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("division counter resets on ratio change") {
    ClockRatio r;
    r.setRatioIndex(1); // /4
    r.update(true, 480, 96); // external tick 1
    r.update(true, 480, 96); // external tick 2
    r.setRatioIndex(2);      // switch to /2 — counter resets
    r.update(true, 480, 96); // tick 1 of /2, suppressed
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96); // tick 2 of /2, fires
    CHECK(r.hasTicked() == true);
}

// ── Multiplication ────────────────────────────────────────────────────────────

TEST_CASE("multiply by 2: external tick fires immediately") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("multiply by 2: synthetic tick fires at half-period") {
    // period=480, block=96, interval=240
    // After external tick: samplesSince=0
    // block 1: samplesSince=96,  96/240=0 — no fire
    // block 2: samplesSince=192, 192/240=0 — no fire
    // block 3: samplesSince=288, 288/240=1 — fire
    // block 4: samplesSince=384, 384/240=1 — already fired, no fire
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true,  480, 96); // external tick
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96); // samplesSince=96
    CHECK(r.hasTicked() == false);
    r.update(false, 480, 96); // samplesSince=192
    CHECK(r.hasTicked() == false);
    r.update(false, 480, 96); // samplesSince=288 → synthetic tick
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96); // samplesSince=384 — already fired
    CHECK(r.hasTicked() == false);
}

TEST_CASE("multiply by 2: effectivePeriodSamples is halved") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 240);
}

TEST_CASE("multiply by 4: three synthetic ticks between external ticks") {
    // period=480, block=96, interval=480/4=120
    // block 1: samplesSince=96,  96/120=0 — no fire
    // block 2: samplesSince=192, 192/120=1 — fire (1st synthetic)
    // block 3: samplesSince=288, 288/120=2 — fire (2nd synthetic)
    // block 4: samplesSince=384, 384/120=3 — fire (3rd synthetic)
    // block 5: samplesSince=480 → external tick resets
    ClockRatio r;
    r.setRatioIndex(5); // ×4
    r.update(true,  480, 96);
    CHECK(r.hasTicked() == true);  // external
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == false); // 96 samples
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 192 → 1st synthetic
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 288 → 2nd synthetic
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 384 → 3rd synthetic
}

TEST_CASE("multiply by 2: no synthetic ticks until period is known") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true,  0, 96); // period=0 — no period yet
    CHECK(r.hasTicked() == true);  // external tick still fires
    r.update(false, 0, 96);
    CHECK(r.hasTicked() == false);
    r.update(false, 0, 96);
    CHECK(r.hasTicked() == false);
}

// ── stepRatio ────────────────────────────────────────────────────────────────

TEST_CASE("stepRatio wraps at 7") {
    ClockRatio r;
    r.setRatioIndex(6);
    r.stepRatio();
    CHECK(r.ratioIndex() == 0);
}
```

- [ ] **Step 2: Add `test_clock_ratio` to Makefile**

In `aurora-morse/tests/Makefile`, change line 4:

```makefile
TESTS = test_envelope test_clock test_pattern test_clock_ratio
```

- [ ] **Step 3: Run tests to confirm they fail**

```bash
make -C aurora-morse/tests
```

Expected: compile error — `clock_ratio.h` not found.

- [ ] **Step 4: Implement `ClockRatio` in `clock_ratio.h`**

Create `aurora-morse/clock_ratio.h`:

```cpp
#pragma once
#include <cstddef>

struct ClockRatio {
    static constexpr int kNumRatios = 7;

    ClockRatio()
        : ratioIndex_(3), period_(0), externalCount_(0),
          syntheticsFired_(0), samplesSinceExternal_(0), ticked_(false) {}

    void setRatioIndex(int index) {
        if (index == ratioIndex_) return;
        ratioIndex_ = index;
        externalCount_  = 0;
        syntheticsFired_ = 0;
    }

    int ratioIndex() const { return ratioIndex_; }

    void stepRatio() { setRatioIndex((ratioIndex_ + 1) % kNumRatios); }

    void update(bool externalTicked, size_t periodSamples, size_t blockSize) {
        ticked_ = false;
        period_ = periodSamples;
        samplesSinceExternal_ += blockSize;

        if (externalTicked) {
            samplesSinceExternal_ = 0;
            syntheticsFired_      = 0;

            if (ratioIndex_ < 3) {
                externalCount_++;
                if (externalCount_ >= factorOf(ratioIndex_)) {
                    externalCount_ = 0;
                    ticked_ = true;
                }
            } else {
                externalCount_ = 0;
                ticked_ = true;
            }
        }

        if (ratioIndex_ > 3 && period_ > 0) {
            int    mul      = factorOf(ratioIndex_);
            size_t interval = period_ / (size_t)mul;
            if (interval > 0) {
                size_t expected = samplesSinceExternal_ / interval;
                if (expected > (size_t)(mul - 1))
                    expected = (size_t)(mul - 1);
                if (syntheticsFired_ < expected) {
                    syntheticsFired_++;
                    ticked_ = true;
                }
            }
        }
    }

    bool hasTicked() const { return ticked_; }

    size_t effectivePeriodSamples() const {
        if (period_ == 0) return 0;
        int f = factorOf(ratioIndex_);
        if (ratioIndex_ < 3) return period_ * (size_t)f;
        if (ratioIndex_ > 3) return period_ / (size_t)f;
        return period_;
    }

private:
    static constexpr int factorOf(int index) {
        return (index == 0) ? 8 :
               (index == 1) ? 4 :
               (index == 2) ? 2 :
               (index == 3) ? 1 :
               (index == 4) ? 2 :
               (index == 5) ? 4 : 8;
    }

    int    ratioIndex_;
    size_t period_;
    int    externalCount_;
    size_t syntheticsFired_;
    size_t samplesSinceExternal_;
    bool   ticked_;
};
```

- [ ] **Step 5: Run tests to confirm they pass**

```bash
make -C aurora-morse/tests
```

Expected output:
```
--- test_envelope ---
[doctest] Status: SUCCESS!
--- test_clock ---
[doctest] Status: SUCCESS!
--- test_pattern ---
[doctest] Status: SUCCESS!
--- test_clock_ratio ---
[doctest] Status: SUCCESS!
```

- [ ] **Step 6: Commit**

```bash
git add aurora-morse/clock_ratio.h aurora-morse/tests/test_clock_ratio.cpp aurora-morse/tests/Makefile
git commit -m "feat: add ClockRatio struct with division and multiplication logic"
```

---

## Task 2: Wire `ClockRatio` into `main.cpp`

**Files:**
- Modify: `aurora-morse/main.cpp`

**Interfaces:**
- Consumes from Task 1:
  - `ClockRatio` (all members)
  - `ClockRatio::kNumRatios` (7)
  - `ratio.stepRatio()`
  - `ratio.update(bool, size_t, size_t)`
  - `ratio.hasTicked()`
  - `ratio.effectivePeriodSamples()`
  - `ratio.ratioIndex()`
- Aurora hardware: `hw.GetButton(SW_SHIFT).Pressed()`, `hw.GetButton(SW_FREEZE).RisingEdge()`, `hw.SetLed(LED_FREEZE, r, g, b)`
- `Rgb` struct from `colour.h` (already included)

- [ ] **Step 1: Add include and globals**

At the top of `aurora-morse/main.cpp`, after the existing includes, add:

```cpp
#include "clock_ratio.h"
```

After the existing `Clock clk;` line, add:

```cpp
ClockRatio    ratio;
```

After the `kHysteresis` constant (around line 26), add the ratio colour lookup table:

```cpp
static const Rgb kRatioColours[ClockRatio::kNumRatios] = {
    {0.3f, 0.0f, 1.0f},  // /8: deep violet
    {0.0f, 0.2f, 1.0f},  // /4: blue
    {0.4f, 0.8f, 1.0f},  // /2: light blue
    {1.0f, 1.0f, 1.0f},  // x1: white
    {1.0f, 1.0f, 0.0f},  // x2: yellow
    {1.0f, 0.4f, 0.0f},  // x4: orange
    {1.0f, 0.0f, 0.0f},  // x8: red
};
```

- [ ] **Step 2: Update `AudioCallback`**

Replace the entire `AudioCallback` function body with:

```cpp
void AudioCallback(AudioHandle::InputBuffer in,
                   AudioHandle::OutputBuffer out,
                   size_t size)
{
    hw.ProcessAllControls();

    if (hw.GetButton(SW_SHIFT).Pressed() && hw.GetButton(SW_FREEZE).RisingEdge())
        ratio.stepRatio();

    clk.tick(hw.GetGateTrig(GATE_FREEZE), size);
    ratio.update(clk.hasTicked(), clk.periodSamples(), size);

    if (reset_flash_blocks > 0) reset_flash_blocks--;
    if (clock_flash_blocks > 0) clock_flash_blocks--;

    bool reset_trig = hw.GetGateTrig(GATE_REVERSE) || hw.GetButton(SW_REVERSE).RisingEdge();
    if (reset_trig) {
        player.reset();
        reset_flash_blocks = 100;
        if (ratio.effectivePeriodSamples() > 0) {
            size_t dur = (size_t)player.currentStepLength() * ratio.effectivePeriodSamples();
            envelope.attack(dur);
        }
    }

    if (ratio.hasTicked()) {
        clock_flash_blocks = 20;
        player.onTick();
        if (player.didAdvance() && ratio.effectivePeriodSamples() > 0) {
            size_t dur = (size_t)player.currentStepLength() * ratio.effectivePeriodSamples();
            envelope.attack(dur);
        }
    }

    float mix = hw.GetKnobValue(KNOB_MIX);

    for (size_t i = 0; i < size; i++) {
        float amp = envelope.process() * mix;
        out[0][i] = in[0][i] * amp;
        out[1][i] = in[1][i] * amp;
    }
}
```

- [ ] **Step 3: Update LED section in `while(1)`**

Replace:

```cpp
if (reset_flash_blocks > 0) hw.SetLed(LED_REVERSE, 1.f, 1.f, 1.f);
if (clock_flash_blocks > 0) hw.SetLed(LED_FREEZE,  1.f, 1.f, 1.f);
```

With:

```cpp
if (reset_flash_blocks > 0) hw.SetLed(LED_REVERSE, 1.f, 1.f, 1.f);
if (hw.GetButton(SW_SHIFT).Pressed()) {
    Rgb c = kRatioColours[ratio.ratioIndex()];
    hw.SetLed(LED_FREEZE, c.r, c.g, c.b);
} else if (clock_flash_blocks > 0) {
    hw.SetLed(LED_FREEZE, 1.f, 1.f, 1.f);
}
```

- [ ] **Step 4: Build firmware**

```bash
make -C aurora-morse
```

Expected: build succeeds, produces `aurora-morse/build/aurora-morse.bin` with no errors or warnings.

- [ ] **Step 5: Run tests one final time**

```bash
make -C aurora-morse/tests
```

Expected: all test suites pass (`test_envelope`, `test_clock`, `test_pattern`, `test_clock_ratio`).

- [ ] **Step 6: Commit**

```bash
git add aurora-morse/main.cpp aurora-morse/clock_ratio.h
git commit -m "feat: wire ClockRatio into main, add SHIFT+FREEZE ratio control and FREEZE LED colour"
```
