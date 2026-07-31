class GenreModel:
    def predict(self, f: dict) -> list:
        if f["bpm"] > 140 and f["beat_density"] > 300:
            return ["edm"]

        if f["tempo_var"] < 0.02:
            return ["pop"]

        return ["ambient"]