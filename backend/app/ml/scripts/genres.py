import csv
import time
import requests
import re

from pathlib import Path
from requests.adapters import HTTPAdapter
from urllib3.util.retry import Retry

from app.ml.scripts.genre_utils import *
from app.ml.scripts.find_track_genius import *
from app.ml.scripts.find_track_spotify import *
# =========================================================
# CONFIG
# =========================================================

INPUT_CSV = "app/ml/data/hehe.csv"
OUTPUT_CSV = "app/ml/data/genres_datasetV3testSPOTIFY.csv"

LASTFM_API_KEY = "c0620dba153514365d8da432f09d51e3"

RATE_LIMIT_DELAY = 0.25

DEFAULT_GENRE = "unknown"

REMOVE_PATTERNS = [
    r"\(.*?remix.*?\)",
    r"\(.*?sped up.*?\)",
    r"\(.*?slowed.*?\)",
    r"\(.*?reverb.*?\)",
    r"\(.*?edit.*?\)",
    r"\(feat\..*?\)",
    r"\(ft\..*?\)",
    r"\[.*?\]",
]
# =========================================================
# SESSION
# =========================================================

def create_session():
    session = requests.Session()

    retry = Retry(
        total=3,
        backoff_factor=1,
        status_forcelist=[500, 502, 503, 504]
    )

    adapter = HTTPAdapter(max_retries=retry)

    session.mount("https://", adapter)

    return session


session = create_session()

# =========================================================
# LAST.FM
# =========================================================

def get_lastfm_tags(artist: str, title: str) -> list[str]:

# ============================================
# 1. TRACK TAGS
# ============================================

    track_url = "http://ws.audioscrobbler.com/2.0/"

    track_params = {
        "method": "track.getTopTags",
        "artist": artist,
        "track": title,
        "api_key": LASTFM_API_KEY,
        "format": "json",
        "autocorrect": 1,
    }

    try:

        response = session.get(
            track_url,
            params=track_params,
            timeout=20
        )

        data = response.json()

        tags = data.get("toptags", {}).get("tag", [])

        tag_names = [
            tag["name"].lower()
            for tag in tags[:15]
        ]

        if tag_names:
            print(f"TRACK TAGS: {tag_names}")
            return tag_names

    except Exception as e:
        print(f"TRACK TAG ERROR: {e}")

# ============================================
# 2. ARTIST TAGS FALLBACK
# ============================================

    artist_params = {
        "method": "artist.getTopTags",
        "artist": artist,
        "api_key": LASTFM_API_KEY,
        "format": "json",
        "autocorrect": 1,
    }

    try:

        response = session.get(
            track_url,
            params=artist_params,
            timeout=20
        )

        data = response.json()

        tags = data.get("toptags", {}).get("tag", [])

        tag_names = [
            tag["name"].lower()
            for tag in tags[:15]
        ]

        print(f"ARTIST TAGS: {tag_names}")

        return tag_names

    except Exception as e:
        print(f"ARTIST TAG ERROR: {e}")

    return []

def get_artist_tags(artist):
    url = "http://ws.audioscrobbler.com/2.0/"

    params = {
        "method": "artist.getTopTags",
        "artist": artist,
        "api_key": LASTFM_API_KEY,
        "format": "json",
        "autocorrect": 1,
    }

    try:
        resp = session.get(url, params=params, timeout=30)

        if resp.status_code != 200:
            return []

        data = resp.json()

        tags = data.get("toptags", {}).get("tag", [])

        return [tag["name"].lower() for tag in tags[:15]]

    except Exception:
        return []


# ========== DEEZER ==========

def get_deezer_artist_genres(artist: str) -> list[str]:
    """
    Получает жанры артиста через Deezer API.
    """

    search_url = "https://api.deezer.com/search/artist"

    try:
        # --- Поиск артиста ---
        search_resp = session.get(
            search_url,
            params={"q": artist},
            timeout=20
        )

        if search_resp.status_code != 200:
            return []

        search_data = search_resp.json()

        if not search_data.get("data"):
            return []

        artist_id = search_data["data"][0]["id"]

        # --- Информация об артисте ---
        artist_url = f"https://api.deezer.com/artist/{artist_id}"

        artist_resp = session.get(
            artist_url,
            timeout=20
        )

        if artist_resp.status_code != 200:
            return []

        artist_data = artist_resp.json()

        genres_data = artist_data.get("genres", {}).get("data", [])

        genres = [
            genre["name"].lower()
            for genre in genres_data
        ]

        return genres

    except Exception as e:
        print(f"  Deezer error: {e}")
        return []

# =========================================================
# GENRE CLASSIFICATION
# =========================================================



def normalize_artist(artist: str) -> str:
    artist = artist.split(";")[0]
    artist = artist.split(",")[0]
    artist = artist.split("&")[0]

    artist = re.sub(r"\(.*?\)", "", artist)
    artist = artist.strip()

    return artist

