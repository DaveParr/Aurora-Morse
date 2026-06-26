---
title: Aurora Morse — Rhythmic VCA Firmware
date: 2026-06-23
status: approved
---

# Aurora Morse — Rhythmic VCA Firmware

## Overview

Aurora Morse is a firmware for the Qu-Bit Aurora Eurorack module. It receives a 16th-note clock signal and a stereo audio stream, then opens and closes a software VCA according to a user-defined dotted rhythm pattern loaded from a JSON config file on the USB drive. The VCA has an instant attack and a linear decay to zero over the full note duration, creating a rhythmic gating effect.

---

## Hardware Mapping

| Control | Role |
|---------|------|
| `GATE_FREEZE` | Clock input — one pulse per 16th note |
| `GATE_REVERSE` | Unused |
| `KNOB_MIX` | Peak VCA amplitude (0 = silent, 1 = full) |
| `KNOB_WARP` | Pattern select — maps `[0,1]` to pattern index `[0, N-1]` |
| All other knobs/CVs | Unused |
| Audio in L/R | Source signal — left-normaled by hardware |
| Audio out L/R | VCA-gated output |

---

## Project Structure

Replaces `hello-aurora/` entirely. Built with `make build PROJECT=aurora-morse`.

```
aurora-morse/
  main.cpp            — audio callback, main loop, LED output
  config.h            — JSON loading, pattern storage
  clock.h             — GATE_FREEZE edge detection, period measurement
  pattern.h           — sequence step tracking, tick counting
  envelope.h          — per-sample VCA amplitude (attack + linear decay)
  lib/
    ArduinoJson.h     — single-header JSON parser (embedded-friendly)
  tests/              — host-side doctest unit tests
aurora-morse.json     — user config, placed in USB drive root
```

---

## Config File Format

`aurora-morse.json` lives in the root of the USB drive:

```json
{
  "dotted-8th groove": { "hue": 0.0,  "steps": [3, 2, 3, 4, 4] },
  "slow pulse":        { "hue": 0.33, "steps": [6, 2, 8] },
  "triplet feel":      { "hue": 0.66, "steps": [2, 2, 2, 6] }
}
```

- Keys are pattern names (display/identification only).
- `hue` is a float `[0, 1]` — the HSV hue used for the LED color of that pattern.
- `steps` is an array of integers, each representing a note duration in 16th-note multiples.
- Patterns are stored in JSON insertion order.
- If the file is missing or malformed, a single hardcoded fallback pattern `{ hue: 0.0, steps: [3, 3, 2] }` is used.

---

## Component Design

### `config.h`

```cpp
struct Pattern {
    const char* name;
    float hue;
    std::vector<int> steps;
};

struct Config {
    std::vector<Pattern> patterns;
    bool load(const char* path);  // returns false if file missing/malformed
};
```

Uses ArduinoJson (single header in `lib/`). FatFS reads the file into a buffer; ArduinoJson deserialises into `Config::patterns`. On failure, populates a single fallback pattern.

### `clock.h`

```cpp
struct Clock {
    void tick(size_t block_size);     // call once per audio block
    bool hasTicked() const;           // true for the block a rising edge arrived
    size_t periodSamples() const;     // samples between last two ticks; 0 if < 2 ticks seen
};
```

- Calls `hw.GetGateTrig(GATE_FREEZE)` each block.
- Maintains a running sample counter; on each tick, period = current count − last count.
- Period resolution is one audio block (96 samples ≈ 2 ms at 48 kHz) — sufficient for musical timing.
- While fewer than two ticks have been seen, `periodSamples()` returns 0 and the module is silent.

### `pattern.h`

```cpp
struct PatternPlayer {
    void setPattern(const Pattern* p);  // deferred to next step boundary
    void onTick();                       // call each time Clock::hasTicked()
    int  currentStep() const;           // 0-based index into pattern steps
    bool didAdvance() const;            // true on the block a step boundary was crossed
    int  currentStepLength() const;     // pattern.steps[currentStep], in 16th notes
};
```

