#include "feature_extractor.h"
#include "dsp/energy.h"
#include "dsp/silence.h"

#include "dsp/onset/onset.h"
#include "dsp/tempo/bpm.h"
#include "dsp/beat/beat.h"
#include <audio_features.h>
#include "dsp/rhythm/kick/kick.h"
#include "dsp/fft.h"
#include "dsp/spectral_analysis.h"
#include "dsp/tempo/tempo_estimate.h"
#include <numeric>
#include <cmath>
#include <algorithm>

// Вспомогательная функция для санитизации float значений (замена NaN/Inf на 0)
inline float sanitize(float v) {
    return std::isfinite(v) ? v : 0.0f;
}

// Санитизация вектора float (in-place)
inline void sanitize_vector(std::vector<float>& vec) {
    for (float& v : vec) {
        if (!std::isfinite(v)) v = 0.0f;
    }
}


AudioFeatures FeatureExtractor::extract(const AudioBuffer& buffer) {
    AudioFeatures f;

    //printf("Start extract\n");

    f.energy = compute_energy(buffer);
    if (buffer.sampleRate > 0) f.duration_seconds = float(double(buffer.samples.size()) / buffer.sampleRate);
    //printf("Energy done\n");

    f.energy_curve = compute_short_time_energy(buffer, 2048);
    if (!f.energy_curve.empty()) {
        auto sorted = f.energy_curve;
        std::sort(sorted.begin(), sorted.end());
        f.rms_dynamic_range = sorted[size_t(0.95 * (sorted.size()-1))] -
                              sorted[size_t(0.05 * (sorted.size()-1))];
    }
    //printf("Energy curve done\n");

    auto spectrum = analyze_spectrum(buffer);
    f.onset = spectrum.onset;
    f.energy_curve.resize(f.onset.size());
    f.mfcc_mean = spectrum.mfcc_mean;
    f.chroma = spectrum.chroma;
    f.band_energy = spectrum.band_energy;
    //printf("Onset done\n");
    
    auto tempo = estimate_tempo(f.onset, buffer.sampleRate, 512);
    f.bpm = tempo.bpm;
    f.tempo_confidence = tempo.confidence;
    f.tempo_candidates = tempo.candidates;
    // Eight-second windows, four-second stride.
    if (buffer.sampleRate > 0) {
        size_t window = size_t(8.0 * buffer.sampleRate / 512);
        size_t stride = std::max<size_t>(1, window / 2);
        for (size_t i = 0; i + window <= f.onset.size(); i += stride) {
            std::vector<float> part(f.onset.begin() + i, f.onset.begin() + i + window);
            auto local = estimate_tempo(part, buffer.sampleRate, 512);
            f.local_tempo_times.push_back(float((i + window / 2) * 512.0 / buffer.sampleRate));
            f.local_tempos.push_back(local.bpm);
            f.local_tempo_confidence.push_back(local.confidence);
        }
    }
    //printf("BPM done\n");

    f.period = autocorrelation(f.onset);
    //printf("Autocorr done\n");

    auto peaks = detect_peaks(f.onset);

    float phase = estimate_phase(
        peaks,
        f.bpm,
        buffer.sampleRate,
        512
    );

    // --- GRID ---
    auto grid = build_beat_grid(
        f.bpm,
        phase,
        f.onset.size(),
        buffer.sampleRate,
        512
    );
    if (!grid.empty() && f.bpm > 0) {
        float t = grid.front();
        grid.clear();
        while (t * buffer.sampleRate / 512 < f.onset.size()) {
            grid.push_back(t);
            float bpm = f.bpm;
            if (!f.local_tempos.empty()) {
                size_t nearest = 0;
                for (size_t j = 1; j < f.local_tempos.size(); ++j)
                    if (fabs(f.local_tempo_times[j] - t) < fabs(f.local_tempo_times[nearest] - t)) nearest = j;
                float local = f.local_tempos[nearest];
                if (f.local_tempo_confidence[nearest] >= 0.5f && local >= 0.8f * f.bpm && local <= 1.25f * f.bpm)
                    bpm = local;
            }
            t += 60.0f / bpm;
        }
    }

    // --- KICKS ---
    vector<float> kicks;
    float bass_peak = 0;
    for (float v : spectrum.bass_onset) bass_peak = max(bass_peak, v);
    for (size_t i = 1; i + 1 < spectrum.bass_onset.size(); ++i) {
        float v = spectrum.bass_onset[i];
        if (v > 0.3f * bass_peak && v > spectrum.bass_onset[i-1] && v >= spectrum.bass_onset[i+1])
            kicks.push_back(float(i * 512) / buffer.sampleRate);
    }

    // --- ALIGN (snap grid → kicks) ---
    vector<float> aligned;

    for (float g : grid) {
        float best = g;
        float minDist = 0.05f; // 50 ms tolerance

        for (float k : kicks) {
            float d = fabs(k - g);
            if (d < minDist) {
                minDist = d;
                best = k;
            }
        }

        aligned.push_back(best);
    }

    // --- CLEAN BEATS ---
    vector<float> clean;

    float expected = f.bpm > 0 ? 60.0f / f.bpm : 0;

    if (!aligned.empty()) {
        clean.push_back(aligned[0]);
        float last_accepted = aligned[0];

        for (size_t i = 1; i < aligned.size(); i++) {
            float diff = aligned[i] - last_accepted;

            // фильтр по допустимому интервалу (от последней принятой точки)
            if (diff > expected * 0.6f && diff < expected * 1.4f) {
                clean.push_back(aligned[i]);
                last_accepted = aligned[i];
            }
        }
    }

    f.beats = clean;

    // Estimate bar phase under a four-beat meter assumption.
    if (f.beats.size() >= 16) {
        float accent[4] = {};
        int counts[4] = {};
        for (size_t i = 0; i < f.beats.size(); ++i) {
            size_t frame = size_t(std::round(f.beats[i] * buffer.sampleRate / 512));
            if (frame < spectrum.bass_onset.size()) {
                accent[i % 4] += spectrum.bass_onset[frame];
                ++counts[i % 4];
            }
        }
        for (int j = 0; j < 4; ++j) if (counts[j]) accent[j] /= counts[j];
        int best = int(std::max_element(accent, accent + 4) - accent);
        float other = 0;
        for (int j = 0; j < 4; ++j) if (j != best) other = std::max(other, accent[j]);
        if (accent[best] > 0 && accent[best] > 1.35f * other) {
            f.bar_phase_confidence = 1.0f - other / accent[best];
            for (size_t i = best; i < f.beats.size(); i += 4) {
                f.downbeats.push_back(f.beats[i]);
                f.bar_index.push_back(int(f.bar_index.size()));
            }
        }
    }

    // --- Расчет расширенных признаков для ML ---
    const int hop = 512;
    const int sampleRate = buffer.sampleRate;

    // Выравниваем времена ударов под индексы фреймов onset/energy_curve
    // Проверяем, что onset_envelope начинается с первого фрейма (смещение 0) для упрощения
    std::vector<float> beat_onset_strength;
    std::vector<float> beat_energy_strength;
    beat_onset_strength.reserve(f.beats.size());
    beat_energy_strength.reserve(f.beats.size());

    for (float t : f.beats) {
        // Переводим время в секунды в индекс фрейма (с шагом hop)
        int frame_index = static_cast<int>(std::round(t * sampleRate / hop));
        if (frame_index >= 0 && frame_index < static_cast<int>(f.onset.size())) {
            beat_onset_strength.push_back(f.onset[frame_index]);
            beat_energy_strength.push_back(f.energy_curve[frame_index]);
        }
    }

    // Сохраняем вычисленные вектора в структуру
    f.beat_onset_strength = beat_onset_strength;
    f.beat_energy_strength = beat_energy_strength;

    // --- Сегментные признаки (среднее по 100 сегментам) ---
    // Вспомогательная лямбда для вычисления средних по сегментам
    auto compute_segment_means = [](const std::vector<float>& input, std::vector<float>& output) {
        output.clear();
        if (input.empty()) return;
        const int num_segments = 100;
        const size_t n = input.size();
        const size_t segment_size = n / num_segments;
        const size_t remainder = n % num_segments;
        size_t start = 0;
        for (int i = 0; i < num_segments; ++i) {
            size_t current_segment_size = segment_size + (i < remainder ? 1 : 0);
            if (current_segment_size == 0) {
                output.push_back(0.0f);
                continue;
            }
            float sum = 0.0f;
            for (size_t j = start; j < start + current_segment_size; ++j) {
                sum += input[j];
            }
            output.push_back(sum / current_segment_size);
            start += current_segment_size;
        }
    };

    // Energy curve
    compute_segment_means(f.energy_curve, f.energy_curve_segment_means);
    // Onset
    compute_segment_means(f.onset, f.onset_curve_segment_means);
    // Beat onset strength
    compute_segment_means(beat_onset_strength, f.beat_onset_strength_segment_means);
    // Beat energy strength
    compute_segment_means(beat_energy_strength, f.beat_energy_strength_segment_means);

    // Среднее и стандартное отклонение onset на ударах
    if (!beat_onset_strength.empty()) {
        float sum = std::accumulate(beat_onset_strength.begin(), beat_onset_strength.end(), 0.0f);
        f.beat_onset_mean = sum / beat_onset_strength.size();
        float sq_sum = std::inner_product(beat_onset_strength.begin(), beat_onset_strength.end(), beat_onset_strength.begin(), 0.0f);
        f.beat_onset_std = std::sqrt(sq_sum / beat_onset_strength.size() - f.beat_onset_mean * f.beat_onset_mean);
    }

    // Среднее и стандартное отклонение energy_curve на ударах
    if (!beat_energy_strength.empty()) {
        float sum = std::accumulate(beat_energy_strength.begin(), beat_energy_strength.end(), 0.0f);
        f.beat_energy_mean = sum / beat_energy_strength.size();
        float sq_sum = std::inner_product(beat_energy_strength.begin(), beat_energy_strength.end(), beat_energy_strength.begin(), 0.0f);
        f.beat_energy_std = std::sqrt(sq_sum / beat_energy_strength.size() - f.beat_energy_mean * f.beat_energy_mean);
    }

    // Интервалы между ударами (IBI) и их статистика
    if (f.beats.size() >= 2) {
        std::vector<float> ibi;
        ibi.reserve(f.beats.size() - 1);
        for (size_t i = 1; i < f.beats.size(); ++i) {
            ibi.push_back(f.beats[i] - f.beats[i - 1]);
        }
        float sum = std::accumulate(ibi.begin(), ibi.end(), 0.0f);
        f.ibi_mean = sum / ibi.size();
        float sq_sum = std::inner_product(ibi.begin(), ibi.end(), ibi.begin(), 0.0f);
        f.ibi_std = std::sqrt(sq_sum / ibi.size() - f.ibi_mean * f.ibi_mean);
    }

    if (!spectrum.flux.empty()) {
        double sum = 0, sq = 0;
        for (float v : spectrum.flux) { sum += v; sq += double(v) * v; }
        double mean = sum / spectrum.flux.size();
        f.spectral_flux_mean = float(mean);
        f.spectral_flux_std = float(sqrt(max(0.0, sq / spectrum.flux.size() - mean * mean)));
    }

    // Нулевой перепад rate (zero crossing rate) из сырых сэмплов
    if (buffer.samples.size() >= 2) {
        size_t zc = 0;
        for (size_t i = 0; i + 1 < buffer.samples.size(); ++i) {
            if (buffer.samples[i] * buffer.samples[i + 1] < 0.0f) {
                ++zc;
            }
        }
        f.zero_crossing_rate = static_cast<float>(zc) / static_cast<float>(buffer.samples.size() - 1);
    }

    // Корреляция Пирсона между onset и energy_curve
    if (f.onset.size() == f.energy_curve.size() && !f.onset.empty()) {
        float sum_onset = std::accumulate(f.onset.begin(), f.onset.end(), 0.0f);
        float sum_energy = std::accumulate(f.energy_curve.begin(), f.energy_curve.end(), 0.0f);
        float mean_onset = sum_onset / f.onset.size();
        float mean_energy = sum_energy / f.energy_curve.size();

        float cov = 0.0f;
        float var_onset = 0.0f;
        float var_energy = 0.0f;
        for (size_t i = 0; i < f.onset.size(); ++i) {
            float diff_onset = f.onset[i] - mean_onset;
            float diff_energy = f.energy_curve[i] - mean_energy;
            cov += diff_onset * diff_energy;
            var_onset += diff_onset * diff_onset;
            var_energy += diff_energy * diff_energy;
        }
        if (var_onset > 0.0f && var_energy > 0.0f) {
            f.onset_energy_corr = cov / std::sqrt(var_onset * var_energy);
        } else {
            f.onset_energy_corr = 0.0f;
        }
    }

    f.spectral_centroid_mean = sanitize(spectrum.centroid_mean);
    f.spectral_centroid_std = sanitize(spectrum.centroid_std);
    f.spectral_bandwidth_mean = sanitize(spectrum.bandwidth_mean);
    f.spectral_bandwidth_std = sanitize(spectrum.bandwidth_std);
    f.spectral_rolloff_mean = sanitize(spectrum.rolloff_mean);
    f.spectral_rolloff_std = sanitize(spectrum.rolloff_std);
    f.spectral_flatness_mean = sanitize(spectrum.flatness_mean);
    f.spectral_flatness_std = sanitize(spectrum.flatness_std);

    // Sanitize all computed scalar features
    f.energy = sanitize(f.energy);
    f.duration_seconds = sanitize(f.duration_seconds);
    f.rms_dynamic_range = sanitize(f.rms_dynamic_range);
    f.bpm = sanitize(f.bpm);
    f.tempo_confidence = sanitize(f.tempo_confidence);
    f.period = f.period; // int, no sanitize needed
    f.bar_phase_confidence = sanitize(f.bar_phase_confidence);
    f.beat_onset_mean = sanitize(f.beat_onset_mean);
    f.beat_onset_std = sanitize(f.beat_onset_std);
    f.beat_energy_mean = sanitize(f.beat_energy_mean);
    f.beat_energy_std = sanitize(f.beat_energy_std);
    f.ibi_mean = sanitize(f.ibi_mean);
    f.ibi_std = sanitize(f.ibi_std);
    f.spectral_flux_mean = sanitize(f.spectral_flux_mean);
    f.spectral_flux_std = sanitize(f.spectral_flux_std);
    f.zero_crossing_rate = sanitize(f.zero_crossing_rate);
    f.onset_energy_corr = sanitize(f.onset_energy_corr);

    // Sanitize all vector features
    sanitize_vector(f.mfcc_mean);
    sanitize_vector(f.chroma);
    sanitize_vector(f.band_energy);
    sanitize_vector(f.tempo_candidates);
    sanitize_vector(f.local_tempo_times);
    sanitize_vector(f.local_tempos);
    sanitize_vector(f.local_tempo_confidence);
    sanitize_vector(f.energy_curve);
    sanitize_vector(f.onset);
    sanitize_vector(f.beats);
    sanitize_vector(f.downbeats);
    sanitize_vector(f.downbeat_confidence);
    sanitize_vector(f.beat_onset_strength);
    sanitize_vector(f.beat_energy_strength);
    sanitize_vector(f.energy_curve_segment_means);
    sanitize_vector(f.onset_curve_segment_means);
    sanitize_vector(f.beat_onset_strength_segment_means);
    sanitize_vector(f.beat_energy_strength_segment_means);
    sanitize_vector(f.spectral_flux_segment_means);

    return f;
}
