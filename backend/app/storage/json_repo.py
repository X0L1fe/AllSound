import os
import json

DATA_DIR = os.getenv("DATA_DIR", "data")

def save_result(track: dict, duration: float, analysis):
    os.makedirs(DATA_DIR, exist_ok=True)

    record = {
        "track_id": track["track_id"],
        "path": track["path"],
        "title": track.get("title"),
        "artist": track.get("artist"),
        "album": track.get("album"),
        "duration": duration,
        "analysis": analysis.dict()
    }

    out_path = os.path.join(DATA_DIR, f"{track['track_id']}.json")

    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(record, f, ensure_ascii=False, indent=2)