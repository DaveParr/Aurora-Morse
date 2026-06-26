#pragma once
#include <algorithm>
#include <cstddef>

struct Envelope {
    Envelope() : amplitude_(0.0f), decrement_(0.0f) {}

    void attack(size_t noteDurationSamples) {
        if (noteDurationSamples == 0) { amplitude_ = 0.0f; decrement_ = 0.0f; return; }
        amplitude_ = 1.0f;
        decrement_ = 1.0f / (float)noteDurationSamples;
    }

    float process() {
        float out = amplitude_;
        amplitude_ = std::max(0.0f, amplitude_ - decrement_);
        return out;
    }

    float currentAmplitude() const { return amplitude_; }

private:
    float amplitude_;
    float decrement_;
};
