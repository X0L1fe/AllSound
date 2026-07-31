import re
import requests

from bs4 import BeautifulSoup

from app.ml.scripts.genres import classify_genre
from app.ml.scripts.genre_utils import *

HEADERS = {
    "User-Agent": (
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
        "AppleWebKit/537.36"
    )
}

GENIUS_API_SEARCH = "https://genius.com/api/search"
GENIUS_BASE = "https://genius.com"


def _normalize_for_match(s: str) -> str:
    """
    Lowercase + убираем лишние символы для нечёткого сравнения.
    """
    return re.sub(r"[^\w\s]", "", s.lower().strip())


def search_genius(artist, title):
    """
    Ищет трек через внутренний JSON API Genius.
    Возвращает URL страницы трека или None.
    """
    query = f"{artist} {title}"

    try:
        response = requests.get(
            GENIUS_API_SEARCH,
            headers=HEADERS,
            params={"q": query},
            timeout=10
        )

        if response.status_code != 200:
            print(f"GENIUS API HTTP {response.status_code}")
            return None

        data = response.json()
        hits = data.get("response", {}).get("hits", [])

        if not hits:
            return None

        artist_norm = _normalize_for_match(artist)
        title_norm = _normalize_for_match(title)

        # Проходим по результатам и ищем совпадение по артисту
        for hit in hits:
            result = hit.get("result", {})

            result_artist = _normalize_for_match(
                result.get("primary_artist", {}).get("name", "")
            )
            result_title = _normalize_for_match(
                result.get("title", "")
            )
            url = result.get("url", "")

            if not url:
                continue

            # Проверяем совпадение артиста (хотя бы частичное)
            artist_match = (
                artist_norm in result_artist
                or result_artist in artist_norm
                or any(
                    word in result_artist
                    for word in artist_norm.split()
                    if len(word) > 2
                )
            )

            # Проверяем совпадение названия (опционально, но помогает)
            title_match = (
                title_norm in result_title
                or result_title in title_norm
                or any(
                    word in result_title
                    for word in title_norm.split()
                    if len(word) > 2
                )
            )

            if artist_match and title_match:
                return url

            # Если артист совпал, но тайтл нет — берём как fallback
            if artist_match:
                fallback_url = url  # запомним, вернём если ничего лучше нет
                return fallback_url  # не ждём — это уже лучше чем рандом

        # Ничего не подошло по артисту — не берём рандомный результат
        print(f"GENIUS: no match for '{artist}' / '{title}'")
        return None

    except Exception as e:
        print(f"GENIUS SEARCH ERROR: {e}")

    return None


def parse_genius_page(url):
    """
    Парсит страницу трека на Genius и извлекает теги жанров.
    """
    try:
        response = requests.get(
            url,
            headers=HEADERS,
            timeout=10
        )

        if response.status_code != 200:
            return []

        soup = BeautifulSoup(response.text, "html.parser")

        found_tags = []

        # Теги жанров — ссылки вида /tags/...
        tag_links = soup.select('a[href*="/tags/"]')

        for tag in tag_links:
            text = tag.get_text(strip=True)
            if text:
                found_tags.append(text.lower())

        # Дополнительно: ищем structured data (JSON-LD), там бывают жанры
        for script in soup.find_all("script", type="application/ld+json"):
            try:
                import json
                ld = json.loads(script.string or "")
                genre = ld.get("genre")
                if isinstance(genre, list):
                    found_tags.extend([g.lower() for g in genre])
                elif isinstance(genre, str):
                    found_tags.append(genre.lower())
            except Exception:
                pass

        return list(set(found_tags))

    except Exception as e:
        print(f"GENIUS PARSE ERROR: {e}")
        return []


def find_genre_for_track(artist, title):

    if not artist or not title:
        return None

    url = search_genius(artist, title)

    if not url:
        print(f"GENIUS: track not found for '{artist}' / '{title}'")
        return None

    print(f"GENIUS URL: {url}")

    tags = parse_genius_page(url)

    print(f"GENIUS TAGS: {tags}")

    if not tags:
        return None

    genre = classify_genre(tags)

    return genre