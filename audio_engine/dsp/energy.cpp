#include "energy.h"
#include <vector>
#include <cmath>

std::vector<float> compute_short_time_energy(const AudioBuffer& buffer) {
    const int frame = 1024;
    const int hop = 512;
    std::vector<float> energies;

    if (buffer.samples.size() < static_cast<size_t>(frame)) {
        return energies;
    }

    for (size_t i = 0; i + frame <= buffer.samples.size(); i += hop) {
        double sum = 0.0;
        for (int j = 0; j < frame; ++j) {
            float s = buffer.samples[i + j];
            sum += s * s;
        }
        float rms = static_cast<float>(std::sqrt(sum / frame));
        energies.push_back(rms);
    }

    return energies;
}

float compute_energy(const AudioBuffer& buffer) {
    double sum = 0.0;

    for (float s : buffer.samples) {
        sum += s * s;
    }

    double rms = sqrt(sum / buffer.samples.size());
    if (buffer.samples.empty()) return 0.0f;
    return (float)rms;
}