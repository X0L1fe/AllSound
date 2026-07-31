class MoodModel:
    def predict(self, f: dict) -> list:
        if f["energy_mean"] > 0.5 and f["tempo_var"] < 0.05:
            return ["energetic"]

        if f["energy_std"] > 0.2:
            return ["dynamic"]

        return ["calm"]