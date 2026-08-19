import numpy as np
import ctypes
import json
import os

# --- 1. Низкоуровневая работа с DLL  ---
BASE_DIR = os.path.dirname(__file__)

DLL_PATH = os.path.abspath(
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
    buffer_size = 40000  # при необходимости увеличишь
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

    return {
        "bpm": data["bpm"],
        "energy": data["energy"],

        "onset_mean": onset_mean,
        "onset_std": onset_std,
        "onset_max": onset_max,

        "energy_mean": energy_mean,
        "energy_std": energy_std,

        "tempo_var": tempo_var,
        "tempo_mean": tempo_mean,

        "beat_density": beat_density
    }

def load_features(file_path: str) -> dict:
    raw = load_raw_from_cpp(file_path)
    return extract_ml_features(raw)