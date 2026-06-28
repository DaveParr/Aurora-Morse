# Blur Envelope Shape Design

**Date:** 2026-06-28

## Overview

Replace the current instant-attack linear-decay envelope with a two-stage AD (attack-decay) envelope whose peak position is controlled by the BLUR knob. The total envelope duration is always locked to the current pattern step duration, so the shape changes without affecting the rhythmic timing.

## Behaviour

The BLUR knob (0.0–1.0) sweeps the peak from the start to the end of each step:

| BLUR | Attack | Decay |
|---|---|---|
| 0.0 (full CCW) | 0 samples — instant snap to 1.0 | 100% of step — full linear decay |
| 0.5 (noon) | 50% of step — ramp up | 50% of step — ramp down |
| 1.0 (full CW) | 100% of step — full ramp up | 0 samples — instant drop to 0 |

```
attackSamples = blur * stepSamples
decaySamples  = (1.0 - blur) * stepSamples
```

Both values always sum to exactly one step. MIX continues to scale the final amplitude as before.

## Envelope struct (envelope.h)

Add a `Stage` enum — `IDLE`, `ATTACK`, `DECAY`.

Replace `attack(size_t noteDurationSamples)` with `trigger(size_t attackSamples, size_t decaySamples)`:
- Resets to the ATTACK stage (or snaps to DECAY immediately if `attackSamples == 0`)
- Stores the per-sample increment for each stage

`process()` advances through ATTACK then DECAY, clamping to the [0, 1] range and transitioning stages automatically.

`currentAmplitude()` is unchanged — used for LED brightness.

At `attackSamples == 0` the envelope behaves identically to the old `attack(decaySamples)` call, preserving current behaviour when BLUR is fully CCW.

## main.cpp changes

On each step advance (both the `reset_trig` path and the `ratio.hasTicked()` + `player.didAdvance()` path):

1. Read `hw.GetKnobValue(KNOB_BLUR)` → `blur` (0–1)
2. Compute `stepSamples = player.currentStepLength() * ratio.effectivePeriodSamples()`
3. Compute `attackSamples` and `decaySamples` as above
4. Call `envelope.trigger(attackSamples, decaySamples)`

No other controls change. MIX remains an amplitude multiplier on audio output.

## Tests (test_envelope.cpp)

Existing tests updated to use `trigger()` instead of `attack()`. New cases:

- Attack ramp increments correctly each sample
- Transitions from ATTACK to DECAY at the right sample
- Full CCW (attack=0) behaves as before — instant peak, linear decay
- Full CW (decay=0) — linear ramp then instant drop
- Noon case — symmetric triangle
- Re-trigger mid-envelope resets cleanly

## Out of scope

- REFLECT, ATMOSPHERE, WARP knobs are not changed by this feature
- No CV modulation of BLUR
- No exponential curve shaping — linear ramps only
