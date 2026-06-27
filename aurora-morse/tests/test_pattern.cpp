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
