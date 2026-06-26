#pragma once
#include <cstddef>

struct Clock {
    Clock()
        : ticked_(false), sampleCount_(0), lastTickSample_(0),
          periodSamples_(0), ticksSeen_(0) {}

    void tick(bool gateTrig, size_t block_size) {
        ticked_ = gateTrig;
        if (gateTrig) {
            if (ticksSeen_ > 0)
                periodSamples_ = sampleCount_ - lastTickSample_;
            lastTickSample_ = sampleCount_;
            ticksSeen_++;
        }
        sampleCount_ += block_size;
    }

    bool   hasTicked()     const { return ticked_; }
    size_t periodSamples() const { return ticksSeen_ >= 2 ? periodSamples_ : 0; }

private:
    bool   ticked_;
    size_t sampleCount_;
    size_t lastTickSample_;
    size_t periodSamples_;
    size_t ticksSeen_;
};
