# Pattern CV Control Design

**Date:** 2026-06-26

## Goal

Move pattern selection from `KNOB_WARP` to `KNOB_TIME` + `CV_TIME`, so patterns can be selected and modulated via CV with a knob-offset workflow. Frees `KNOB_WARP` for future use.

## Behaviour

### Control mapping

Pattern position is a single float in [0, 1] computed each main-loop iteration:

```
position = clamp(GetKnobValue(KNOB_TIME) + GetCvValue(CV_TIME), 0.0f, 1.0f)
```

`CV_TIME` is bipolar (≈ −1 to +1). The knob sets the center point; CV offsets up or down from there. A full CV sweep can reach any pattern from any knob position near center. Negative CV is clamped when the knob is near 0; positive CV is clamped when the knob is near 1.

### Pattern index with hysteresis

With `NUM_PATTERNS = 3`, nominal thresholds sit at 0.333 and 0.667. To prevent jitter when the CV hovers near a boundary, the current pattern's band is expanded by `kHysteresis = 0.05f` on each side before a switch is allowed:

```
low  = current_index / NUM_PATTERNS - kHysteresis
high = (current_index + 1) / NUM_PATTERNS + kHysteresis

if position ∈ [low, high]: stay on current pattern
else: new_index = clamp((int)(position * NUM_PATTERNS), 0, NUM_PATTERNS - 1)
```

Once a pattern is selected, the signal must move 5% of full range past the boundary before switching. Pattern transitions remain deferred to the next step boundary via the existing `PatternPlayer::setPattern()` / pending mechanism.

### Notes

- `CV_WARP` is the Aurora's V/Oct pitch input (specially calibrated); it is not used here. `CV_TIME` is a generic bipolar CV input suited for this purpose.
- `KNOB_WARP` is left unused by this change and is available for a future feature.
- No changes to the audio callback or `PatternPlayer`.

## Changes

### `main.cpp` — main loop only

| Before | After |
|--------|-------|
| Read `KNOB_WARP`, map to integer index directly | Read `KNOB_TIME` + `CV_TIME`, apply hysteresis before mapping |
| No hysteresis | `kHysteresis = 0.05f` constant at file scope |

Pseudocode for the new selection block:

```cpp
static constexpr float kHysteresis = 0.05f;

// std::clamp is C++17; use std::max/std::min in C++14
float position = std::max(0.0f, std::min(1.0f,
    hw.GetKnobValue(KNOB_TIME) + hw.GetCvValue(CV_TIME)));

float low  = (float)current_pattern_index / NUM_PATTERNS - kHysteresis;
float high = (float)(current_pattern_index + 1) / NUM_PATTERNS + kHysteresis;

int new_index;
if (position >= low && position < high) {
    new_index = current_pattern_index;
} else {
    new_index = std::clamp((int)(position * NUM_PATTERNS), 0, NUM_PATTERNS - 1);
}

if (new_index != current_pattern_index) {
    current_pattern_index = new_index;
    player.setPattern(&patterns[current_pattern_index]);
}
```

## Files Changed

| File | Change |
|------|--------|
| `aurora-morse/main.cpp` | Replace WARP-based pattern selection with TIME knob + CV + hysteresis |

## Testing

- Turn `KNOB_TIME` through full range with no CV: patterns step through 0 → 1 → 2 cleanly.
- Hover knob near the 1/3 boundary: no rapid flickering between patterns.
- Patch a slow LFO into `CV_TIME` with knob at centre: patterns cycle smoothly with the LFO.
- Patch a slow LFO into `CV_TIME` with knob at 0: patterns only reach upward (negative CV clamped).
- Fast CV near boundary: hysteresis prevents jitter; switches only when CV clearly crosses.
- Pattern switch mid-step: change takes effect at next step boundary (existing behaviour).
