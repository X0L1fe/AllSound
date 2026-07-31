```
audio_engine → JSON (onset, beats, energy)
            ↓
feature_loader
            ↓
ML модели (mood / genre / vocal)
            ↓
predictor
            ↓
analysis_service
            ↓
queue → API
```