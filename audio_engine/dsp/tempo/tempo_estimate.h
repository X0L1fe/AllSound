#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct TempoEstimate {
    float bpm = 0, confidence = 0;
    std::vector<float> candidates;
};

inline TempoEstimate estimate_tempo(const std::vector<float>& onset, int sr, int hop) {
    TempoEstimate result;
    if (sr <= 0 || hop <= 0 || onset.size() < 4) return result;
    int lo = std::max(1, int(std::floor(60.0 * sr / (220 * hop))));
    int hi = int(std::ceil(60.0 * sr / (40 * hop)));
    if (onset.size() <= size_t(lo + 1)) return result;
    hi = std::min(hi, int(onset.size() - 1));
    std::vector<double> scores(hi + 1);
    for (int lag = lo; lag <= hi; ++lag) {
        double xy = 0, xx = 0, yy = 0;
        for (size_t i = lag; i < onset.size(); ++i) {
            double x = onset[i], y = onset[i-lag];
            xy += x*y; xx += x*x; yy += y*y;
        }
        scores[lag] = xx > 0 && yy > 0 ? xy / std::sqrt(xx*yy) : 0;
    }
    std::vector<int> peaks;
    for (int i = lo; i <= hi; ++i)
        if (scores[i] > 0 && scores[i] >= scores[i-1] &&
            (i == hi || scores[i] > scores[i+1])) peaks.push_back(i);
    std::sort(peaks.begin(), peaks.end(), [&](int a, int b) { return scores[a] > scores[b]; });
    for (int lag : peaks) {
        double refined = lag;
        if (lag > lo && lag < hi) {
            double den = scores[lag-1] - 2*scores[lag] + scores[lag+1];
            if (std::abs(den) > 1e-9)
                refined += std::clamp(0.5 * (scores[lag-1]-scores[lag+1])/den, -0.5, 0.5);
        }
        result.candidates.push_back(float(60.0 * sr / (hop * refined)));
        if (result.candidates.size() == 3) break;
    }
    if (!peaks.empty()) {
        result.bpm = result.candidates.front();
        result.confidence = float(std::clamp(scores[peaks.front()], 0.0, 1.0));
    }
    return result;
}
