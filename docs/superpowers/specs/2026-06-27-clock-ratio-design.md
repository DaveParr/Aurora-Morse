# Clock Ratio (Multiply / Divide) Design

**Date:** 2026-06-27
**Status:** Approved

## Overview

Extend Aurora Morse so that the pattern player can run at integer power-of-two multiples or divisions of the incoming clock. The ratio is selected by the user via SHIFT + FREEZE button and is indicated by the colour of the FREEZE LED.

## Ratios

Seven ratios in powers of two:

| Index | Ratio | Description |
|-------|-------|-------------|
| 0 | /8 | Eighth speed |
| 1 | /4 | Quarter speed |
| 2 | /2 | Half speed |
| 3 | ×1 | Unity (default) |
| 4 | ×2 | Double speed |
| 5 | ×4 | Quadruple speed |
| 6 | ×8 | Octuple speed |

Default on power-up: index 3 (×1).

## Architecture

A new `ClockRatio` struct (in `clock_ratio.h`) sits between `Clock` and `PatternPlayer`. `Clock` is unchanged.

```
GATE_FREEZE → Clock → ClockRatio → PatternPlayer → Envelope
                           ↑
                    SW_SHIFT + SW_FREEZE (ratio cycling)
```

`ClockRatio` consumes `Clock::hasTicked()` and `Clock::periodSamples()` each audio block and exposes its own `hasTicked()` and `effectivePeriodSamples()`. `main.cpp` drives `player.onTick()` from `ratio.hasTicked()` and sizes the envelope from `ratio.effectivePeriodSamples()`.

- **Division:** `effectivePeriodSamples = externalPeriod × N`
- **Multiplication:** `effectivePeriodSamples = externalPeriod / N`

## Ratio Control (SHIFT + FREEZE)

Each audio callback, if `SW_SHIFT` is held (`Pressed()`) and `SW_FREEZE` has a rising edge (`RisingEdge()`), `ratioIndex` increments by 1 and wraps at 7.

- `GATE_FREEZE` (the CV clock jack) is entirely unaffected.
- Arc LEDs continue showing pattern position normally — they are not used for ratio feedback.
- `SW_FREEZE` rising edges are only consumed for ratio cycling when `SW_SHIFT` is held; when SHIFT is not held, `SW_FREEZE` is ignored (it has no other function currently).

## LED Feedback

`LED_FREEZE` colour encodes the active ratio on a temperature scale centred on white:

| Ratio | LED_FREEZE colour |
|-------|------------------|
| ×8 | Red |
| ×4 | Orange |
| ×2 | Yellow |
| ×1 | White |
| /2 | Light blue |
| /4 | Blue |
| /8 | Deep blue / violet |

**While `SW_SHIFT` is held:** `LED_FREEZE` shows the current ratio colour continuously, overriding the normal clock-flash behaviour.

**When `SW_SHIFT` is released:** `LED_FREEZE` returns to its existing white flash on each external clock tick.

The ratio colour is computed from the ratio index using a fixed lookup table of RGB values, derived from an HSV temperature ramp (hot = red end, cold = blue/violet end, centre = white).

## Division Logic

`ClockRatio` counts incoming external ticks and passes one through every N ticks (modulo counter). The counter resets when `ratioIndex` changes. `effectivePeriodSamples` returns `externalPeriod × N`.

## Multiplication Logic

On each external tick, `ClockRatio`:
1. Resets an internal sample counter (`samplesSinceExternalTick_ = 0`).
2. Records the latest `periodSamples` from `Clock`.
3. Fires the tick immediately (the external tick itself always passes through).

Between external ticks, it fires N−1 synthetic ticks by comparing the accumulated sample count against thresholds at `period/N, 2×period/N, …, (N−1)×period/N`. At most one synthetic tick fires per audio block.

`effectivePeriodSamples` returns `externalPeriod / N`.

### Why at-most-one-per-block is safe

At 48 kHz with 96-sample blocks (2 ms/block), even ×8 at 240 BPM (period = 12,500 samples) spaces synthetic ticks 1,562 samples ≈ 16 blocks apart. No reasonable musical clock rate causes two synthetic ticks to land in the same block.

## Edge Cases

- **Period not yet measured (< 2 external ticks):** `ClockRatio` passes external ticks through unchanged regardless of ratio. Multiplication produces no synthetic ticks until a period is known.
- **External clock stops in multiply mode:** Synthetic ticks stop. No free-running — `ClockRatio` is entirely reactive to the external clock.
- **Ratio change mid-pattern:** New ratio takes effect on the next external tick (same deferred-switch feel as pattern changes in `PatternPlayer`).

## Testing

New file `tests/test_clock_ratio.cpp` using doctest, matching the existing test style.

Test cases:
- Unity (×1) passes every external tick through unchanged; `effectivePeriodSamples` equals `externalPeriod`
- Division /2: only every 2nd external tick fires `hasTicked()`; counter resets on ratio change
- Division /4, /8: same pattern at higher N
- Multiplication ×2: with known `periodSamples`, synthetic tick fires at the midpoint block; `effectivePeriodSamples` is half the external period
- Multiplication ×4, ×8: synthetic ticks fire at expected block offsets
- No period yet: multiplier mode passes external ticks through, no synthetic ticks
- Ratio change takes effect on next external tick

The SHIFT+FREEZE interaction and LED colour selection live in `main.cpp` and are verified by inspection on hardware.

## Files Changed

- `aurora-morse/clock_ratio.h` — new `ClockRatio` struct
- `aurora-morse/main.cpp` — wire `ClockRatio`, add SHIFT+FREEZE handling, update LED_FREEZE colour logic
- `aurora-morse/tests/test_clock_ratio.cpp` — new test file
- `aurora-morse/tests/Makefile` — add `test_clock_ratio` target
