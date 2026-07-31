import logging
from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from app.api.routes import router, set_queue
from app.queue.worker import AnalysisQueue

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(name)s: %(message)s"
)

app = FastAPI(title="AI Music Player API")

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)

# очередь
queue = AnalysisQueue(max_workers=5)

# прокидываем её в routes
set_queue(queue)

# подключаем роуты
app.include_router(router)