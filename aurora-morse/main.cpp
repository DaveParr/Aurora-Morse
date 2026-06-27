#include "aurora.h"
#include "colour.h"
#include "clock.h"
#include "pattern.h"
#include "envelope.h"

using namespace daisy;
using namespace aurora;

Hardware hw;

Clock         clk;
PatternPlayer player;
Envelope      envelope;

static const Leds arc_leds[6] = {
    LED_1, LED_2, LED_3, LED_4, LED_5, LED_6
};

static const Pattern patterns[] = {
    {"dotted-8th groove", 0.00f, {3, 2, 3, 4, 4}},
    {"slow pulse",        0.33f, {6, 2, 8}},
    {"triplet feel",      0.66f, {2, 2, 2, 6}},
};
static constexpr int NUM_PATTERNS = 3;
static constexpr float kHysteresis = 0.05f;

static int current_pattern_index = 0;
volatile int reset_flash_blocks = 0;
volatile int clock_flash_blocks = 0;

void AudioCallback(AudioHandle::InputBuffer in,
                   AudioHandle::OutputBuffer out,
                   size_t size)
{
    hw.ProcessAllControls();

    clk.tick(hw.GetGateTrig(GATE_FREEZE), size);

    if (reset_flash_blocks > 0) reset_flash_blocks--;
    if (clock_flash_blocks > 0) clock_flash_blocks--;

    bool reset_trig = hw.GetGateTrig(GATE_REVERSE) || hw.GetButton(SW_REVERSE).RisingEdge();
    if (reset_trig) {
        player.reset();
        reset_flash_blocks = 100;
        if (clk.periodSamples() > 0) {
            size_t dur = (size_t)player.currentStepLength() * clk.periodSamples();
            envelope.attack(dur);
        }
    }

    if (clk.hasTicked()) {
        clock_flash_blocks = 20;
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

int main(void)
{
    hw.Init();

    player.setPattern(&patterns[0]);

    hw.StartAudio(AudioCallback);

    while (1)
    {
        hw.ClearLeds();

        if (reset_flash_blocks > 0) hw.SetLed(LED_REVERSE, 1.f, 1.f, 1.f);
        if (clock_flash_blocks > 0) hw.SetLed(LED_FREEZE,  1.f, 1.f, 1.f);

        float position = std::max(0.0f, std::min(1.0f,
            hw.GetKnobValue(KNOB_TIME) + hw.GetCvValue(CV_TIME)));
        int new_index = selectPatternIndex(position, current_pattern_index, NUM_PATTERNS, kHysteresis);

        if (new_index != current_pattern_index) {
            current_pattern_index = new_index;
            player.setPattern(&patterns[current_pattern_index]);
        }

        const Pattern& pat       = patterns[current_pattern_index];
        int            num_steps = (int)pat.steps.size();
        int            step      = player.currentStep();
        int            led_idx   = num_steps > 0
                                       ? std::min((step * 6) / num_steps, 5)
                                       : 0;
        float brightness = envelope.currentAmplitude();
        Rgb   c          = hsvToRgb(pat.hue, 1.f, brightness);
        hw.SetLed(arc_leds[led_idx], c.r, c.g, c.b);

        hw.WriteLeds();
    }
}
