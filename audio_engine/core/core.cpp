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

extern "C" {

// --- RESAMPLE TO FIXED SIZE ---
vector<float> resample_fixed(const vector<float>& v, int target_size) {
    vector<float> out(target_size);

    if (v.empty()) return out;

    float scale = (float)(v.size() - 1) / (target_size - 1);

    for (int i = 0; i < target_size; i++) {
        float pos = i * scale;
        int left = (int)pos;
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
EXPORT int get_features(const char* file_path, char* out_json_buffer, int max_len) {
    printf("get_features: decoding %s\n", file_path);
    AudioBuffer buffer = AudioDecoder::decode(file_path);
    printf("Decoded %zu samples, sampleRate=%d\n", buffer.samples.size(), buffer.sampleRate);

    printf("Extracting features...\n");
    AudioFeatures f = FeatureExtractor::extract(buffer);

    printf("Extraction done. bpm=%f, energy=%f, period=%d\n", f.bpm, f.energy, f.period);

    // JSON
    printf("Creating JSON...\n");
    json J;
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

    // --- Сегментные признаки ---
    J["energy_curve_segment_means"] = f.energy_curve_segment_means;
    J["onset_curve_segment_means"] = f.onset_curve_segment_means;
    J["beat_onset_strength_segment_means"] = f.beat_onset_strength_segment_means;
    J["beat_energy_strength_segment_means"] = f.beat_energy_strength_segment_means;
    J["spectral_flux_segment_means"] = f.spectral_flux_segment_means;

    // --- ML FEATURES ---
    auto onset_resampled = resample_fixed(f.onset, 512);
    auto onset_q = quantize(onset_resampled);

    J["onset"] = onset_q;

    // energy curve
    auto energy_resampled = resample_fixed(f.energy_curve, 512);
    auto energy_q = quantize(energy_resampled);
    J["energy_curve"] = energy_q;

    // пустые
    J["downbeats"] = f.downbeats;
    J["bars"] = f.bar_index;
    J["phrases"] = f.phrase_index;
    // Можно добавить размер onset: J["onset_length"] = f.onset.size();

    string json_str = J.dump();
    printf("JSON length = %zu, max_len = %d\n", json_str.size(), max_len);
    if ((int)json_str.size() >= max_len) {
        printf("JSON too big, returning -1\n");
        return -1;
    }
    memcpy(out_json_buffer, json_str.c_str(), json_str.size()+1);
    return (int)json_str.size();
}

}