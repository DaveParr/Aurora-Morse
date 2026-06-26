#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "clock.h"

TEST_CASE("no tick initially") {
    Clock clk;
    clk.tick(false, 96);
    CHECK(clk.hasTicked() == false);
    CHECK(clk.periodSamples() == 0);
}

TEST_CASE("hasTicked true only on trig block") {
    Clock clk;
    clk.tick(true, 96);
    CHECK(clk.hasTicked() == true);
    clk.tick(false, 96);
    CHECK(clk.hasTicked() == false);
}

TEST_CASE("period is zero after only one tick") {
    Clock clk;
    clk.tick(true, 96);
    CHECK(clk.periodSamples() == 0);
}

TEST_CASE("period measured after two ticks") {
    Clock clk;
    clk.tick(true, 96);   // tick 1 at sample 0
    clk.tick(false, 96);  // samples 96-191
    clk.tick(false, 96);  // samples 192-287
    clk.tick(true, 96);   // tick 2 at sample 288
    CHECK(clk.periodSamples() == 288);
}

TEST_CASE("period updates on subsequent ticks") {
    Clock clk;
    clk.tick(true, 96);   // tick 1 at 0
    clk.tick(true, 96);   // tick 2 at 96  → period = 96
    CHECK(clk.periodSamples() == 96);
    clk.tick(false, 96);
    clk.tick(true, 96);   // tick 3 at 288 → period = 192
    CHECK(clk.periodSamples() == 192);
}