- Internal tick counter increments each call to `onTick()`.
- When counter reaches `pattern.steps[currentStep]`, step advances, counter resets, `didAdvance()` returns true for that block.
- Sequence loops at the end.
- Pattern changes (from WARP) take effect at the next step boundary to avoid mid-note discontinuities. If the new pattern has fewer steps than the current step index, `currentStep` is clamped to `newPattern.steps.size() - 1`.

### `envelope.h`

```cpp
struct Envelope {
    void  attack(size_t noteDurationSamples);  // snap to 1.0, compute per-sample decrement
    float process();                            // per-sample; subtract decrement, clamp to [0,1]
    float currentAmplitude() const;            // getter for main loop LED read; no side effects
};
```

- On `attack()`: amplitude = `1.0`; decrement = `1.0 / noteDurationSamples`.
- `process()` is called once per sample inside the audio callback.
- Decay is **linear** (saw-down shape) — reaches 0 at the next step boundary assuming stable tempo.
- If tempo changes between notes, envelope resets cleanly on the next `attack()` regardless.

---

## Audio Callback

Called every 96 samples (one block):

```cpp
void AudioCallback(InputBuffer in, OutputBuffer out, size_t size)
{
    hw.ProcessAllControls();

    clock.tick(size);
    if (clock.hasTicked()) {
        player.onTick();
        if (player.didAdvance()) {
            size_t dur = (size_t)player.currentStepLength() * clock.periodSamples();
            envelope.attack(dur);
        }
    }

    float mix = hw.GetKnobValue(KNOB_MIX);  // read once per block

    for (size_t i = 0; i < size; i++) {
        float amp = envelope.process() * mix;
        out[0][i] = in[0][i] * amp;
        out[1][i] = in[1][i] * amp;
    }
}
```

Left-normaling is handled by Aurora hardware — no software detection required.

---

## Main Loop — LED Display

```cpp
// In while(1):
hw.ClearLeds();

int num_steps   = (int)current_pattern->steps.size();
int led_index   = (player.currentStep() * 6) / num_steps;  // proportional map to 6 arc LEDs
float hue       = current_pattern->hue;
float brightness = envelope.currentAmplitude();

Rgb c = hsvToRgb(hue, 1.f, brightness);
hw.SetLed(arc_leds[led_index], c.r, c.g, c.b);

hw.WriteLeds();
```

- Only one arc LED is lit at a time.
- Color (hue) is fixed per pattern — defined in the JSON config.
- Brightness tracks the VCA envelope in real time.
- WARP knob is checked in the main loop: `pattern_index = (int)(hw.GetKnobValue(KNOB_WARP) * num_patterns)`, clamped to `[0, num_patterns - 1]`. Pattern change is passed to `player.setPattern()`.

---

## Data Flow Summary

```
GATE_FREEZE → Clock::tick()
                └─ hasTicked() → PatternPlayer::onTick()
                                   └─ didAdvance() → Envelope::attack(dur)
                                                        └─ process() × KNOB_MIX → audio out
                                   └─ currentStep() + pattern.hue → LED
```

---

## Testing

Host-side unit tests in `aurora-morse/tests/` using doctest, following the `hello-aurora` pattern. Testable in isolation (no hardware required):

- `config.h` — JSON parsing, fallback behaviour, malformed input
- `clock.h` — period measurement, pre-tick silence
- `pattern.h` — step advancement, loop behaviour, deferred pattern change
- `envelope.h` — attack reset, linear decay, clamp at 0

Audio callback and LED code are integration concerns tested on hardware.

---

## Open Questions / Future Work

- KNOB_WARP currently makes pattern changes at the next step boundary. If the new pattern is shorter than the current step index, the index will be clamped to the last step.
- `GATE_REVERSE` is unassigned and available for future use (e.g. pattern reset, hold).
- The bottom LEDs (`LED_BOT_1/2/3`) are unused — could show pattern index as a secondary indicator.
