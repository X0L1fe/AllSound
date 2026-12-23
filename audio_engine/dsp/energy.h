#pragma once
#include "dsp/audio_buffer.h"
#include <vector>
#include <cmath>

float compute_energy(const AudioBuffer& buffer);
std::vector<float> compute_short_time_energy(const AudioBuffer& buffer, int frame = 1024);
