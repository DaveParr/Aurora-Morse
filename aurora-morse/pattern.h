#pragma once
#include <algorithm>
#include <string>
#include <vector>

struct Pattern {
    std::string      name;
    float            hue;
    std::vector<int> steps;
};

struct PatternPlayer {
    PatternPlayer()
        : pattern_(nullptr), pendingPattern_(nullptr),
          currentStep_(0), tickCount_(0), didAdvance_(false), didEverTick_(false) {}

    void setPattern(const Pattern* p) {
        if (!pattern_) {
            pattern_ = p;
        } else {
            pendingPattern_ = p;
        }
    }

    void reset() {
        if (pendingPattern_) {
            pattern_        = pendingPattern_;
            pendingPattern_ = nullptr;
        }
        currentStep_ = 0;
        tickCount_   = 0;
        didAdvance_  = true;
        didEverTick_ = true;
    }

    void onTick() {
        didAdvance_ = false;

        if (!pattern_) return;

        // First tick ever with a pattern set: start step 0 without consuming a tick count
        if (!didEverTick_) {
            didEverTick_ = true;
            didAdvance_  = true;
            return;
        }

        tickCount_++;
        if (tickCount_ >= pattern_->steps[currentStep_]) {
            if (pendingPattern_) {
                pattern_        = pendingPattern_;
                pendingPattern_ = nullptr;
                currentStep_    = std::min(currentStep_, (int)pattern_->steps.size() - 1);
            }
            currentStep_ = (currentStep_ + 1) % (int)pattern_->steps.size();
            tickCount_   = 0;
            didAdvance_  = true;
        }
    }

    int  currentStep()       const { return currentStep_; }
    bool didAdvance()        const { return didAdvance_; }
    int  currentStepLength() const {
        if (!pattern_ || pattern_->steps.empty()) return 1;
        return pattern_->steps[currentStep_];
    }

private:
    const Pattern* pattern_;
    const Pattern* pendingPattern_;
    int  currentStep_;
    int  tickCount_;
    bool didAdvance_;
    bool didEverTick_;
};
