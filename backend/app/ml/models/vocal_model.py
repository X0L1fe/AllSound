class VocalModel:
    def predict(self, f: dict) -> dict:
        # вокал = больше вариаций энергии
        vocal = f["energy_std"] > 0.15

        return {
            "vocal": vocal,
            "instrumental": not vocal
        }