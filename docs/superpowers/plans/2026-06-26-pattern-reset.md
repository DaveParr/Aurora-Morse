# Pattern Reset Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a `PatternPlayer::reset()` method and wire it to the `SW_REVERSE` button and `GATE_REVERSE` gate input so either immediately restarts the pattern from step 0 and fires the envelope.

**Architecture:** `PatternPlayer` gains a `reset()` method that zeroes internal state and sets `didAdvance_` so the caller can fire the envelope using the existing path. `AudioCallback` in `main.cpp` polls both inputs each block and calls `reset()` + `envelope.attack()` when triggered.

**Tech Stack:** C++14, doctest (header-only, vendored at `aurora-morse/tests/doctest.h`), ARM GCC cross-compiler for firmware.

## Global Constraints

- C++14 standard (`-std=c++14`)
- Tests compile with `g++ -std=c++14 -Wall -I.. -DHOST_TESTS` from `aurora-morse/tests/`
- No heap allocation in the audio path
- No new files — all changes go into existing files

---

### Task 1: Add `PatternPlayer::reset()` with tests

**Files:**
- Modify: `aurora-morse/tests/test_pattern.cpp:3` — remove stale `#include "config.h"`
- Modify: `aurora-morse/tests/test_pattern.cpp` — append three new test cases
- Modify: `aurora-morse/pattern.h` — add `reset()` method to `PatternPlayer`

**Interfaces:**
- Produces: `void PatternPlayer::reset()` — sets `currentStep_` to 0, `tickCount_` to 0, `didAdvance_` to true, `didEverTick_` to true, and applies any pending pattern immediately

- [ ] **Step 1: Remove stale include**

In `aurora-morse/tests/test_pattern.cpp`, delete line 3:
```cpp
#include "config.h"
```
The file should begin:
```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "pattern.h"
```

- [ ] **Step 2: Verify tests compile and pass without config.h**

```bash
cd aurora-morse/tests && g++ -std=c++14 -Wall -I.. -DHOST_TESTS -o test_pattern test_pattern.cpp && ./test_pattern
```
Expected: all 6 existing test cases pass.

- [ ] **Step 3: Write three failing tests for reset()**

Append to `aurora-morse/tests/test_pattern.cpp`:

```cpp
TEST_CASE("reset returns to step 0 with didAdvance true mid-pattern") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();  // step 0 starts
    pp.onTick();
    pp.onTick();
    pp.onTick();  // step 1 starts
    CHECK(pp.currentStep() == 1);
    pp.reset();
    CHECK(pp.currentStep() == 0);
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("after reset tick count restarts so step advances after full step length") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();  // step 0 starts
    pp.onTick();
    pp.onTick();
    pp.onTick();  // step 1 starts
    pp.reset();
    CHECK(pp.currentStep() == 0);
    pp.onTick();  // tick 1 of step 0
    CHECK(pp.currentStep() == 0);
    CHECK(pp.didAdvance() == false);
    pp.onTick();  // tick 2 of step 0
    CHECK(pp.currentStep() == 0);
    pp.onTick();  // tick 3 → advance to step 1
    CHECK(pp.currentStep() == 1);
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("reset applies pending pattern immediately") {
    PatternPlayer pp;
    Pattern patA = makePattern({3, 3});
    Pattern patB = makePattern({2, 2});
    pp.setPattern(&patA);
    pp.onTick();          // step 0 of patA starts
    pp.setPattern(&patB); // pending
    pp.reset();
    CHECK(pp.currentStep() == 0);
    CHECK(pp.currentStepLength() == 2);  // patB step 0
    CHECK(pp.didAdvance() == true);
}
```

- [ ] **Step 4: Run tests to confirm they fail**

```bash
cd aurora-morse/tests && g++ -std=c++14 -Wall -I.. -DHOST_TESTS -o test_pattern test_pattern.cpp && ./test_pattern
```
Expected: 3 new test cases FAIL with "no member named 'reset'" or similar.

- [ ] **Step 5: Implement `PatternPlayer::reset()`**

In `aurora-morse/pattern.h`, add the following public method to `PatternPlayer` after `setPattern()`:

```cpp
void reset() {
    if (pendingPattern_) {
        pattern_        = pendingPattern_;
        pendingPattern_ = nullptr;
    }
    currentStep_ = 0;
    tickCount_   = 0;
    didAdvance_  = true;
    didEverTick_ = true;
}
```

- [ ] **Step 6: Run tests to confirm all pass**

```bash
cd aurora-morse/tests && g++ -std=c++14 -Wall -I.. -DHOST_TESTS -o test_pattern test_pattern.cpp && ./test_pattern
```
Expected: all 9 test cases pass, 0 failures.

- [ ] **Step 7: Commit**

```bash
git add aurora-morse/pattern.h aurora-morse/tests/test_pattern.cpp
git commit -m "feat: add PatternPlayer::reset() — instant return to step 0"
```

---

### Task 2: Wire reset trigger in `AudioCallback`

**Files:**
- Modify: `aurora-morse/main.cpp:33-51` — add reset trigger detection block before the `clk.hasTicked()` block

**Interfaces:**
- Consumes: `void PatternPlayer::reset()` from Task 1
- Consumes: `hw.GetGateTrig(GATE_REVERSE)` — returns `bool`, true on rising edge of the REVERSE gate input
- Consumes: `hw.GetButton(SW_REVERSE).RisingEdge()` — returns `bool`, true on the audio-rate tick when the REVERSE button is first pressed
- Consumes: `clk.periodSamples()` — returns `size_t`, 0 if fewer than 2 clock ticks have been seen
- Consumes: `player.currentStepLength()` — returns `int`, the step length of the current (now step 0) step
- Consumes: `envelope.attack(size_t)` — starts envelope with given duration in samples

- [ ] **Step 1: Add reset block to AudioCallback**

In `aurora-morse/main.cpp`, insert the following block **after** `clk.tick(...)` and **before** the `if (clk.hasTicked())` block:

```cpp
bool reset_trig = hw.GetGateTrig(GATE_REVERSE) || hw.GetButton(SW_REVERSE).RisingEdge();
if (reset_trig) {
    player.reset();
    if (clk.periodSamples() > 0) {
        size_t dur = (size_t)player.currentStepLength() * clk.periodSamples();
        envelope.attack(dur);
    }
}
```

The full `AudioCallback` should now read:

```cpp
void AudioCallback(AudioHandle::InputBuffer in,
                   AudioHandle::OutputBuffer out,
                   size_t size)
{
    hw.ProcessAllControls();

    clk.tick(hw.GetGateTrig(GATE_FREEZE), size);

    bool reset_trig = hw.GetGateTrig(GATE_REVERSE) || hw.GetButton(SW_REVERSE).RisingEdge();
    if (reset_trig) {
        player.reset();
        if (clk.periodSamples() > 0) {
            size_t dur = (size_t)player.currentStepLength() * clk.periodSamples();
            envelope.attack(dur);
        }
    }

    if (clk.hasTicked()) {
        player.onTick();
        if (player.didAdvance() && clk.periodSamples() > 0) {
            size_t dur = (size_t)player.currentStepLength() * clk.periodSamples();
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

- [ ] **Step 2: Build firmware**

```bash
cd aurora-morse && make
```
Expected: build succeeds, `build/aurora-morse.bin` updated, no warnings or errors.

- [ ] **Step 3: Commit**

```bash
git add aurora-morse/main.cpp
git commit -m "feat: wire SW_REVERSE / GATE_REVERSE to pattern reset"
```
