#pragma once
#include "audio_buffer.h"
#include <vector>

struct SpectralAnalysis {
    std::vector<float> onset, bass_onset, flux;
    std::vector<float> mfcc_mean, chroma, band_energy;
    float centroid_mean = 0, centroid_std = 0;
    float bandwidth_mean = 0, bandwidth_std = 0;
    float rolloff_mean = 0, rolloff_std = 0;
    float flatness_mean = 0, flatness_std = 0;
};

// Frame starts at i * 512 samples. No padding; FFT size 2048.
SpectralAnalysis analyze_spectrum(const AudioBuffer& buffer);
