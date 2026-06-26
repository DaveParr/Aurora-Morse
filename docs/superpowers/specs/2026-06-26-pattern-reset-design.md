# Pattern Reset Design

**Date:** 2026-06-26

## Goal

Add a reset trigger that immediately restarts the pattern from step 0. Triggered by either the REVERSE button (`SW_REVERSE`) or the REVERSE gate input (`GATE_REVERSE`).

## Behaviour

- Reset is **eager**: when triggered mid-step, the pattern jumps to step 0 immediately and the envelope fires right away. Playback then continues normally from step 0 on the next clock tick.
- If a pending pattern switch is queued at reset time, it is applied immediately before jumping to step 0.
- If the clock period is not yet known (fewer than 2 ticks seen), the envelope is not fired on reset — consistent with the existing tick path.
- If both `SW_REVERSE` and `GATE_REVERSE` arrive in the same audio block, they are treated as a single reset.
- A reset that arrives in the same block as a clock tick takes priority (reset is evaluated first).

## Changes

### `pattern.h` — `PatternPlayer::reset()`

New public method:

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

- Sets `didAdvance_ = true` so the caller can use the existing `didAdvance()` / `currentStepLength()` path to fire the envelope without special-casing.
- Sets `didEverTick_ = true` to prevent the "first tick ever" initialisation path from re-triggering on the next real clock edge.

### `main.cpp` — trigger detection in `AudioCallback`

Add before the `clk.hasTicked()` block:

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

## Files Changed

| File | Change |
|------|--------|
| `aurora-morse/pattern.h` | Add `PatternPlayer::reset()` method |
| `aurora-morse/main.cpp` | Add reset trigger detection in `AudioCallback` |

## Testing

- Press `SW_REVERSE` mid-pattern: envelope fires immediately, LED jumps to position 0, playback resumes from step 0 on next clock tick.
- Send a rising gate edge into `GATE_REVERSE`: same behaviour as button.
- Both inputs arriving simultaneously: treated as one reset.
- Reset before any clock ticks have been seen: pattern resets silently (no envelope fire).
- Reset with a pending pattern queued: pending pattern is applied at step 0.
