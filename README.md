# Yota Haze 1.0

**Русский** · [English](README.en.md)

Один VST3-эффект для мастер-канала FL Studio под Windows x64. Делает весь трек похожим на старую кассету и уводит его в большое пространство: плавание плёнки, тёплое насыщение, треск пыли, большой ревер со свечением и ленточное эхо в темп проекта.

**[Скачать Yota Haze для Windows](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/downloads/Yota-Haze-Windows-x64.zip)** · [Послушать «было | стало», MP3, 82 секунды](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/docs/before-after.mp3)

![Панель Yota Haze](docs/panel.png)

В файле «было | стало» каждый пресет звучит 4,4 секунды без эффекта, затем столько же с ним. Порядок: First Light, Worn Cassette, Midnight Radio, Slowed Dream, Cathedral Haze, Dusty Vinyl, Tape Echo, Broken Sampler, Clean Air. Исходник — синтезированная петля 82 BPM из `tools/demo_loop.py`.

### Установка в FL Studio

1. Распакуй архив. Скопируй папку **Yota FX** в `C:\Program Files\Common Files\VST3\`. Windows попросит права администратора. Если там уже лежит старая папка Yota FX, просто добавь в неё `YotaHaze.vst3`.
2. В FL Studio открой **Options → Manage plugins** и нажми **Find more plugins**.
3. Открой микшер клавишей **F9**, выбери канал **Master**, свободный слот, затем **More plugins** и введи **Yota Haze**.

Эффект задерживает звук на 6 мс. FL Studio сам компенсирует задержку. Эхо идёт в темп проекта; без информации о темпе берётся 120 BPM.

### Управление

- **Поле**: перетаскивай точку. Вправо больше **Haze** (плёнка, насыщение, потеря верха), вверх больше **Space** (ревер и пространство). Двойной щелчок возвращает исходное положение.
- **Dust** добавляет треск, хлопки и шипение винила. В тишине пыль замолкает сама, хвост трека остаётся чистым.
- **Echo** — ленточное эхо пинг-понгом. **Mix** смешивает обработку с исходником. **Output** — громкость на выходе.
- Ручки крутятся движением мыши вверх и вниз. С **Shift** точнее, колесо тоже работает, двойной щелчок сбрасывает ручку.
- **TWEAK** открывает тонкие настройки. **Tape**: Wow, Flutter, Drive, Tone, Low Cut, Crush. **Space**: Size, Decay, Pre-delay, Shimmer (свечение октавой выше), Duck (ревер уступает ударам), Width. **Echo**: длительность в долях такта и Feedback. Haze и Space задают, *сколько* эффекта, а тонкие настройки задают его *характер*.
- **AUTO GAIN** держит громкость рядом с исходной, чтобы сравнение было честным.
- Кнопка питания — обход с плавным переходом 20 мс.
- Пресеты переключаются стрелками или из списка по щелчку на названии. Точка у названия означает, что настройки пресета изменены.

![Тонкие настройки](docs/tweak.png)

### Сборка и проверка

Проверено с [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (clang), CMake 3.20+ и Ninja. При первой конфигурации CMake сам скачает [DPF](https://github.com/DISTRHO/DPF) с закреплённым коммитом. Локальная копия в `deps/DPF` вместе с подмодулем pugl используется, если она есть.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build
# движок: все частоты, размеры буфера, обход, хвосты
clang++ -std=c++17 -O2 -ffast-math -fno-finite-math-only -static -Isrc tests/check.cpp -o build/check.exe
./build/check.exe
# готовый VST3 в настоящем хосте
python -m pip install numpy pedalboard==0.9.26 pillow av
python tests/test_plugin.py build/bin/YotaHaze.vst3
```

`tools/render.cpp` прогоняет WAV через движок без хоста, `tools/snap_ui.py` снимает окно плагина. Макет панели лежит в `mock/index.html`.

Звуковой движок в `src/dsp` не зависит от DPF. Плёнка — модулированная задержка с кубической интерполяцией. Насыщение — tanh с антиалиасингом (ADAA). Ревер — FDN на 8 линий с диффузорами. Свечение сдвигает хвост на октаву вверх. Панель нарисована на NanoVG, закат на поле — свой GLSL-шейдер.

Предыдущая версия, Yota FX 0.2.0 с шестью отдельными эффектами, осталась в истории репозитория под тегом `v0.2.0`.

Сторонние компоненты перечислены в [THIRD_PARTY.txt](THIRD_PARTY.txt).
