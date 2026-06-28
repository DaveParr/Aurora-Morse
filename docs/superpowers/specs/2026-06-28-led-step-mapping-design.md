# LED Step Mapping — 1:1 Per-Step Display

**Date:** 2026-06-28

## Problem

The current LED display maps all pattern steps proportionally across 6 LEDs using `(step * 6) / num_steps`. This means patterns with fewer than 6 steps skip LEDs, and there is no consistent relationship between a step index and the LED that lights up.

## Goal

Each LED represents exactly one pattern step. The mapping is position-based, not proportional.

## Design

Replace the LED index calculation in `main.cpp` with:

```cpp
int led_idx = step % 6;
```

### Behaviour by pattern length

| Pattern length | Step → LED mapping | Unused LEDs |
|---|---|---|
| 1–5 steps | step N → LED N | LEDs N through 5 stay dark |
| 6 steps | step N → LED N | none |
| 7+ steps | step N → LED (N % 6) | wraps; no visual distinction between cycles |

### What changes

- Remove the `num_steps` local variable and its guard from the LED block in `main.cpp` — they are no longer needed.
- Replace the three-line conditional expression with `int led_idx = step % 6;`.

### What does not change

- `PatternPlayer` is unchanged.
- `Pattern` struct is unchanged.
- Brightness, colour, and envelope behaviour are unchanged.
- No new tests required — the mapping is a single arithmetic expression verified by inspection and hardware observation.

## Rejected alternatives

- **Named helper function** (`stepToLed`): adds indirection for a single expression with no reuse elsewhere.
- **Lookup table per pattern**: flexible but YAGNI; patterns use sequential LED order.
- **Visual cycle indicator**: explicitly rejected — no additional information should be encoded in the display.
