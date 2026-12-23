#include "spectral_analysis.h"
#include "fft.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

SpectralAnalysis analyze_spectrum(const AudioBuffer& b) {
    SpectralAnalysis out;
    constexpr int n = 2048, hop = 512, bins = n / 2 + 1, mel_count = 40;
    if (b.sampleRate <= 0 || b.samples.size() < n) {
        out.mfcc_mean.resize(13);
        out.chroma.resize(12);
        out.band_energy.resize(3);
        return out;
    }
    std::vector<double> window(n);
    for (int i = 0; i < n; ++i)
        window[i] = 0.5 - 0.5 * std::cos(2 * M_PI * i / (n - 1));
    std::vector<std::complex<double>> frame(n);
    std::array<double, bins> previous{};
    std::array<double, 4> sums{}, squares{};
    std::array<double, 13> cep{};
    std::array<std::array<double, mel_count>, 13> dct{};
    for (int c = 0; c < 13; ++c)
        for (int m = 0; m < mel_count; ++m)
            dct[c][m] = std::cos(M_PI * c * (m + 0.5) / mel_count)
                       * std::sqrt((c == 0 ? 1.0 : 2.0) / mel_count);
    std::array<double, 12> chroma{};
    std::array<double, 3> bands{};
    std::array<double, mel_count + 2> edges{};
    const double max_mel = 2595 * std::log10(1 + b.sampleRate / 1400.0);
    for (int m = 0; m < mel_count + 2; ++m)
        edges[m] = 700 * (std::pow(10.0, max_mel * m / (mel_count + 1) / 2595) - 1);
    std::vector<std::vector<std::pair<int, double>>> filters(bins);
    for (int k = 0; k < bins; ++k) {
        double hz = double(k) * b.sampleRate / n;
        for (int m = 0; m < mel_count; ++m) {
            double w = std::min((hz - edges[m]) / (edges[m+1] - edges[m]),
                                (edges[m+2] - hz) / (edges[m+2] - edges[m+1]));
            if (w > 0) filters[k].push_back({m, w});
        }
    }
    size_t count = 0;
    for (size_t start = 0; start + n <= b.samples.size(); start += hop) {
        for (int i = 0; i < n; ++i) frame[i] = b.samples[start+i] * window[i];
        audio_engine::fft(frame);
        double mag_sum = 0, weighted = 0, log_sum = 0, flux = 0, bass = 0;
        std::array<double, bins> mag{};
        std::array<double, mel_count> mel{};
        for (int k = 0; k < bins; ++k) {
            double hz = double(k) * b.sampleRate / n;
            mag[k] = std::abs(frame[k]);
            double compressed = std::log1p(mag[k]);
            double delta = count ? std::max(0.0, compressed - previous[k]) : 0;
            previous[k] = compressed;
            flux += delta;
            if (hz >= 40 && hz <= 150) bass += delta;
            mag_sum += mag[k];
            weighted += mag[k] * hz;
            log_sum += std::log(std::max(mag[k], 1e-10));
            double power = mag[k] * mag[k];
            bands[hz < 250 ? 0 : hz < 4000 ? 1 : 2] += power;
            for (auto [m, w] : filters[k]) mel[m] += power * w;
            if (hz >= 55 && hz <= 5000) {
                int pc = (int(std::lround(69 + 12 * std::log2(hz / 440))) % 12 + 12) % 12;
                chroma[pc] += power;
            }
        }
        double center = mag_sum ? weighted / mag_sum : 0;
        double spread = 0, roll = 0, cumulative = 0;
        for (int k = 0; k < bins; ++k) {
            double hz = double(k) * b.sampleRate / n;
            spread += mag[k] * (hz-center) * (hz-center);
            cumulative += mag[k];
            if (roll == 0 && cumulative >= 0.85 * mag_sum) roll = hz;
        }
        std::array<double, 4> stats{center, mag_sum ? std::sqrt(spread/mag_sum) : 0,
            roll, mag_sum ? std::exp(log_sum / bins) / (mag_sum / bins) : 0};
        for (int j = 0; j < 4; ++j) {
            sums[j] += stats[j];
            squares[j] += stats[j] * stats[j];
        }
        for (double& v : mel) v = std::log(std::max(v, 1e-10));
        for (int c = 0; c < 13; ++c)
            for (int m = 0; m < mel_count; ++m)
                cep[c] += mel[m] * dct[c][m];
        out.flux.push_back(float(flux));
        out.bass_onset.push_back(float(bass));
        ++count;
    }
    out.onset = out.flux;
    float peak = *std::max_element(out.onset.begin(), out.onset.end());
    if (peak > 0) for (float& x : out.onset) x /= peak;
    auto sd = [&](int j) { return float(std::sqrt(std::max(0.0, squares[j]/count - std::pow(sums[j]/count, 2)))); };
    out.centroid_mean = sums[0]/count; out.centroid_std = sd(0);
    out.bandwidth_mean = sums[1]/count; out.bandwidth_std = sd(1);
    out.rolloff_mean = sums[2]/count; out.rolloff_std = sd(2);
    out.flatness_mean = sums[3]/count; out.flatness_std = sd(3);
    for (double v : cep) out.mfcc_mean.push_back(float(v/count));
    double cs = std::accumulate(chroma.begin(), chroma.end(), 0.0);
    double bs = std::accumulate(bands.begin(), bands.end(), 0.0);
    for (double v : chroma) out.chroma.push_back(cs ? float(v/cs) : 0);
    for (double v : bands) out.band_energy.push_back(bs ? float(v/bs) : 0);
    return out;
}
