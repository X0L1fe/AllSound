import os
import json
import logging
from fastapi import APIRouter, HTTPException, BackgroundTasks

from app.models import TrackSchema

router = APIRouter()
logger = logging.getLogger("API")

DATA_DIR = os.getenv("DATA_DIR", "data")

# queue будем прокидывать извне
queue = None


def set_queue(q):
    global queue
    queue = q

@router.post("/analyze")
async def analyze(track: TrackSchema, background_tasks: BackgroundTasks):
    """
    Эндпоинт для запуска анализа трека.
    Трек попадает в фоновую очередь.
    """
    try:
        track_dict = track.dict()
        background_tasks.add_task(queue.enqueue, track_dict)
        logger.info(f"POST /analyze: трек {track.track_id} поставлен в очередь.")
        return {"status": "queued", "track_id": track.track_id}
    except Exception as e:
        logger.error(f"Ошибка в /analyze: {e}")
        raise HTTPException(status_code=500, detail=str(e))

@router.get("/status")
def status():
    """
    Возвращает статус очереди анализа:
    сколько задач ждёт и сколько обрабатывается.
    """
    queued = queue.size()
    return {"queued": queued, "processing": max(0, 5 - queued)}

@router.get("/export")
def export_data():
    """
    Экспорт всех проанализированных треков в JSON.
    Собирает файлы из DATA_DIR.
    """
    try:
        all_tracks = []
        if os.path.isdir(DATA_DIR):
            for fname in os.listdir(DATA_DIR):
                if fname.endswith(".json"):
                    with open(os.path.join(DATA_DIR, fname), 'r', encoding='utf-8') as f:
                        all_tracks.append(json.load(f))
        return {"tracks": all_tracks}
    except Exception as e:
        logger.error(f"Ошибка в /export: {e}")
        raise HTTPException(status_code=500, detail=str(e))
