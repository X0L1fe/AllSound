import csv
from pathlib import Path
from mutagen import File
from mutagen.flac import FLAC
from mutagen.mp4 import MP4
from mutagen.oggvorbis import OggVorbis

INPUT_CSV = "app/ml/data/datasetV2.csv"
OUTPUT_CSV = "app/ml/data/dataset_with_metadata.csv"

def get_artist_title(file_path: str):
    """Возвращает (artist, title) из тегов файла"""
    try:
        audio = File(file_path)
        if audio is None:
            return None, None

        artist = None
        title = None

        # MP3 (ID3)
        if hasattr(audio, 'tags') and audio.tags:
            if 'TPE1' in audio.tags:
                artist = str(audio.tags['TPE1'])
            if 'TIT2' in audio.tags:
                title = str(audio.tags['TIT2'])

        # FLAC / OGG
        if isinstance(audio, (FLAC, OggVorbis)):
            artist = audio.get('artist', [None])[0]
            title = audio.get('title', [None])[0]

        # M4A / MP4
        if isinstance(audio, MP4):
            artist = audio.get('©ART', [None])[0]
            title = audio.get('©nam', [None])[0]

        # Если получили список — берём первый элемент
        if isinstance(artist, list) and artist:
            artist = artist[0]
        if isinstance(title, list) and title:
            title = title[0]

        # Очистка от мусора
        if artist:
            artist = artist.strip().replace('\x00', '')
        if title:
            title = title.strip().replace('\x00', '')

        return artist, title

    except Exception as e:
        print(f"Ошибка при чтении {file_path}: {e}")
        return None, None

def main():
    if not Path(INPUT_CSV).exists():
        print(f"Файл {INPUT_CSV} не найден. Сначала запусти build_dataset.py")
        return

    with open(INPUT_CSV, "r", encoding="utf-8") as f_in:
        reader = csv.DictReader(f_in)
        fieldnames = reader.fieldnames + ["artist", "title"]
        rows = list(reader)

    # Добавляем колонки artist, title
    for row in rows:
        path = row.get("file_path")
        if not path:
            row["artist"] = ""
            row["title"] = ""
            continue
        artist, title = get_artist_title(path)
        row["artist"] = artist if artist else ""
        row["title"] = title if title else ""

    # Сохраняем результат
    with open(OUTPUT_CSV, "w", newline="", encoding="utf-8") as f_out:
        writer = csv.DictWriter(f_out, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)

    print(f"Файл с метаданными сохранён: {OUTPUT_CSV}")
    print(f"Обработано записей: {len(rows)}")

if __name__ == "__main__":
    main()