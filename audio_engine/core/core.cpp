#include <iostream>
#include "core/feature_extractor.h"
#include "../decoder/audio_decoder.h"
#include <nlohmann/json.hpp>

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif

using json = nlohmann::json;
using namespace std;

// --- RESAMPLE TO FIXED SIZE ---
vector<float> resample_fixed(const vector<float>& v, int target_size) {
    vector<float> out(target_size);

    if (v.empty() || target_size <= 0) return out;
    if (target_size == 1) { out[0] = v.front(); return out; }

    float scale = (float)(v.size() - 1) / (target_size - 1);

    for (int i = 0; i < target_size; i++) {
        float pos = i * scale;
        int left = min((int)pos, (int)v.size() - 1);
        int right = min(left + 1, (int)v.size() - 1);
        float frac = pos - left;

        out[i] = v[left] * (1 - frac) + v[right] * frac;
    }

    return out;
}

// --- QUANTIZE FLOAT → UINT8 ---
vector<uint8_t> quantize(const vector<float>& v) {
    vector<uint8_t> out;
    out.reserve(v.size());

    for (float x : v) {
        float clamped = max(0.0f, min(1.0f, x));
        out.push_back((uint8_t)(clamped * 255.0f));
    }

    return out;
}

// get_features в JSON (все данные DSP )
// out_json_buffer - указатель на буфер для JSON, max_len - размер буфера
// Возвращает фактическую длину JSON (или -1 при ошибке)
extern "C" EXPORT int get_features(const char* file_path, char* out_json_buffer, int max_len) {
    if (!file_path || !out_json_buffer || max_len <= 0) return -1;
    try {
        printf("get_features: file=%s\n", file_path);
        AudioBuffer buffer = AudioDecoder::decode(file_path);
        printf("decode done: samples=%zu, sr=%d\n", buffer.samples.size(), buffer.sampleRate);
        if (buffer.samples.empty()) return -1;
        AudioFeatures f = FeatureExtractor::extract(buffer);
        printf("extract done: bpm=%.1f, beats=%zu\n", f.bpm, f.beats.size());

    // JSON
    json J;
    J["schema_version"] = 2;
    J["mfcc_mean"] = f.mfcc_mean;
    J["chroma"] = f.chroma;
    J["band_energy"] = f.band_energy;
    J["tempo_confidence"] = f.tempo_confidence;
    J["duration_seconds"] = f.duration_seconds;
    J["rms_dynamic_range"] = f.rms_dynamic_range;
    J["bar_phase_confidence"] = f.bar_phase_confidence;
    J["tempo_candidates"] = f.tempo_candidates;
    J["local_tempo_times"] = f.local_tempo_times;
    J["local_tempos"] = f.local_tempos;
    J["local_tempo_confidence"] = f.local_tempo_confidence;
    J["bpm"] = f.bpm;
    J["energy"] = f.energy;
    J["period"] = f.period;
    J["beats"] = f.beats;

    // --- Расширенные признаки ---
    J["beat_onset_strength"] = f.beat_onset_strength;
    J["beat_energy_strength"] = f.beat_energy_strength;
    J["beat_onset_mean"] = f.beat_onset_mean;
    J["beat_onset_std"] = f.beat_onset_std;
    J["beat_energy_mean"] = f.beat_energy_mean;
    J["beat_energy_std"] = f.beat_energy_std;
    J["ibi_mean"] = f.ibi_mean;
    J["ibi_std"] = f.ibi_std;
    J["spectral_flux_mean"] = f.spectral_flux_mean;
    J["spectral_flux_std"] = f.spectral_flux_std;
    J["zero_crossing_rate"] = f.zero_crossing_rate;
    J["onset_energy_corr"] = f.onset_energy_corr;
    J["spectral_centroid_mean"] = f.spectral_centroid_mean;
    J["spectral_centroid_std"] = f.spectral_centroid_std;
    J["spectral_bandwidth_mean"] = f.spectral_bandwidth_mean;
    J["spectral_bandwidth_std"] = f.spectral_bandwidth_std;
    J["spectral_rolloff_mean"] = f.spectral_rolloff_mean;
    J["spectral_rolloff_std"] = f.spectral_rolloff_std;
    J["spectral_flatness_mean"] = f.spectral_flatness_mean;
    J["spectral_flatness_std"] = f.spectral_flatness_std;

    // TODO: Пока что закоментить тк избыточные данные
    // --- Сегментные признаки ---
    // J["energy_curve_segment_means"] = f.energy_curve_segment_means;
    // J["onset_curve_segment_means"] = f.onset_curve_segment_means;
    // J["beat_onset_strength_segment_means"] = f.beat_onset_strength_segment_means;
    // J["beat_energy_strength_segment_means"] = f.beat_energy_strength_segment_means;
    // J["spectral_flux_segment_means"] = f.spectral_flux_segment_means;

    // --- ML FEATURES ---
    auto onset_resampled = resample_fixed(f.onset, 512);
    auto onset_q = quantize(onset_resampled);

    J["onset"] = onset_q;

    // energy curve
    auto energy_resampled = resample_fixed(f.energy_curve, 512);
    float energy_scale = 0;
    for (float v : f.energy_curve) energy_scale = max(energy_scale, v);
    if (energy_scale > 0) for (float& v : energy_resampled) v /= energy_scale;
    J["energy_curve_scale"] = energy_scale;
    auto energy_q = quantize(energy_resampled);
    J["energy_curve"] = energy_q;

    // пустые
    J["downbeats"] = f.downbeats;
    J["bars"] = f.bar_index;
    J["phrases"] = f.phrase_index;
    // Можно добавить размер onset: J["onset_length"] = f.onset.size();

    string json_str = J.dump();
    if ((int)json_str.size() >= max_len) {
        return -1;
    }
    memcpy(out_json_buffer, json_str.c_str(), json_str.size()+1);
    return (int)json_str.size();
    } catch (...) { return -1; }
}
