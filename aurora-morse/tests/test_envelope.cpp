#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "envelope.h"

TEST_CASE("starts at zero") {
    Envelope env;
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
}

TEST_CASE("trigger(0, dur) snaps to peak then decays — matches old attack() behaviour") {
    Envelope env;
    env.trigger(0, 4);
    CHECK(env.currentAmplitude() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(0.75f));
    CHECK(env.process() == doctest::Approx(0.5f));
    CHECK(env.process() == doctest::Approx(0.25f));
}

TEST_CASE("decay clamps at zero, does not go negative") {
    Envelope env;
    env.trigger(0, 2);
    env.process();
    env.process();
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}

TEST_CASE("attack ramp rises linearly") {
    Envelope env;
    env.trigger(4, 4);
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.25f));
    CHECK(env.process() == doctest::Approx(0.5f));
    CHECK(env.process() == doctest::Approx(0.75f));
}

TEST_CASE("transitions from ATTACK to DECAY at the right sample") {
    Envelope env;
    env.trigger(4, 4);
    // consume 4 attack samples
    env.process(); env.process(); env.process(); env.process();
    // next sample is the peak — first DECAY output
    CHECK(env.process() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(0.75f));
}

TEST_CASE("full decay completes after attackSamples + decaySamples") {
    Envelope env;
    env.trigger(4, 4);
    for (int i = 0; i < 9; i++) env.process(); // 4 attack + 1 peak + 3 decay
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}

TEST_CASE("trigger(0, 0) silences in one sample") {
    Envelope env;
    env.trigger(0, 0);
    CHECK(env.currentAmplitude() == doctest::Approx(1.0f));
    env.process();
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
}

TEST_CASE("re-trigger during decay resets to start of attack") {
    Envelope env;
    env.trigger(0, 10);
    env.process();
    env.process();
    env.trigger(4, 4);
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.25f));
}

TEST_CASE("re-trigger during attack resets to start of attack") {
    Envelope env;
    env.trigger(10, 10);
    env.process(); env.process();
    env.trigger(4, 4);
    CHECK(env.currentAmplitude() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}

TEST_CASE("trigger(N, 0) ramps up then drops instantly — full CW") {
    Envelope env;
    env.trigger(4, 0);
    CHECK(env.process() == doctest::Approx(0.0f));
    CHECK(env.process() == doctest::Approx(0.25f));
    CHECK(env.process() == doctest::Approx(0.5f));
    CHECK(env.process() == doctest::Approx(0.75f));
    // peak reached — decrement_ = 1.0, so immediately drops
    CHECK(env.process() == doctest::Approx(1.0f));
    CHECK(env.process() == doctest::Approx(0.0f));
}
