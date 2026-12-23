# Структура движка

```text
audio_engine/
  core/
    core.cpp                 # Возвращает признаки в JSON
    feature_extractor.*      # Собирает результаты анализа
  decoder/
    audio_decoder.*          # Читает звук через FFmpeg
  dsp/
    audio_buffer.h           # Отсчёты звука и частота
    audio_features.h         # Поля результата
    spectral_analysis.*      # Спектр, тембр и частотные полосы
    fft.h                    # Расчёт спектра
    energy.*                 # Уровень звука
    silence.h                # Поиск тихих кадров
    tempo/                   # Оценка темпа
    beat/                    # Поиск точек ритма
    onset/                   # Отдельная функция поиска начал звуков
    rhythm/kick/             # Отдельная функция поиска басовых ударов
  tests/                     # Тесты
  third_party/               # Сторонние библиотеки
  CMakeLists.txt             # Настройки сборки
  main.cpp                   # Пример запуска
```

Основной путь анализа проходит через `spectral_analysis` и
`feature_extractor`. Старые функции в `onset/` и `rhythm/kick/` остаются
в проекте, но основной путь использует спектральный анализ.

Описание полей и команды запуска находятся в
[Audio Engine INFO.md](Audio%20Engine%20INFO.md).
