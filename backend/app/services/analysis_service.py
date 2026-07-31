from app.ml.features.feature_loader import load_features
from app.ml.inference.predictor import Predictor
from app.storage.json_repo import save_result
from app.models import Analysis
import librosa
import os

predictor = Predictor()


def analyze(track: dict):
    file_path = track["path"]
    absolute_path = os.path.abspath(file_path)
    print(f"Полный путь: {absolute_path}")
    # базовый анализ (duration)
    y, sr = librosa.load(file_path, sr=None, mono=True)
    duration = librosa.get_duration(y=y, sr=sr)

    # ML features
    features = load_features(file_path)

    # ML inference
    ml_result = predictor.predict(features)

    result = Analysis(
        bpm=features["bpm"],
        key="C",  # позже ML
        energy=features["energy"],
        mood=ml_result["mood"],
        genre=ml_result["genre"],
        intro_duration=5.0,
        outro_duration=5.0,
        vocal=ml_result["vocal"],
        instrumental=ml_result["instrumental"],
        language="unknown"
    )

    save_result(track, duration, result)