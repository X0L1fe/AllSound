#include "feature_extractor.h"
#include "dsp/energy.h"
#include "dsp/silence.h"

#include "dsp/onset/onset.h"
#include "dsp/tempo/bpm.h"
#include "dsp/beat/beat.h"
#include <audio_features.h>
#include "dsp/rhythm/kick/kick.h"
#include "dsp/fft.h"
#include <numeric>
#include <cmath>


AudioFeatures FeatureExtractor::extract(const AudioBuffer& buffer) {
    AudioFeatures f;

    //printf("Start extract\n");

    f.energy = compute_energy(buffer);
    //printf("Energy done\n");

    f.energy_curve = compute_short_time_energy(buffer);
    //printf("Energy curve done\n");

    f.onset = compute_onset_envelope(buffer);
    //printf("Onset done\n");
    
    f.bpm = detect_bpm(f.onset, buffer.sampleRate, 512);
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

    // --- KICKS ---
    auto kicks = detect_kicks(buffer);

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

    float expected = 60.0f / f.bpm;

    for (size_t i = 1; i < aligned.size(); i++) {
        float diff = aligned[i] - aligned[i - 1];

        // фильтр по допустимому интервалу
        if (diff > expected * 0.6f && diff < expected * 1.4f) {
            clean.push_back(aligned[i]);
        }
    }

    // восстановим первый бит
    if (!aligned.empty())
        clean.insert(clean.begin(), aligned[0]);

    f.beats = clean;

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

    // Спектральный поток (разность соседних значений energy_curve)
    if (f.energy_curve.size() >= 2) {
        std::vector<float> flux;
        flux.reserve(f.energy_curve.size() - 1);
        for (size_t i = 0; i + 1 < f.energy_curve.size(); ++i) {
            flux.push_back(std::abs(f.energy_curve[i + 1] - f.energy_curve[i]));
        }
        float sum = std::accumulate(flux.begin(), flux.end(), 0.0f);
        f.spectral_flux_mean = sum / flux.size();
        float sq_sum = std::inner_product(flux.begin(), flux.end(), flux.begin(), 0.0f);
        f.spectral_flux_std = std::sqrt(sq_sum / flux.size() - f.spectral_flux_mean * f.spectral_flux_mean);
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

    // --- Спектральные признаки (центр спектра, ширина, срезанный порог, плоскость) ---
    const int fft_size = 1024;
    const int hop_size = 512;
    const size_t num_frames = (buffer.samples.size() >= fft_size) ?
                              (buffer.samples.size() - fft_size) / hop_size + 1 : 0;

    // Предвычислим частоты для бинов [0, fft_size/2]
    std::vector<float> freq_bins;
    freq_bins.reserve(fft_size/2 + 1);
    for (int k = 0; k <= fft_size/2; ++k) {
        freq_bins.push_back(static_cast<float>(k) * static_cast<float>(sampleRate) / static_cast<float>(fft_size));
    }

    // Накопители для среднего и стандартного отклонения
    double sum_centroid = 0.0, sum_centroid_sq = 0.0;
    double sum_bandwidth = 0.0, sum_bandwidth_sq = 0.0;
    double sum_rolloff = 0.0, sum_rolloff_sq = 0.0;
    double sum_flatness = 0.0, sum_flatness_sq = 0.0;
    size_t valid_frames = 0;

    // Окно Ханна
    std::vector<float> hann_window(fft_size);
    for (int i = 0; i < fft_size; ++i) {
        hann_window[i] = 0.5f * (1.0f - cos(2.0f * M_PI * i / (fft_size - 1)));
    }

    for (size_t frame_idx = 0; frame_idx < num_frames; ++frame_idx) {
        size_t start = frame_idx * hop_size;
        // Извлекаем фрейм и применяем окно
        std::vector<std::complex<double>> fft_data(fft_size);
        for (int i = 0; i < fft_size; ++i) {
            float sample = buffer.samples[start + i];
            fft_data[i] = std::complex<double>(sample * hann_window[i], 0.0);
        }

        // Выполняем FFT
        audio_engine::fft(fft_data);

        // Вычисляем амплитудный спектр (только положительные частоты)
        std::vector<float> magnitude;
        magnitude.reserve(fft_size/2 + 1);
        float sum_mag = 0.0f;
        float sum_mag_log = 0.0f; // для плоскости
        for (int k = 0; k <= fft_size/2; ++k) {
            float mag = std::abs(fft_data[k]);
            magnitude.push_back(mag);
            sum_mag += mag;
            if (mag > 1e-10f) { // избегаем log(0)
                sum_mag_log += log(mag);
            } else {
                sum_mag_log += log(1e-10f);
            }
        }

        if (sum_mag > 0.0f) {
            // Спектральный centroid
            float centroid = 0.0f;
            for (int k = 0; k <= fft_size/2; ++k) {
                centroid += magnitude[k] * freq_bins[k];
            }
            centroid /= sum_mag;

            // Спектральная ширина
            float bandwidth = 0.0f;
            for (int k = 0; k <= fft_size/2; ++k) {
                float diff = freq_bins[k] - centroid;
                bandwidth += magnitude[k] * diff * diff;
            }
            bandwidth = std::sqrt(bandwidth / sum_mag);

            // Спектральный rolloff (85%)
            float cumulative = 0.0f;
            float rolloff_freq = 0.0f;
            const float threshold = 0.85f * sum_mag;
            for (int k = 0; k <= fft_size/2; ++k) {
                cumulative += magnitude[k];
                if (cumulative >= threshold) {
                    rolloff_freq = freq_bins[k];
                    break;
                }
            }

            // Спектральная плоскость
            float geometric_mean = exp(sum_mag_log / (fft_size/2 + 1));
            float arithmetic_mean = sum_mag / (fft_size/2 + 1);
            float flatness = geometric_mean / arithmetic_mean;

            // Накопление
            sum_centroid += centroid;
            sum_centroid_sq += centroid * centroid;
            sum_bandwidth += bandwidth;
            sum_bandwidth_sq += bandwidth * bandwidth;
            sum_rolloff += rolloff_freq;
            sum_rolloff_sq += rolloff_freq * rolloff_freq;
            sum_flatness += flatness;
            sum_flatness_sq += flatness * flatness;
            ++valid_frames;
        }
    }

    if (valid_frames > 0) {
        f.spectral_centroid_mean = static_cast<float>(sum_centroid / valid_frames);
        f.spectral_centroid_std = static_cast<float>(std::sqrt(sum_centroid_sq / valid_frames -
                                                              (sum_centroid / valid_frames) * (sum_centroid / valid_frames)));
        f.spectral_bandwidth_mean = static_cast<float>(sum_bandwidth / valid_frames);
        f.spectral_bandwidth_std = static_cast<float>(std::sqrt(sum_bandwidth_sq / valid_frames -
                                                                (sum_bandwidth / valid_frames) * (sum_bandwidth / valid_frames)));
        f.spectral_rolloff_mean = static_cast<float>(sum_rolloff / valid_frames);
        f.spectral_rolloff_std = static_cast<float>(std::sqrt(sum_rolloff_sq / valid_frames -
                                                              (sum_rolloff / valid_frames) * (sum_rolloff / valid_frames)));
        f.spectral_flatness_mean = static_cast<float>(sum_flatness / valid_frames);
        f.spectral_flatness_std = static_cast<float>(std::sqrt(sum_flatness_sq / valid_frames -
                                                               (sum_flatness / valid_frames) * (sum_flatness / valid_frames)));
    } else {
        // Если нет валидных фреймов, оставляем нули
        f.spectral_centroid_mean = 0;
        f.spectral_centroid_std = 0;
        f.spectral_bandwidth_mean = 0;
        f.spectral_bandwidth_std = 0;
        f.spectral_rolloff_mean = 0;
        f.spectral_rolloff_std = 0;
        f.spectral_flatness_mean = 0;
        f.spectral_flatness_std = 0;
    }

    // ML будет делать это на backend
    f.downbeats.clear();
    f.bar_index.clear();
    f.phrase_index.clear();

    return f;
}