from app.ml.models.mood_model import MoodModel
from app.ml.models.genre_model import GenreModel
from app.ml.models.vocal_model import VocalModel


class Predictor:
    def __init__(self):
        self.mood_model = MoodModel()
        self.genre_model = GenreModel()
        self.vocal_model = VocalModel()

    def predict(self, features: dict) -> dict:
        mood = self.mood_model.predict(features)
        genre = self.genre_model.predict(features)
        vocal_data = self.vocal_model.predict(features)

        return {
            "mood": mood,
            "genre": genre,
            **vocal_data
        }