# Анализ аудио

Описание работы движка, полей JSON, сборки и пакетной обработки находится
в [Audio Engine INFO.md](Audio%20Engine%20INFO.md).

Для проверки вызова DLL установите `AUDIO_ENGINE_DLL` и запустите
из корня проекта с Python из окружения backend

```powershell
$env:AUDIO_ENGINE_DLL = (Resolve-Path audio_engine/build/Release/audio_engine.dll).Path
rtk backend/.venv/Scripts/python.exe audio_engine/tests/test_audio_integration.py
```
