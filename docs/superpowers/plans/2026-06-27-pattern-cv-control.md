# Pattern CV Control Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Move pattern selection from `KNOB_WARP` to `KNOB_TIME` + `CV_TIME` with hysteresis to prevent boundary jitter.

**Architecture:** Extract the pure hysteresis selection logic into a free function in `pattern.h` so it can be unit-tested without hardware. Wire that function into the `main.cpp` main loop, replacing the existing `KNOB_WARP` read.

**Tech Stack:** C++14, Daisy/Aurora SDK, doctest for unit tests.

## Global Constraints

- C++14 (`-std=c++14`)
- No changes to `PatternPlayer` class internals or its public API
- No changes to `AudioCallback` — all new logic lives in the main loop
- `kHysteresis = 0.05f` — do not change this value without updating tests

---

### Task 1: Add and test `selectPatternIndex`

**Files:**
- Modify: `aurora-morse/pattern.h`
- Modify: `aurora-morse/tests/test_pattern.cpp`

**Interfaces:**
- Produces: `int selectPatternIndex(float position, int current, int count, float hysteresis)`
  - `position`: clamped 0–1 combined knob+CV value
  - `current`: currently selected pattern index
  - `count`: total number of patterns
  - `hysteresis`: dead-band half-width (use `0.05f`)
  - Returns: new pattern index (0 to count-1)

- [ ] **Step 1: Write the failing tests**

Append to `aurora-morse/tests/test_pattern.cpp` (after the existing reset tests):

```cpp
TEST_CASE("selectPatternIndex: basic mapping outside current band") {
    // far from current — snaps to nominal
    CHECK(selectPatternIndex(0.1f, 1, 3, 0.05f) == 0);
    CHECK(selectPatternIndex(0.5f, 0, 3, 0.05f) == 1);
    CHECK(selectPatternIndex(0.9f, 1, 3, 0.05f) == 2);
}

TEST_CASE("selectPatternIndex: stays on current within hysteresis band") {
    // 0.34 is just past the 0.333 nominal threshold but within band [−0.05, 0.38)
    CHECK(selectPatternIndex(0.34f, 0, 3, 0.05f) == 0);
    // 0.30 is just below the 0.333 nominal threshold but within band [0.28, 0.72)
    CHECK(selectPatternIndex(0.30f, 1, 3, 0.05f) == 1);
}

TEST_CASE("selectPatternIndex: switches when clearly past threshold + hysteresis") {
    // 0.40 is past 0.333 + 0.05 = 0.383, leaves band [-0.05, 0.38)
    CHECK(selectPatternIndex(0.40f, 0, 3, 0.05f) == 1);
    // 0.25 is below 0.333 - 0.05 = 0.283, leaves band [0.28, 0.72)
    CHECK(selectPatternIndex(0.25f, 1, 3, 0.05f) == 0);
}

TEST_CASE("selectPatternIndex: edge cases") {
    CHECK(selectPatternIndex(0.0f, 0, 3, 0.05f) == 0);   // floor
    CHECK(selectPatternIndex(1.0f, 2, 3, 0.05f) == 2);   // ceiling
    // position=1.0, current=0: outside band, nominal = clamp(3,0,2) = 2
    CHECK(selectPatternIndex(1.0f, 0, 3, 0.05f) == 2);
}
```

- [ ] **Step 2: Run tests to verify they fail**

```bash
cd aurora-morse/tests && make test_pattern && ./test_pattern
```

Expected: compile error — `selectPatternIndex` not defined.

- [ ] **Step 3: Add `selectPatternIndex` to `pattern.h`**

Add this free function after the closing `};` of `PatternPlayer` in `aurora-morse/pattern.h`:

```cpp
inline int selectPatternIndex(float position, int current, int count, float hysteresis) {
    float low  = (float)current / count - hysteresis;
    float high = (float)(current + 1) / count + hysteresis;
    if (position >= low && position < high)
        return current;
    int nominal = (int)(position * count);
    if (nominal >= count) nominal = count - 1;
    if (nominal < 0)      nominal = 0;
    return nominal;
}
```

- [ ] **Step 4: Run tests to verify they pass**

```bash
cd aurora-morse/tests && make test_pattern && ./test_pattern
```

Expected: all test cases pass, including the 4 new ones.

- [ ] **Step 5: Commit**

```bash
git add aurora-morse/pattern.h aurora-morse/tests/test_pattern.cpp
git commit -m "feat: add selectPatternIndex with hysteresis to pattern.h"
```

---

### Task 2: Wire KNOB_TIME + CV_TIME in main.cpp

**Files:**
- Modify: `aurora-morse/main.cpp`

**Interfaces:**
- Consumes: `selectPatternIndex(float, int, int, float)` from `aurora-morse/pattern.h` (Task 1)

- [ ] **Step 1: Add the hysteresis constant**

In `aurora-morse/main.cpp`, add this line after the `static constexpr int NUM_PATTERNS = 3;` line:

```cpp
static constexpr float kHysteresis = 0.05f;
```

- [ ] **Step 2: Replace the WARP selection block**

In `aurora-morse/main.cpp`, find the main loop pattern selection block:

```cpp
        int new_index = (int)(hw.GetKnobValue(KNOB_WARP) * (float)NUM_PATTERNS);
        if (new_index >= NUM_PATTERNS) new_index = NUM_PATTERNS - 1;
```

Replace it with:

```cpp
        float position = std::clamp(
            hw.GetKnobValue(KNOB_TIME) + hw.GetCvValue(CV_TIME),
            0.0f, 1.0f);
        int new_index = selectPatternIndex(position, current_pattern_index, NUM_PATTERNS, kHysteresis);
```

- [ ] **Step 3: Build the firmware**

```bash
cd aurora-morse && make
```

Expected: build succeeds, `build/aurora-morse.bin` updated. No warnings on the changed lines.

- [ ] **Step 4: Run all unit tests**

```bash
cd aurora-morse/tests && make
```

Expected: all tests pass (test_pattern, test_clock, test_envelope).

- [ ] **Step 5: Commit**

```bash
git add aurora-morse/main.cpp
git commit -m "feat: move pattern selection to KNOB_TIME + CV_TIME with hysteresis"
```

- [ ] **Step 6: Flash and verify on hardware**

Use the `/run-aurora-morse` skill to flash the firmware, then:

- Turn `KNOB_TIME` through full range with no CV patched: LED colour/position steps cleanly through 3 patterns.
- Hold `KNOB_TIME` near the 1/3 position boundary: no rapid flickering between patterns.
- Patch a slow LFO into `CV_TIME` with `KNOB_TIME` at centre: patterns cycle with the LFO.
- Patch a slow LFO into `CV_TIME` with `KNOB_TIME` at 0: patterns only reach upward (negative CV clamped, stays on pattern 0).
- `KNOB_WARP` has no effect on pattern selection.
