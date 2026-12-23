import numpy as np
import ctypes
import json
import os

# --- 1. Низкоуровневая работа с DLL  ---
BASE_DIR = os.path.dirname(__file__)

DLL_PATH = os.environ.get("AUDIO_ENGINE_DLL") or os.path.abspath(
    os.path.join(BASE_DIR, "../../../../audio_engine/build/Debug/audio_engine.dll")  # или .so
)

lib = ctypes.CDLL(DLL_PATH)

lib.get_features.argtypes = [
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_int
    ]

lib.get_features.restype = ctypes.c_int

def load_raw_from_cpp(file_path: str) -> dict:
    """
    Вызывает audio_engine.dll и возвращает сырые признаки в виде словаря.
    """
    buffer_size = 1024 * 1024
    buffer = ctypes.create_string_buffer(buffer_size)

    result = lib.get_features(
        file_path.encode("utf-8"),
        buffer,
        buffer_size
    )

    if result < 0:
        raise RuntimeError("audio_engine failed")

    json_str = buffer.value.decode('utf-8')

    return json.loads(json_str)

# --- 2. Функция извлечения ML-признаков ---

def extract_ml_features(data: dict) -> dict:
    onset = np.array(data["onset"])
    beats = np.array(data["beats"])

    # --- ONSET FEATURES ---
    onset_mean = float(np.mean(onset))
    onset_std = float(np.std(onset))
    onset_max = float(np.max(onset))

    # --- ENERGY CURVE ---
    # energy_curve comes as quantized uint8 array (0-255), need to dequantize to float [0,1]
    energy_curve_q = np.array(data["energy_curve"], dtype=np.float32)
    energy_curve = energy_curve_q / 255.0

    energy_mean = float(np.mean(energy_curve))
    energy_std = float(np.std(energy_curve))

    # --- RHYTHM ---
    if len(beats) > 1:
        intervals = np.diff(beats)
        tempo_var = float(np.std(intervals))
        tempo_mean = float(np.mean(intervals))
    else:
        tempo_var = 0.0
        tempo_mean = 0.0

    # --- STRUCTURE ---
    beat_density = len(beats)
    duration_seconds = float(data.get("duration_seconds", 0.0))
    beat_density_per_sec = beat_density / duration_seconds if duration_seconds > 0 else 0.0

    # --- LOCAL TEMPO AGGREGATION (NEW) ---
    local_tempos = data.get("local_tempos", [])
    local_tempo_times = data.get("local_tempo_times", [])
    local_tempo_confidence = data.get("local_tempo_confidence", [])
    if local_tempos:
        lt = np.array(local_tempos, dtype=np.float32)
        local_tempo_mean = float(np.mean(lt))
        local_tempo_std = float(np.std(lt))
        local_tempo_cv = local_tempo_std / local_tempo_mean if local_tempo_mean > 0 else 0.0
        local_tempo_min = float(np.min(lt))
        local_tempo_max = float(np.max(lt))
    else:
        local_tempo_mean = local_tempo_std = local_tempo_cv = local_tempo_min = local_tempo_max = 0.0

    # --- BEAT ONSET / ENERGY STATISTICS (NEW) ---
    beat_onset_mean = float(data.get("beat_onset_mean", 0.0))
    beat_onset_std = float(data.get("beat_onset_std", 0.0))
    beat_energy_mean = float(data.get("beat_energy_mean", 0.0))
    beat_energy_std = float(data.get("beat_energy_std", 0.0))

    # --- IBI (INTER-BEAT INTERVALS) STATISTICS (NEW) ---
    ibi_mean = float(data.get("ibi_mean", 0.0))
    ibi_std = float(data.get("ibi_std", 0.0))

    # --- ONSET-ENERGY CORRELATION (NEW) ---
    onset_energy_corr = float(data.get("onset_energy_corr", 0.0))

    result = {
        "bpm": data["bpm"],
        "energy": data["energy"],

        "onset_mean": onset_mean,
        "onset_std": onset_std,
        "onset_max": onset_max,

        "energy_mean": energy_mean,
        "energy_std": energy_std,

        "tempo_var": tempo_var,
        "tempo_mean": tempo_mean,

        "beat_density": beat_density,
        "beat_density_per_sec": beat_density_per_sec,

        # NEW: local tempo aggregation
        "local_tempo_mean": local_tempo_mean,
        "local_tempo_std": local_tempo_std,
        "local_tempo_cv": local_tempo_cv,
        "local_tempo_min": local_tempo_min,
        "local_tempo_max": local_tempo_max,

        # NEW: beat onset/energy statistics
        "beat_onset_mean": beat_onset_mean,
        "beat_onset_std": beat_onset_std,
        "beat_energy_mean": beat_energy_mean,
        "beat_energy_std": beat_energy_std,

        # NEW: IBI statistics
        "ibi_mean": ibi_mean,
        "ibi_std": ibi_std,

        # NEW: onset-energy correlation
        "onset_energy_corr": onset_energy_corr,
    }
    if data.get("schema_version", 1) >= 2:
        for key in ("tempo_confidence", "duration_seconds", "rms_dynamic_range",
                    "bar_phase_confidence", "spectral_flux_mean", "spectral_flux_std",
                    "spectral_centroid_mean", "spectral_centroid_std",
                    "spectral_bandwidth_mean", "spectral_bandwidth_std",
                    "spectral_rolloff_mean", "spectral_rolloff_std",
                    "spectral_flatness_mean", "spectral_flatness_std", "zero_crossing_rate"):
            result[key] = float(data.get(key, 0.0))
        for key in ("mfcc_mean", "chroma", "band_energy"):
            for i, value in enumerate(data.get(key, [])):
                result[f"{key}_{i}"] = float(value)
    return result

def load_features(file_path: str) -> dict:
    raw = load_raw_from_cpp(file_path)
    return extract_ml_features(raw)
