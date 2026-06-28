#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "pattern.h"

static Pattern makePattern(std::vector<int> steps) {
    Pattern p; p.name = "test"; p.hue = 0.f; p.steps = steps; return p;
}

TEST_CASE("didAdvance true on first tick after setPattern") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();
    CHECK(pp.didAdvance() == true);
    CHECK(pp.currentStep() == 0);
}

TEST_CASE("no advance before step length is reached") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();                      // step 0 starts, didAdvance = true
    pp.onTick();                      // tick 2 of step 0
    CHECK(pp.didAdvance() == false);
    CHECK(pp.currentStep() == 0);
    pp.onTick();                      // tick 3 of step 0
    CHECK(pp.didAdvance() == false);
    CHECK(pp.currentStep() == 0);
}

TEST_CASE("advances after step length ticks") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();  // step 0 starts
    pp.onTick();
    pp.onTick();
    pp.onTick();  // 3 ticks elapsed -> step 1 starts
    CHECK(pp.didAdvance() == true);
    CHECK(pp.currentStep() == 1);
}

TEST_CASE("sequence loops at end") {
    PatternPlayer pp;
    Pattern pat = makePattern({1, 1});
    pp.setPattern(&pat);
    pp.onTick();  // step 0
    CHECK(pp.currentStep() == 0);
    pp.onTick();  // advance to step 1
    CHECK(pp.currentStep() == 1);
    pp.onTick();  // advance back to step 0
    CHECK(pp.currentStep() == 0);
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("pattern change deferred to next step boundary") {
    PatternPlayer pp;
    Pattern patA = makePattern({3, 3});
    Pattern patB = makePattern({2, 2});
    pp.setPattern(&patA);
    pp.onTick();  // step 0 of patA starts
    pp.setPattern(&patB);  // pending
    pp.onTick();
    pp.onTick();
    CHECK(pp.currentStep() == 0);  // still on patA step 0
    pp.onTick();  // patA step 0 ends -> switch to patB, step 0
    CHECK(pp.didAdvance() == true);
    CHECK(pp.currentStepLength() == 2);  // patB step 0
}

TEST_CASE("step clamped when new pattern is shorter") {
    PatternPlayer pp;
    Pattern patA = makePattern({1, 1, 1, 1, 1});
    Pattern patB = makePattern({2, 2});
    pp.setPattern(&patA);
    for (int i = 0; i < 4; i++) pp.onTick();  // reach step 3
    CHECK(pp.currentStep() == 3);
    pp.setPattern(&patB);
    pp.onTick();  // boundary: switch to patB, step clamped to 1 (last valid)
    CHECK(pp.currentStep() <= 1);
}

TEST_CASE("currentStepLength returns correct value") {
    PatternPlayer pp;
    Pattern pat = makePattern({4, 7});
    pp.setPattern(&pat);
    pp.onTick();
    CHECK(pp.currentStepLength() == 4);
}

TEST_CASE("reset returns to step 0 with didAdvance true mid-pattern") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();  // step 0 starts
    pp.onTick();
    pp.onTick();
    pp.onTick();  // step 1 starts
    CHECK(pp.currentStep() == 1);
    pp.reset();
    CHECK(pp.currentStep() == 0);
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("after reset tick count restarts so step advances after full step length") {
    PatternPlayer pp;
    Pattern pat = makePattern({3, 2});
    pp.setPattern(&pat);
    pp.onTick();  // step 0 starts
    pp.onTick();
    pp.onTick();
    pp.onTick();  // step 1 starts
    pp.reset();
    CHECK(pp.currentStep() == 0);
    pp.onTick();  // tick 1 of step 0
    CHECK(pp.currentStep() == 0);
    CHECK(pp.didAdvance() == false);
    pp.onTick();  // tick 2 of step 0
    CHECK(pp.currentStep() == 0);
    pp.onTick();  // tick 3 → advance to step 1
    CHECK(pp.currentStep() == 1);
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("reset applies pending pattern immediately") {
    PatternPlayer pp;
    Pattern patA = makePattern({3, 3});
    Pattern patB = makePattern({2, 2});
    pp.setPattern(&patA);
    pp.onTick();          // step 0 of patA starts
    pp.setPattern(&patB); // pending
    pp.reset();
    CHECK(pp.currentStep() == 0);
    CHECK(pp.currentStepLength() == 2);  // patB step 0
    CHECK(pp.didAdvance() == true);
}

TEST_CASE("selectPatternIndex: basic mapping outside current band") {
    // far from current — snaps to nominal
    CHECK(selectPatternIndex(0.1f, 1, 3, 0.05f) == 0);
    CHECK(selectPatternIndex(0.5f, 0, 3, 0.05f) == 1);
    CHECK(selectPatternIndex(0.9f, 1, 3, 0.05f) == 2);
}

TEST_CASE("selectPatternIndex: stays on current within hysteresis band") {
    // 0.34 is just past the 0.333 nominal threshold but within band [−0.05, 0.38)
    CHECK(selectPatternIndex(0.34f, 0, 3, 0.05f) == 0);
    // 0.30 is just below the 0.333 nominal threshold but within band [0.28, 0.72)
    CHECK(selectPatternIndex(0.30f, 1, 3, 0.05f) == 1);
}

TEST_CASE("selectPatternIndex: switches when clearly past threshold + hysteresis") {
    // 0.40 is past 0.333 + 0.05 = 0.383, leaves band [-0.05, 0.38)
    CHECK(selectPatternIndex(0.40f, 0, 3, 0.05f) == 1);
    // 0.25 is below 0.333 - 0.05 = 0.283, leaves band [0.28, 0.72)
    CHECK(selectPatternIndex(0.25f, 1, 3, 0.05f) == 0);
}

TEST_CASE("stepToLedIndex: each step maps to its own LED") {
    CHECK(stepToLedIndex(0) == 0);
    CHECK(stepToLedIndex(1) == 1);
    CHECK(stepToLedIndex(5) == 5);
}

TEST_CASE("stepToLedIndex: wraps after 6 steps") {
    CHECK(stepToLedIndex(6)  == 0);
    CHECK(stepToLedIndex(7)  == 1);
    CHECK(stepToLedIndex(11) == 5);
    CHECK(stepToLedIndex(12) == 0);
}

TEST_CASE("selectPatternIndex: edge cases") {
    CHECK(selectPatternIndex(0.0f, 0, 3, 0.05f) == 0);   // floor
    CHECK(selectPatternIndex(1.0f, 2, 3, 0.05f) == 2);   // ceiling
    // position=1.0, current=0: outside band, nominal = clamp(3,0,2) = 2
    CHECK(selectPatternIndex(1.0f, 0, 3, 0.05f) == 2);
}
