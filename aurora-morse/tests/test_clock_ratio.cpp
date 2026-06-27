#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "clock_ratio.h"

// ── Unity ────────────────────────────────────────────────────────────────────

TEST_CASE("unity: default ratio index is 3") {
    ClockRatio r;
    CHECK(r.ratioIndex() == 3);
}

TEST_CASE("unity: passes every external tick") {
    ClockRatio r;
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("unity: effectivePeriodSamples equals external period") {
    ClockRatio r;
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 480);
}

TEST_CASE("effectivePeriodSamples is zero when no period measured") {
    ClockRatio r;
    r.update(true, 0, 96);
    CHECK(r.effectivePeriodSamples() == 0);
}

// ── Division ─────────────────────────────────────────────────────────────────

TEST_CASE("divide by 2: first tick suppressed, second fires") {
    ClockRatio r;
    r.setRatioIndex(2); // /2
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("divide by 2: effectivePeriodSamples doubles") {
    ClockRatio r;
    r.setRatioIndex(2); // /2
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 960);
}

TEST_CASE("divide by 4: fires on every 4th external tick") {
    ClockRatio r;
    r.setRatioIndex(1); // /4
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("divide by 8: fires on every 8th external tick") {
    ClockRatio r;
    r.setRatioIndex(0); // /8
    for (int i = 0; i < 7; i++) {
        r.update(true, 480, 96);
        CHECK(r.hasTicked() == false);
    }
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("division counter resets on ratio change") {
    ClockRatio r;
    r.setRatioIndex(1); // /4
    r.update(true, 480, 96); // external tick 1
    r.update(true, 480, 96); // external tick 2
    r.setRatioIndex(2);      // switch to /2 — counter resets
    r.update(true, 480, 96); // tick 1 of /2, suppressed
    CHECK(r.hasTicked() == false);
    r.update(true, 480, 96); // tick 2 of /2, fires
    CHECK(r.hasTicked() == true);
}

// ── Multiplication ────────────────────────────────────────────────────────────

TEST_CASE("multiply by 2: external tick fires immediately") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true, 480, 96);
    CHECK(r.hasTicked() == true);
}

TEST_CASE("multiply by 2: synthetic tick fires at half-period") {
    // period=480, block=96, interval=240
    // After external tick: samplesSince=0
    // block 1: samplesSince=96,  96/240=0 — no fire
    // block 2: samplesSince=192, 192/240=0 — no fire
    // block 3: samplesSince=288, 288/240=1 — fire
    // block 4: samplesSince=384, 384/240=1 — already fired, no fire
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true,  480, 96); // external tick
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96); // samplesSince=96
    CHECK(r.hasTicked() == false);
    r.update(false, 480, 96); // samplesSince=192
    CHECK(r.hasTicked() == false);
    r.update(false, 480, 96); // samplesSince=288 → synthetic tick
    CHECK(r.hasTicked() == true);
    r.update(false, 480, 96); // samplesSince=384 — already fired
    CHECK(r.hasTicked() == false);
}

TEST_CASE("multiply by 2: effectivePeriodSamples is halved") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true, 480, 96);
    CHECK(r.effectivePeriodSamples() == 240);
}

TEST_CASE("multiply by 4: three synthetic ticks between external ticks") {
    // period=480, block=96, interval=480/4=120
    // block 1: samplesSince=96,  96/120=0 — no fire
    // block 2: samplesSince=192, 192/120=1 — fire (1st synthetic)
    // block 3: samplesSince=288, 288/120=2 — fire (2nd synthetic)
    // block 4: samplesSince=384, 384/120=3 — fire (3rd synthetic)
    // block 5: samplesSince=480 → external tick resets
    ClockRatio r;
    r.setRatioIndex(5); // ×4
    r.update(true,  480, 96);
    CHECK(r.hasTicked() == true);  // external
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == false); // 96 samples
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 192 → 1st synthetic
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 288 → 2nd synthetic
    r.update(false, 480, 96);
    CHECK(r.hasTicked() == true);  // 384 → 3rd synthetic
}

TEST_CASE("multiply by 2: no synthetic ticks until period is known") {
    ClockRatio r;
    r.setRatioIndex(4); // ×2
    r.update(true,  0, 96); // period=0 — no period yet
    CHECK(r.hasTicked() == true);  // external tick still fires
    r.update(false, 0, 96);
    CHECK(r.hasTicked() == false);
    r.update(false, 0, 96);
    CHECK(r.hasTicked() == false);
}

// ── stepRatio ────────────────────────────────────────────────────────────────

TEST_CASE("stepRatio wraps at 7") {
    ClockRatio r;
    r.setRatioIndex(6);
    r.stepRatio();
    CHECK(r.ratioIndex() == 0);
}
