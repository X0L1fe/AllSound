#pragma once
#include <vector>
using namespace std;

struct AudioFeatures {
    vector<float> mfcc_mean, chroma, band_energy;
    float tempo_confidence = 0;
    float duration_seconds = 0, rms_dynamic_range = 0, bar_phase_confidence = 0;
    vector<float> tempo_candidates;
    vector<float> local_tempo_times, local_tempos, local_tempo_confidence;
    float bpm = 0;
    float energy = 0;
    vector<float> energy_curve;
    int period = 0;       // отсчет между ударами

    vector<float> onset;
    vector<bool> silence;
    vector<float> beats;      // времена всех ударов (в секундах)
    vector<float> downbeats;  // времена ударов, начинающих такт
    vector<float> downbeat_confidence; // уверенность каждого downbeat
    vector<int> bar_index;    // номер такта для каждого downbeat
    vector<int> phrase_index; // номер фразы (каждые 16 тактов)

    /* --- Расширенные ритмические и энергетические признаки --- */
    vector<float> beat_onset_strength;   // onset в моментах ударов
    vector<float> beat_energy_strength;  // energy_curve в моментах ударов
    float beat_onset_mean = 0;           // среднее значение onset на ударах
    float beat_onset_std = 0;            // стандартное отклонение onset на ударах
    float beat_energy_mean = 0;          // среднее значение energy_curve на ударах
    float beat_energy_std = 0;           // стандартное отклонение energy_curve на ударах
    float ibi_mean = 0;                  // средний интервал между ударами (сек)
    float ibi_std = 0;                   // стандартное отклонение интервалов между ударами
    float spectral_flux_mean = 0;        // среднее спектрального потока (разность энерг_кривой)
    float spectral_flux_std = 0;         // стандартное отклонение спектрального потока
    float zero_crossing_rate = 0;        // отношение нулевых переходов к длине сигнала
    float onset_energy_corr = 0;         // корреляция Пирсона между onset и energy_curve

    /* --- Сегментные признаки (среднее по сегментам) --- */
    // Среднее значение энергетической кривой на каждом из 100 равных сегментах трека
    vector<float> energy_curve_segment_means;
    // Среднее значение кривой onset на каждом из 100 равных сегментах трека
    vector<float> onset_curve_segment_means;
    // Среднее значение beat_onset_strength на каждом из 100 равных сегментах трека
    vector<float> beat_onset_strength_segment_means;
    // Среднее значение beat_energy_strength на каждом из 100 равных сегментах трека
    vector<float> beat_energy_strength_segment_means;
    // Среднее значение spectral_flux на каждом из 100 равных сегментах трека
    vector<float> spectral_flux_segment_means;

    /* --- Спектральные признаки (среднее и стандартное отклонение по фреймам) --- */
    float spectral_centroid_mean = 0;
    float spectral_centroid_std = 0;
    float spectral_bandwidth_mean = 0;
    float spectral_bandwidth_std = 0;
    float spectral_rolloff_mean = 0;
    float spectral_rolloff_std = 0;
    float spectral_flatness_mean = 0;
    float spectral_flatness_std = 0;
};
