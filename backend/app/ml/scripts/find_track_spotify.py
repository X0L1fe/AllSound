import base64
import requests
import time
from app.ml.scripts.config import *

SPOTIFY_CLIENT_ID = SPOTIFY_CLIENT_ID
SPOTIFY_CLIENT_SECRET = SPOTIFY_CLIENT_SECRET

SPOTIFY_TOKEN_URL = "https://accounts.spotify.com/api/token"
SPOTIFY_SEARCH_URL = "https://api.spotify.com/v1/search"
SPOTIFY_ARTIST_URL = "https://api.spotify.com/v1/artists"
SPOTIFY_RELATED_URL = "https://api.spotify.com/v1/artists/{id}/related-artists"

_spotify_token_cache = {"token": None, "expires_at": 0}


def get_spotify_token() -> str | None:
    now = time.time()

    if _spotify_token_cache["token"] and now < _spotify_token_cache["expires_at"]:
        return _spotify_token_cache["token"]

    try:
        # Client Credentials: base64(client_id:client_secret)
        credentials = f"{SPOTIFY_CLIENT_ID}:{SPOTIFY_CLIENT_SECRET}"
        encoded = base64.b64encode(credentials.encode()).decode()

        r = requests.post(
            SPOTIFY_TOKEN_URL,
            headers={
                "Authorization": f"Basic {encoded}",
                "Content-Type": "application/x-www-form-urlencoded",
            },
            data={"grant_type": "client_credentials"},
            timeout=10
        )

        print(f"SPOTIFY TOKEN STATUS: {r.status_code}")

        if r.status_code != 200:
            print(f"SPOTIFY TOKEN ERROR: {r.text[:300]}")
            return None

        data = r.json()
        token = data["access_token"]
        expires_in = data["expires_in"]  # секунды, обычно 3600

        _spotify_token_cache["token"] = token
        _spotify_token_cache["expires_at"] = now + expires_in - 30

        print(f"SPOTIFY TOKEN OK, expires in {expires_in // 60} min")
        return token

    except Exception as e:
        print(f"SPOTIFY TOKEN EXCEPTION: {e}")
        return None


def find_genre_spotify(artist: str, title: str) -> list[str]:
    token = get_spotify_token()

    if not token:
        return []

    headers = {"Authorization": f"Bearer {token}"}

    # Шаг 1: поиск трека
    try:
        r = requests.get(
            SPOTIFY_SEARCH_URL,
            headers=headers,
            params={"q": f"{artist} {title}", "type": "track", "limit": 5},
            timeout=10
        )
        print(f"SPOTIFY SEARCH STATUS: {r.status_code}")

        if r.status_code == 401:
            _spotify_token_cache["token"] = None
            print("SPOTIFY: token expired")
            return []

        if r.status_code != 200:
            print(f"SPOTIFY SEARCH ERROR: {r.text[:200]}")
            return []

        tracks = r.json().get("tracks", {}).get("items", [])

        if not tracks:
            print(f"SPOTIFY: nothing found for '{artist}' / '{title}'")
            return []

        artist_id = tracks[0]["artists"][0]["id"]
        print(f"SPOTIFY FOUND: {tracks[0]['artists'][0]['name']} — {tracks[0]['name']}")

    except Exception as e:
        print(f"SPOTIFY SEARCH EXCEPTION: {e}")
        return []

    # Шаг 2: жанры артиста
    try:
        genres = _get_artist_genres(artist_id, headers)

        # Шаг 3: если пусто — берём у похожих артистов
        if not genres:
            print("SPOTIFY: artist genres empty, trying related artists...")
            genres = _get_related_genres(artist_id, headers)

        print(f"SPOTIFY GENRES: {genres}")
        return genres
    except Exception as e:
        print(f"SPOTIFY artist EXCEPTION: {e}")
        return []
        


def _get_artist_genres(artist_id: str, headers: dict) -> list[str]:
    try:
        r = requests.get(
            f"{SPOTIFY_ARTIST_URL}/{artist_id}",
            headers=headers,
            timeout=10
        )
        if r.status_code == 200:
            return r.json().get("genres", [])
    except Exception as e:
        print(f"SPOTIFY ARTIST EXCEPTION: {e}")
    return []


def _get_related_genres(artist_id: str, headers: dict) -> list[str]:
    try:
        r = requests.get(
            SPOTIFY_RELATED_URL.format(id=artist_id),
            headers=headers,
            timeout=10
        )

        if r.status_code != 200:
            print(f"SPOTIFY RELATED ERROR: {r.status_code}")
            return []

        related = r.json().get("artists", [])

        # Собираем все жанры похожих артистов с подсчётом частоты
        genre_counter = {}
        for rel_artist in related[:10]:  # берём топ-10 похожих
            for g in rel_artist.get("genres", []):
                genre_counter[g] = genre_counter.get(g, 0) + 1

        if not genre_counter:
            return []

        # Сортируем по частоте — самые частые = самые релевантные
        sorted_genres = sorted(
            genre_counter.items(),
            key=lambda x: x[1],
            reverse=True
        )

        print(f"SPOTIFY RELATED GENRES (top): {sorted_genres[:5]}")

        # Возвращаем жанры которые встретились хотя бы у 2 артистов
        filtered = [g for g, count in sorted_genres if count >= 2]

        # Если ничего не прошло порог — берём просто топ-3
        return filtered if filtered else [g for g, _ in sorted_genres[:3]]

    except Exception as e:
        print(f"SPOTIFY RELATED EXCEPTION: {e}")
        return []


genres = find_genre_spotify("20TOKENS", "ЧАСИКИ")
print("RESULT:", genres)