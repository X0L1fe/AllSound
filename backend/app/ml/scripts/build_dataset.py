import os
import csv
from pathlib import Path

from app.ml.features.feature_loader import load_features

# --- CONFIG ---
AUDIO_DIR = "app/ml/dataset/audio/ambient"   # папка с треками
OUTPUT_CSV = "app/ml/data/dataset_ambient.csv"

# если хочешь сразу разметку
DEFAULT_LABEL = "ambient"
FAILED = 0
def process_file(file_path: str) -> dict:
    try:
        features = load_features(file_path)

        # добавляем label (пока вручную потом поправишь)
        features["label"] = DEFAULT_LABEL
        features["file_path"] = file_path
        return features

    except Exception as e:
        print(f"[ERROR] {file_path}: {e}")
        return None


def build_dataset():
    audio_files = list(Path(AUDIO_DIR).glob("*"))

    rows = []
    failed = 0
    print(f"Found {len(audio_files)} files")

    for file in audio_files:
        if not file.is_file():
            continue

        print(f"Processing: {file}")

        row = process_file(str(file))
        if row:
            rows.append(row)
        else:
            failed += 1

    if not rows:
        print("No data collected")
        return

    # --- CSV ---
    fieldnames = rows[0].keys()

    os.makedirs(os.path.dirname(OUTPUT_CSV), exist_ok=True)

    with open(OUTPUT_CSV, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)

        writer.writeheader()
        writer.writerows(rows)

    print(f"\nDataset saved → {OUTPUT_CSV}")
    print(f"Total samples: {len(rows)}, errors: {failed}")


if __name__ == "__main__":
    build_dataset()