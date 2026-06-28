#pragma once
#include <algorithm>
#include <cstddef>

struct Envelope {
    enum Stage { IDLE, ATTACK, DECAY };

    Envelope() : amplitude_(0.0f), increment_(0.0f), decrement_(0.0f), stage_(IDLE) {}

    void trigger(size_t attackSamples, size_t decaySamples) {
        // decaySamples == 0: instant drop — use full decrement in one step
        decrement_ = decaySamples > 0 ? 1.0f / (float)decaySamples : 1.0f;
        if (attackSamples == 0) {
            amplitude_ = 1.0f;
            increment_ = 0.0f;
            stage_ = DECAY;
        } else {
            amplitude_ = 0.0f;
            increment_ = 1.0f / (float)attackSamples;
            stage_ = ATTACK;
        }
    }

    float process() {
        float out = amplitude_;
        if (stage_ == ATTACK) {
            amplitude_ += increment_;
            if (amplitude_ >= 1.0f) {
                amplitude_ = 1.0f;
                stage_ = DECAY;
            }
        } else if (stage_ == DECAY) {
            amplitude_ = std::max(0.0f, amplitude_ - decrement_);
            if (amplitude_ <= 0.0f) stage_ = IDLE;
        }
        return out;
    }

    float currentAmplitude() const { return amplitude_; }

private:
    float amplitude_;
    float increment_;
    float decrement_;
    Stage stage_;
};
