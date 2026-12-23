#pragma once
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace audio_engine {
    // Radix-2 FFT, length must be power of two
    inline void fft(std::vector<std::complex<double>>& data) {
        const size_t n = data.size();
        if (n <= 1) return;

        // Bit-reversal permutation
        size_t bits = static_cast<size_t>(std::log2(n));
        for (size_t i = 0; i < n; ++i) {
            size_t j = 0;
            for (size_t k = 0; k < bits; ++k) {
                j |= ((i >> k) & 1) << (bits - 1 - k);
            }
            if (i < j) {
                std::swap(data[i], data[j]);
            }
        }

        // Iterative FFT
        for (size_t len = 2; len <= n; len <<= 1) {
            double angle = -2 * M_PI / len;
            std::complex<double> wlen(std::cos(angle), std::sin(angle));
            for (size_t i = 0; i < n; i += len) {
                std::complex<double> w(1);
                for (size_t j = 0; j < len / 2; ++j) {
                    std::complex<double> u = data[i + j];
                    std::complex<double> v = data[i + j + len / 2] * w;
                    data[i + j] = u + v;
                    data[i + j + len / 2] = u - v;
                    w *= wlen;
                }
            }
        }
    }
}
