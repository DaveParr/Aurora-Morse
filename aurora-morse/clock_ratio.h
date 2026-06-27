#pragma once
#include <cstddef>

struct ClockRatio {
    static constexpr int kNumRatios = 7;

    ClockRatio()
        : ratioIndex_(3), period_(0), externalCount_(0),
          syntheticsFired_(0), samplesSinceExternal_(0), ticked_(false) {}

    void setRatioIndex(int index) {
        if (index == ratioIndex_) return;
        ratioIndex_ = index;
        externalCount_  = 0;
        syntheticsFired_ = 0;
    }

    int ratioIndex() const { return ratioIndex_; }

    void stepRatio() { setRatioIndex((ratioIndex_ + 1) % kNumRatios); }

    void update(bool externalTicked, size_t periodSamples, size_t blockSize) {
        ticked_ = false;
        period_ = periodSamples;
        samplesSinceExternal_ += blockSize;

        if (externalTicked) {
            samplesSinceExternal_ = 0;
            syntheticsFired_      = 0;

            if (ratioIndex_ < 3) {
                externalCount_++;
                if (externalCount_ >= factorOf(ratioIndex_)) {
                    externalCount_ = 0;
                    ticked_ = true;
                }
            } else {
                externalCount_ = 0;
                ticked_ = true;
            }
        }

        if (ratioIndex_ > 3 && period_ > 0) {
            int    mul      = factorOf(ratioIndex_);
            size_t interval = period_ / (size_t)mul;
            if (interval > 0) {
                size_t expected = samplesSinceExternal_ / interval;
                if (expected > (size_t)(mul - 1))
                    expected = (size_t)(mul - 1);
                if (syntheticsFired_ < expected) {
                    syntheticsFired_++;
                    ticked_ = true;
                }
            }
        }
    }

    bool hasTicked() const { return ticked_; }

    size_t effectivePeriodSamples() const {
        if (period_ == 0) return 0;
        int f = factorOf(ratioIndex_);
        if (ratioIndex_ < 3) return period_ * (size_t)f;
        if (ratioIndex_ > 3) return period_ / (size_t)f;
        return period_;
    }

private:
    static constexpr int factorOf(int index) {
        return (index == 0) ? 8 :
               (index == 1) ? 4 :
               (index == 2) ? 2 :
               (index == 3) ? 1 :
               (index == 4) ? 2 :
               (index == 5) ? 4 : 8;
    }

    int    ratioIndex_;
    size_t period_;
    int    externalCount_;
    size_t syntheticsFired_;
    size_t samplesSinceExternal_;
    bool   ticked_;
};
