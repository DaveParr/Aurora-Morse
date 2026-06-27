# LED Flash Design

**Date:** 2026-06-26

## Goal

Flash `LED_REVERSE` white when a reset is triggered (SW_REVERSE button or GATE_REVERSE gate), and flash `LED_FREEZE` white on every clock tick (GATE_FREEZE). Both flashes are brief white pulses — a distinct visual confirmation independent of the existing arc LED pattern display.

## Behaviour

- **Reset flash:** `LED_REVERSE` lights full white for ~100ms when a reset trigger fires. Duration is implemented as 100 audio-callback blocks.
- **Clock flash:** `LED_FREEZE` lights full white for ~20ms on each clock tick. Duration is implemented as 20 audio-callback blocks.
- At 48kHz / 48-sample block size: 100 blocks ≈ 100ms, 20 blocks ≈ 20ms.
- Flashes are white (`r=1, g=1, b=1`) regardless of the current pattern colour.
- `LED_REVERSE` and `LED_FREEZE` are separate hardware from the arc LEDs (`LED_1`–`LED_6`) — no conflicts.
- If a second trigger arrives while a flash is still counting down, the counter resets to its initial value (re-triggers from full brightness).

## Changes

### `main.cpp` — two global counters

Add alongside existing globals:

```cpp
volatile int reset_flash_blocks = 0;
volatile int clock_flash_blocks = 0;
```

`volatile` ensures the compiler does not cache the value across the audio-callback / main-loop boundary.

### `main.cpp` — `AudioCallback`

Decrement counters at the top of `AudioCallback` (before any trigger detection):

```cpp
if (reset_flash_blocks > 0) reset_flash_blocks--;
if (clock_flash_blocks > 0) clock_flash_blocks--;
```

Set counters on trigger:

- Reset trigger block: add `reset_flash_blocks = 100;` after `player.reset()`
- Clock tick block: add `clock_flash_blocks = 20;` inside `if (clk.hasTicked())`

### `main.cpp` — main loop

After `hw.ClearLeds()`, before the arc LED logic:

```cpp
if (reset_flash_blocks > 0) hw.SetLed(LED_REVERSE, 1.f, 1.f, 1.f);
if (clock_flash_blocks > 0) hw.SetLed(LED_FREEZE,  1.f, 1.f, 1.f);
```

## Files Changed

| File | Change |
|------|--------|
| `aurora-morse/main.cpp` | Add two volatile counters, decrement in AudioCallback, set on triggers, display in main loop |

## Testing

- Press SW_REVERSE: `LED_REVERSE` flashes white briefly (~100ms), then goes dark.
- Send rising gate into GATE_REVERSE: same behaviour.
- Send clock into GATE_FREEZE: `LED_FREEZE` pulses white on every tick.
- At fast clock tempos: `LED_FREEZE` pulses stay visibly short (not stuck on).
- Arc LEDs continue behaving normally during and after flashes.
- `LED_REVERSE` and `LED_FREEZE` do not interfere with each other.
