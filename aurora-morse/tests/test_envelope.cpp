#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "envelope.h"

TEST_CASE("starts at zero") {
    Envelope env;
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
}

TEST_CASE("attack snaps to 1.0") {
    Envelope env;
    env.attack(100);
    CHECK(env.currentAmplitude() == doctest::Approx(1.0f));
}

TEST_CASE("process returns current then decrements") {
    Envelope env;
    env.attack(4);
    CHECK(env.process() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(0.75f));
    CHECK(env.process() == doctest::Approx(0.5f));
    CHECK(env.process() == doctest::Approx(0.25f));
}

TEST_CASE("clamps at zero, does not go negative") {
    Envelope env;
    env.attack(2);
    env.process();
    env.process();
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}

TEST_CASE("attack resets mid-decay") {
    Envelope env;
    env.attack(10);
    env.process();
    env.process();
    env.attack(4);
    CHECK(env.currentAmplitude() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(1.0f));
}

TEST_CASE("attack with zero duration stays silent") {
    Envelope env;
    env.attack(0);
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}