def normalize_title(title: str) -> str:
    cleaned = title.lower()

    for pattern in REMOVE_PATTERNS:
        cleaned = re.sub(pattern, "", cleaned, flags=re.IGNORECASE)

    cleaned = cleaned.replace("sped up", "")
    cleaned = cleaned.replace("slowed", "")
    cleaned = cleaned.replace("nightcore", "")

    return cleaned.strip()

def full_scan(rows, cleaned_fields, new_fieldnames):

    results = []

    genre_stats = {}

    success = 0

    for idx, row in enumerate(rows, start=1):

        artist = normalize_artist(row["artist"])
        title = normalize_title(row["title"])

        genre = None
        source = None
        tags = []
        deezer_tags = []

        print("=" * 60)
        print(f"{idx}/{len(rows)}")
        print(f"ARTIST: {artist}")
        print(f"TITLE : {title}")

        # =====================================
        # LAST.FM
        # =====================================

        # tags = get_lastfm_tags(artist, title)

        # if not tags:
        #     tags = get_artist_tags(artist)

        # if tags:
        #     genre = classify_genre(tags)

        #     if genre:
        #         source = "lastfm"

        # =====================================
        # DEEZER
        # =====================================

        # if not genre:

        #     deezer_tags = get_deezer_artist_genres(artist)

        #     print(f"DEEZER TAGS: {deezer_tags}")

        #     genre = classify_genre(deezer_tags)

        #     if genre:
        #         source = "deezer"

        tags = find_genre_spotify(artist, title)

        if tags:
            genre = classify_genre(tags)

            if genre:
                source = "spotify"
        print(f"TAGS   : {tags}")
        print(f"GENRE  : {genre}")
        print(f"SOURCE : {source}")

        if genre:
            success += 1
        else:
            genre = DEFAULT_GENRE

        genre_stats[genre] = genre_stats.get(genre, 0) + 1

        row.pop("label", None)
        row.pop("genre", None)
        row.pop("source", None)

        row["genre"] = genre
        row["source"] = source or "unknown"

        results.append(row)

        time.sleep(RATE_LIMIT_DELAY)

    save_results(results, new_fieldnames)

    print_stats(rows, success, genre_stats)

def recover_unknown(rows, cleaned_fields, new_fieldnames):

    results = []

    recovered = 0

    for idx, row in enumerate(rows, start=1):

        current_genre = str(
            row.get("genre", "")
        ).strip().lower()

        if current_genre not in [
            "",
            "unknown",
            "none",
        ]:
            results.append(row)
            continue

        artist = normalize_artist(row["artist"])
        title = normalize_title(row["title"])

        print("=" * 60)
        print(f"RECOVER {idx}/{len(rows)}")
        print(f"ARTIST: {artist}")
        print(f"TITLE : {title}")

        recovered_genre = find_genre_for_track(
            artist,
            title
        )

        if recovered_genre:

            print(f"RECOVERED: {recovered_genre}")

            row["genre"] = recovered_genre
            row["source"] = "genius"

            recovered += 1

        results.append(row)

        time.sleep(RATE_LIMIT_DELAY)

    save_results(results, new_fieldnames)

    print(f"\nRECOVERED TRACKS: {recovered}")

def save_results(results, fieldnames):

    with open(
        OUTPUT_CSV,
        "w",
        newline="",
        encoding="utf-8"
    ) as f:

        writer = csv.DictWriter(
            f,
            fieldnames=fieldnames
        )

        writer.writeheader()

        writer.writerows(results)

def print_stats(rows, success, genre_stats):

    print("\nDONE")

    print(f"Recognized: {success}")
    print(f"Unknown: {len(rows) - success}")

    print("\nGenre distribution:")

    for genre, count in sorted(
        genre_stats.items(),
        key=lambda x: x[1],
        reverse=True
    ):
        print(f"{genre}: {count}")
# =========================================================
# MAIN
# =========================================================

def main():

    input_path = Path(INPUT_CSV)

    if not input_path.exists():
        print("CSV not found")
        return

    with open(INPUT_CSV, "r", encoding="utf-8") as f:

        reader = csv.DictReader(f)

        rows = list(reader)

        fieldnames = reader.fieldnames

    cleaned_fields = [
        f for f in fieldnames
        if f not in ["label", "genre", "source"]
    ]

    new_fieldnames = cleaned_fields + ["genre", "source"]

    while True:

        print("\n" + "=" * 60)
        print("GENRE DATASET TOOL")
        print("=" * 60)
        print("1 - Full scan")
        print("2 - Recover unknown (Genius)")
        print("3 - Exit")

        choice = input("\nSelect option: ").strip()

        if choice == "1":
            full_scan(
                rows,
                cleaned_fields,
                new_fieldnames
            )

        elif choice == "2":
            recover_unknown(
                rows,
                cleaned_fields,
                new_fieldnames
            )

        elif choice == "3":
            break

        else:
            print("Invalid option")


if __name__ == "__main__":
    main()