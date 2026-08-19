#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <vector>
#include <cmath>
#include "dsp/energy.h"
#include "dsp/audio_buffer.h"

TEST_CASE("Short-time energy: zero signal returns zeros", "[energy]") {
    AudioBuffer buffer;
    buffer.samples = std::vector<float>(2048, 0.0f);
    buffer.sampleRate = 44100;

    auto energies = compute_short_time_energy(buffer);
    REQUIRE(energies.size() == 3); // frame=1024, hop=512, length=2048 -> indices: 0,512,1024 -> 3 frames
    for (float e : energies) {
        REQUIRE(e == Approx(0.0f).margin(1e-6f));
    }
}

TEST_CASE("Short-time energy: constant signal returns constant RMS", "[energy]") {
    AudioBuffer buffer;
    const float val = 0.5f;
    buffer.samples = std::vector<float>(2048, val);
    buffer.sampleRate = 44100;

    auto energies = compute_short_time_energy(buffer);
    REQUIRE(energies.size() == 3);
    const float expected_rms = val; // RMS of constant DC signal is the absolute value
    for (float e : energies) {
        REQUIRE(e == Approx(expected_rms).margin(1e-6f));
    }
}

TEST_CASE("Short-time energy: sine wave returns expected RMS", "[energy]") {
    AudioBuffer buffer;
    const float amplitude = 1.0f;
    const int sampleRate = 44100;
    const float frequency = 440.0f; // Hz
    const int numSamples = 2048;
    buffer.samples.resize(numSamples);
    buffer.sampleRate = sampleRate;
    for (int n = 0; n < numSamples; ++n) {
        buffer.samples[n] = amplitude * std::sin(2.0f * M_PI * frequency * n / sampleRate);
    }

    auto energies = compute_short_time_energy(buffer);
    REQUIRE(energies.size() == 3);
    // RMS of sine wave with amplitude A is A/sqrt(2)
    const float expected_rms = amplitude / std::sqrt(2.0f);
    for (float e : energies) {
        REQUIRE(e == Approx(expected_rms).margin(1e-3f)); // allow larger margin due to windowing effects
    }
}

TEST_CASE("Short-time energy: empty buffer returns empty", "[energy]") {
    AudioBuffer buffer;
    buffer.samples = std::vector<float>();
    buffer.sampleRate = 44100;

    auto energies = compute_short_time_energy(buffer);
    REQUIRE(energies.empty());
}

TEST_CASE("Short-time energy: buffer shorter than frame returns empty", "[energy]") {
    AudioBuffer buffer;
    buffer.samples = std::vector<float>(500, 0.5f); // less than frame=1024
    buffer.sampleRate = 44100;

    auto energies = compute_short_time_energy(buffer);
    REQUIRE(energies.empty());
}