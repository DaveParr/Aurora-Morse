#include "aurora.h"
#include "colour.h"
#include "clock.h"
#include "pattern.h"
#include "envelope.h"
#include "clock_ratio.h"

using namespace daisy;
using namespace aurora;

Hardware hw;

Clock         clk;
ClockRatio    ratio;
PatternPlayer player;
Envelope      envelope;

static const Leds arc_leds[6] = {
    LED_1, LED_2, LED_3, LED_4, LED_5, LED_6
};

static const Pattern patterns[] = {
    // simple
    {"straight 8th",      0.05f, {2, 2, 2, 2, 2, 2, 2, 2}},               // 1 bar
    {"dotted quarter",    0.12f, {6, 6, 6, 6, 6, 6, 6, 6}},               // 3 bars
    // groove
    {"slow pulse",        0.22f, {6, 2, 8}},                               // 1 bar
    {"dotted-8th groove", 0.30f, {3, 2, 3, 4, 4}},                        // 1 bar
    {"triplet feel",      0.38f, {2,2,2,6, 2,2,2,6, 2,2,2,6, 2,2,2,6}},  // 3 bars
    {"dotted-8th fill",   0.45f, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2}},     // 2 bars
    // dotted-8th + quarter
    {"8q-1b qtr+d8",      0.55f, {3,6, 4,3}},                             // 1 bar
    {"8q-1b dq+16th",     0.62f, {3,6, 6,1}},                             // 1 bar
    {"8q-1b tie",         0.68f, {3,6, 7}},                                // 1 bar
    {"8q-2b d8+8th",      0.75f, {3,6, 3,6, 3,6, 3,2}},                  // 2 bars
    {"8q-2b qtr+16th",    0.82f, {3,6, 3,6, 3,6, 4,1}},                  // 2 bars
    {"8q-2b tie",         0.88f, {3,6, 3,6, 3,6, 5}},                     // 2 bars
};
static constexpr int NUM_PATTERNS = sizeof(patterns) / sizeof(patterns[0]);
static constexpr float kHysteresis = 0.05f;

static const Rgb kRatioColours[ClockRatio::kNumRatios] = {
    {0.3f, 0.0f, 1.0f},  // /8: deep violet
    {0.0f, 0.2f, 1.0f},  // /4: blue
    {0.4f, 0.8f, 1.0f},  // /2: light blue
    {1.0f, 1.0f, 1.0f},  // x1: white
    {1.0f, 1.0f, 0.0f},  // x2: yellow
    {1.0f, 0.4f, 0.0f},  // x4: orange
    {1.0f, 0.0f, 0.0f},  // x8: red
};

static int current_pattern_index = 0;
volatile int reset_flash_blocks = 0;
volatile int clock_flash_blocks = 0;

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

    float blur = hw.GetKnobValue(KNOB_BLUR);

    bool reset_trig = hw.GetGateTrig(GATE_REVERSE) || hw.GetButton(SW_REVERSE).RisingEdge();
    if (reset_trig) {
        player.reset();
        reset_flash_blocks = 100;
        if (ratio.effectivePeriodSamples() > 0) {
            size_t stepSamples  = (size_t)player.currentStepLength() * ratio.effectivePeriodSamples();
            size_t attackSamples = (size_t)(blur * (float)stepSamples);
            size_t decaySamples  = stepSamples - attackSamples;
            envelope.trigger(attackSamples, decaySamples);
        }
    }

    if (ratio.hasTicked()) {
        clock_flash_blocks = 20;
        player.onTick();
        if (player.didAdvance() && ratio.effectivePeriodSamples() > 0) {
            size_t stepSamples   = (size_t)player.currentStepLength() * ratio.effectivePeriodSamples();
            size_t attackSamples = (size_t)(blur * (float)stepSamples);
            size_t decaySamples  = stepSamples - attackSamples;
            envelope.trigger(attackSamples, decaySamples);
        }
    }

    float mix = hw.GetKnobValue(KNOB_MIX);

    for (size_t i = 0; i < size; i++) {
        float amp = envelope.process() * mix;
        out[0][i] = in[0][i] * amp;
        out[1][i] = in[1][i] * amp;
    }
}

int main(void)
{
    hw.Init();

    player.setPattern(&patterns[0]);

    hw.StartAudio(AudioCallback);

    while (1)
    {
        hw.ClearLeds();

        if (reset_flash_blocks > 0) hw.SetLed(LED_REVERSE, 1.f, 1.f, 1.f);
        if (hw.GetButton(SW_SHIFT).Pressed()) {
            Rgb c = kRatioColours[ratio.ratioIndex()];
            hw.SetLed(LED_FREEZE, c.r, c.g, c.b);
        } else if (clock_flash_blocks > 0) {
            hw.SetLed(LED_FREEZE, 1.f, 1.f, 1.f);
        }

        float position = std::max(0.0f, std::min(1.0f,
            hw.GetKnobValue(KNOB_TIME) + hw.GetCvValue(CV_TIME)));
        int new_index = selectPatternIndex(position, current_pattern_index, NUM_PATTERNS, kHysteresis);

        if (new_index != current_pattern_index) {
            current_pattern_index = new_index;
            player.setPattern(&patterns[current_pattern_index]);
        }

        const Pattern& pat     = patterns[current_pattern_index];
        int            step    = player.currentStep();
        int            led_idx = stepToLedIndex(step);
        float brightness = envelope.currentAmplitude();
        Rgb   c          = hsvToRgb(pat.hue, 1.f, brightness);
        hw.SetLed(arc_leds[led_idx], c.r, c.g, c.b);

        hw.WriteLeds();
    }
}
