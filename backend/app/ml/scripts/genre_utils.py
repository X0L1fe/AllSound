import re

# =========================================================
# GENRE NORMALIZATION
# =========================================================


GENRE_MAP = {
    "rock": [
        "rock",
        "alternative rock",
        "indie rock",
        "hard rock",
        "russian rock",
        "industrial rock",
        "punk",
        "punk rock",
    ],



    "pop": [
        "pop",
        "dance pop",
        "electropop",
        "russian pop",
        "pop rap",
        "synth pop",
    ],

    "hiphop": [
        "hip hop",
        "hip-hop",
        "rap",
        "trap",
        "russian rap",
        "russian hip hop",
        "emo rap",
        "drill",
        "cloud rap",
        "phonk",
        "drift phonk",
    ],

    "electronic": [
        "electronic",
        "edm",
        "house",
        "techno",
        "dubstep",
        "dance",
        "trance",
        "drum and bass",
        "electronic dance music",  # <-- Spotify
        "electro house",
        "future bass",
        "melodic dubstep",
    ],

    "metal": [
        "metal",
        "heavy metal",
        "death metal",
        "black metal",
        "metalcore", 
        "deathcore",
        "nu metal",
        "alternative metal",
    ],

    "classical": [
        "classical",
        "orchestra",
        "piano",
    ],

    "ambient": [
        "ambient",
        "drone",
        "atmospheric",
        "chillout",
        "downtempo",
        "lofi",
    ],

    "folk": [
        "folk",
        "acoustic", 
        "indie folk",
    ],

    "rnb": [
        "rnb",
        "soul",
        "neo soul",
        "jazz",
        "smooth jazz",
    ],
}

TAG_WEIGHTS = {
    "trap": ("hiphop", 4),
    "drill": ("hiphop", 4),
    "phonk": ("hiphop", 4),
    "drift phonk": ("hiphop", 5),
    "cloud rap": ("hiphop", 4),
    "emo rap": ("hiphop", 4),
    "rap": ("hiphop", 3),

    "electronic": ("electronic", 3),
    "edm": ("electronic", 4),
    "house": ("electronic", 4),
    "techno": ("electronic", 4),
    "trance": ("electronic", 4),

    "metalcore": ("metal", 5),
    "deathcore": ("metal", 5),
    "nu metal": ("metal", 4),

    "alternative rock": ("rock", 4),
    "punk rock": ("rock", 4),
}


def normalize_tag(tag: str) -> str:
    tag = tag.lower().strip()

    tag = tag.replace("-", " ")

    tag = re.sub(r"\s+", " ", tag)

    return tag


def classify_genre(tags: list[str]) -> str | None:

    scores = {
        genre: 0
        for genre in GENRE_MAP
    }

    normalized_tags = [
        normalize_tag(tag)
        for tag in tags
    ]

    for tag in normalized_tags:

        # =========================
        # WEIGHTED TAGS
        # =========================

        if tag in TAG_WEIGHTS:

            genre, weight = TAG_WEIGHTS[tag]

            scores[genre] += weight

        # =========================
        # NORMAL TAGS
        # =========================

        for genre, genre_tags in GENRE_MAP.items():

            normalized_genres = [
                normalize_tag(g)
                for g in genre_tags
            ]

            if tag in normalized_genres:
                scores[genre] += 2

    # =====================================
    # SPECIAL PRIORITIES
    # =====================================

    if scores["hiphop"] >= 4:
        scores["hiphop"] += 3

    if scores["metal"] >= 4:
        scores["metal"] += 3

    if scores["rock"] >= 4:
        scores["rock"] += 2

    best_genre = max(
        scores,
        key=scores.get
    )

    best_score = scores[best_genre]

    print(f"SCORES: {scores}")

    if best_score <= 0:
        return None

    return best_genre