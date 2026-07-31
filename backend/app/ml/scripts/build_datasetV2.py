import os
import csv
from pathlib import Path

from app.ml.features.feature_loader import load_features

# --- CONFIG ---
BASE_AUDIO_DIR = "app/ml/dataset/audio"   # корневая папка с подпапками жанров
OUTPUT_CSV = "app/ml/data/dataset_all_genres.csv"
"""
TODO: Создание датасета на 900 записей по 100 треков на жанр
главное наличие файла в audio_engine.dll
!LetsDO!: 19.07.2026 нужно умножиь признаки в движке!
"""

# Список жанров (папки должны называться точно так же)
GENRES = ["ambient", "classical", "electronic", "folk", "hiphop", "metal", "pop", "rnb", "rock"]

# Максимальное количество треков на жанр
MAX_PER_GENRE = 100

FAILED = 0  # глобальный счётчик ошибок (можно сделать локальным)


def process_file(file_path: str, label: str) -> dict | None:
    """Извлекает признаки из файла и добавляет label и file_path."""
    try:
        features = load_features(file_path)
        features["label"] = label
        features["file_path"] = file_path
        return features
    except Exception as e:
        print(f"[ERROR] {file_path}: {e}")
        return None


def build_dataset():
    all_rows = []
    total_failed = 0

    for genre in GENRES:
        genre_dir = Path(BASE_AUDIO_DIR) / genre
        if not genre_dir.exists():
            print(f"[WARN] Папка {genre_dir} не найдена, пропускаем")
            continue

        # Собираем все файлы (можно отфильтровать по расширениям, если нужно)
        files = [f for f in genre_dir.glob("*") if f.is_file()]
        # Сортируем для воспроизводимости и берём первые MAX_PER_GENRE
        files = sorted(files)[:MAX_PER_GENRE]

        print(f"Жанр {genre}: найдено {len(files)} файлов (берём {min(len(files), MAX_PER_GENRE)})")

        for file_path in files:
            print(f"  Обработка: {file_path.name}")
            row = process_file(str(file_path), genre)
            if row:
                all_rows.append(row)
            else:
                total_failed += 1

    if not all_rows:
        print("Нет данных для сохранения")
        return

    # Определяем заголовки CSV из первого полученного словаря
    fieldnames = all_rows[0].keys()

    os.makedirs(os.path.dirname(OUTPUT_CSV), exist_ok=True)

    with open(OUTPUT_CSV, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(all_rows)

    print(f"\nДатасет сохранён → {OUTPUT_CSV}")
    print(f"Всего образцов: {len(all_rows)}, ошибок: {total_failed}")


if __name__ == "__main__":
    build_dataset()