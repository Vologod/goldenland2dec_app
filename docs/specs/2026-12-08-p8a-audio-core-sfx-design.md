# P8a — Audio core + SFX design

Дата: 2026-12-08. Статус: approved (design), реализация не начата.

Research: `docs/research/p8a-audio-core-sfx.md`. Решение: **D-119**.

## 1. Цель

Дать порту реальный звук: воспроизводить разовые (one-shot) звуковые
эффекты из `sounds.pak` (WAV PCM и OGG Vorbis) и подключить к ним
скриптовый натив `D_PlaySound` (`0x1000007`) так, чтобы диалоговая
озвучка звучала в `glgame`. Это фундамент под P8b (музыка/эмбиент), P8c
(3D) и P8d (полный паритет).

Факт из реальных данных (уточняет прежнюю формулировку): аргумент
`D_PlaySound` — это путь диалоговой озвучки **с расширением**, например
`"Gmansut\v_hranilishe.ogg"`; реальный файл лежит в
`sounds/dialogs/gmansut/v_hranilishe.ogg` (клиент строит путь
`sounds\dialogs\...`, `Server.dll FUN_1404345c` режет `.xxx` при
сохранении в объект диалога). Поэтому проводка `D_PlaySound` =
воспроизведение `<arg>` относительно `sounds/dialogs/`.

## 2. Scope

Входит:

- `assets`: декодеры `decode_wav` (RIFF/WAVE PCM) и `decode_ogg`
  (Vorbis через vendored `stb_vorbis`), SDL-free, возвращают PCM16.
- `audio` (новый SDL-free слой): `AudioClip`, `SoundBank` (резолв и кэш
  имя→клип через caller-supplied `Loader`), `Mixer` (голоса, gain,
  линейный ресемпл, микс в int16).
- `platform`: `AudioDevice` (SDL2 `SDL_OpenAudioDevice`, callback →
  `Mixer::mix`).
- `tools/glgame`: создание bank/mixer/device; замена заглушки
  `play_sound` на воспроизведение диалоговой озвучки (`sounds/dialogs/`);
  CLI `--no-audio`, `--play-sound <path>`, `--master-volume <0..100>`.
  `--play-sound` даёт ручной доступ к произвольным SFX (UI/бой), которые
  в оригинале запускает клиент, а не скрипт.
- Тесты: unit декодеров/микшера/bank (SDL-free), real-декод WAV+OGG из
  `sounds.pak` (при `GL_GAME_DIR`).

Не входит (отдельные инкременты):

- музыка и эмбиент из `BLK_SENV`, зацикливание, кроссфейд (P8b);
- 3D/позиционное аудио, затухание/пан, приоритеты каналов (P8c);
- звуки UI-виджетов (клики/панели/инвентарь) — в оригинале их запускает
  клиент по действиям, это отдельная проводка (P8d); в P8a доступны
  через `--play-sound`;
- прерывание/приоритет диалогового канала (в P8a каждый `D_PlaySound`
  — независимый one-shot); автоплей по фразам `D_Say` (без
  `D_PlaySound`) не моделируется;
- громкость из `.ini`, погода, пауза на меню, Android suspend/resume
  (P8d);
- точная кривая громкости DARE (P8a использует линейный gain).

## 3. Архитектура и слои

Соблюдаем порядок зависимостей из `AGENTS.md`: SDL только в `platform`
и `tools`; `assets`/`audio` не зависят от SDL/ОС.

```
assets/    decode_wav(Bytes)->AudioClip, decode_ogg(Bytes)->AudioClip
audio/     SoundBank(Loader), Mixer
platform/  AudioDevice(SDL audio callback -> Mixer::mix)
tools/glgame  wiring: VFS loader -> SoundBank, Mixer, AudioDevice, play_sound
```

- Декодеры форматов живут в `assets` (как `stb_image`); `stb_vorbis`
  вендорится в `third_party/stb/`.
- `audio` зависит от `assets` (типы `Bytes`/`AudioClip`) и std.
- `SoundBank` принимает `Loader = std::function<std::optional<Bytes>(std::string_view)>`,
  что делает его тестируемым без VFS (как `MagicCatalog`).

## 4. Компоненты и API

`src/assets/include/gl/assets/audio_clip.hpp`:

```cpp
struct AudioClip {
    std::uint32_t sample_rate = 0;   // Гц
    std::uint16_t channels = 0;      // 1 или 2
    std::vector<std::int16_t> samples; // interleaved
    std::size_t frame_count() const;
};
Result<AudioClip> decode_wav(std::span<const std::uint8_t> data);
Result<AudioClip> decode_ogg(std::span<const std::uint8_t> data);
```

- WAV: `RIFF`/`WAVE`; поддерживаем `fmt` PCM (`audioFormat==1`) 8/16 бит,
  mono/stereo; прочие (WAVE_FORMAT_EXTENSIBLE c PCM sub-format) —
  по мере данных; иное (ADPCM/MP3-in-WAV) → error. 8-бит беззнаковый
  → int16 со сдвигом.
- OGG: стандартный Vorbis; stb_vorbis декодирует в float, конвертация в
  int16 (`clamp(-1,1)*32767`), сохраняем interleaved и родную частоту.

`src/audio/include/gl/audio/sound_bank.hpp`:

```cpp
using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
class SoundBank {
public:
    explicit SoundBank(Loader loader = {});
    // Резолв: нормализация (VFS-регистронезависимо); префикс
    // sounds/dialogs/ (если нет sounds/|music/); при отсутствии
    // расширения перебор .wav, затем .ogg. Кэш, в т.ч. промахов.
    std::shared_ptr<const gl::assets::AudioClip> get(std::string_view name);
    void clear();
private:
    Loader loader_;
    std::map<std::string, std::shared_ptr<const gl::assets::AudioClip>, std::less<>> cache_;
};
```

`src/audio/include/gl/audio/mixer.hpp`:

```cpp
class Mixer {
public:
    void set_output(int sample_rate, int channels); // из полученного SDL spec
    void set_master_volume(float v);                // 0..1
    void play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f);
    void mix(std::int16_t* out, int frames);        // real-time, без аллокаций
};
```

- `play` потокобезопасен: кладёт команду в SPSC-очередь; `mix`
  (аудио-поток) забирает команды, ведёт до N одновременных голосов
  (лимит 32, старейший/тишайший вытесняется при переполнении).
- Голос: линейный ресемпл `src_rate -> out_rate`, mono→оба канала, gain
  master×voice, сумма с насыщением (clamp int16). По завершении клипа
  голос освобождается.

`src/platform/include/gl/platform/audio_device.hpp`:

```cpp
class AudioDevice {
public:
    static Result<AudioDevice> open(gl::audio::Mixer& mixer);
    ~AudioDevice();
    // non-copyable/movable
};
```

- Запрашиваем `AUDIO_S16SYS`, stereo, 44100, с `SDL_AUDIO_ALLOW_FREQUENCY_CHANGE`;
  по полученному `spec` вызываем `Mixer::set_output(freq, channels)`.
- Callback: `SDL_memset`, `mixer.mix`, без аллокаций/блокировок.

## 5. Поток данных

1. Main thread: `D_PlaySound(name)` → `SoundBank::get(name)` (первый раз:
   `Loader` читает `GameVfs::read`, декодер → `AudioClip`, кладётся в кэш).
2. Main thread: `Mixer::play(shared_ptr<clip>, gain)` → SPSC команда.
3. Audio thread (SDL callback): забирает команды, микширует активные
   голоса в выходной буфер.
4. `shared_ptr<const AudioClip>` в команде/голосе держит буфер живым,
   пока голос не завершён; банк держит кэш на весь процесс.

Инвариант реального времени: `SoundBank` удерживает каждый
декодированный `AudioClip` (`shared_ptr`) на всё время жизни процесса,
поэтому освобождение `shared_ptr` голосом в аудио-callback'е (вытеснение
или завершение клипа) — это только декремент счётчика ссылок, но не
`free`/`delete` буфера; ни один `AudioClip` не уничтожается в callback'е.
Требование к вызывающему коду: держать клипы живыми, пока они могут
звучать (штатно это обеспечивает `SoundBank`); иначе последний сильный
`shared_ptr` может освободиться на аудио-потоке.

## 6. Формат вывода и ресемплинг

- Выход: `S16SYS` interleaved, stereo, фактическая частота устройства
  (обычно 44100 на desktop, 48000 на Android).
- Источники ресемплятся линейно к выходной частоте; mono дублируется в
  оба канала. Если устройство моно — стерео-источники сводятся
  `(L+R)/2`.
- Никакого дизеринга/эквалайзера в P8a.

## 7. Резолв имени и паритет

`D_PlaySound` получает строку вида `"Gmansut\v_hranilishe.ogg"` (с
расширением, без префикса). Реальный файл — `sounds/dialogs/<arg>`;
клиент собирает путь `sounds\dialogs\...` (`Client.dll`). Правило
`SoundBank::get` для P8a:

1. Нормализовать путь (VFS регистронезависим, `\`→`/`).
2. Если путь уже начинается с `sounds/` или `music/` — использовать
   как есть.
3. Иначе — префикс `sounds/dialogs/` (`D_PlaySound` = диалоговая
   озвучка).
4. Если с расширением файла нет — перебрать `.wav`, затем `.ogg`.
5. Иначе — `nullptr` и warning.

Точный порядок расширений и префикс клиента подтверждены research-задачей
(`docs/research/p8a-audio-core-sfx.md`, §5/§7): `Server.dll FUN_1404345c`
срезает `.xxx`, клиентский литерал пути — `sounds\dialogs\%s.wav`, но
поставляемые диалоговые ассеты в `sounds.pak` — только `.ogg` (0 `.wav`
под `dialogs/`). Поэтому `SoundBank` перебирает точное имя, затем `.wav`,
затем `.ogg`; для реальных `D_PlaySound`-аргументов (с `.ogg`) попадает
точное имя.

## 8. Ошибки и деградация

- Нет файла / ошибка декода → warning + тишина; игра продолжается.
- `SDL_OpenAudioDevice` не удался (headless/CI, нет устройства) →
  warning, аудио выключено; остальной запуск не ломается.
- `--no-audio` — аудио не инициализируется вовсе (CI/screenshot).
- `--master-volume` вне диапазона → тихо клампится `0..100` (без
  предупреждения); только нечисловое значение — ошибка парсинга (warning).
- Декодеры на битых данных возвращают `Result`-ошибку, без исключений.

## 9. Интеграция в glgame и CLI

- Заменить заглушку `play_sound` (`tools/glgame/main.cpp`) на
  `play_sound_effect(name)`: метод резолвит имя через `SoundBank`
  (правила §7, включая префикс `sounds/dialogs/`) и вызывает
  `Mixer::play(clip)` со стандартным gain (без отдельного диалогового
  gain).
- Аудио-контекст (`SoundBank`, `Mixer`, `AudioDevice`) — члены `Game`,
  открываются в `boot()` после монтирования VFS; при `--no-audio` не
  создаются, `play_sound` остаётся логом.
- `--play-sound <path>`: один раз воспроизвести звук на старте (для
  ручного гейта), после открытия устройства; путь — виртуальный с
  расширением (`sounds/...`, `music/...`) или диалоговый.
- `--master-volume <0..100>`: задать master gain; по умолчанию 100.
- Тесты-скриншоты/CI: `screenshot_mode_` не открывает устройство; для
  прочих headless достаточно `--no-audio`.

## 10. Тестирование и критерии приёмки

Автотесты:

- `gl_assets_tests`: `decode_wav` на синтетике — PCM16 mono/stereo,
  PCM8, разные sample rate; rejection malformed/не-PCM; корректные
  `frame_count`, частота, каналы.
- `gl_assets_real_tests` (при `GL_GAME_DIR`): декод реального WAV из
  `sounds.pak` и реального OGG (`music/gl*.ogg` и/или диалоговый);
  `frame_count>0`, `sample_rate>0`, `channels in {1,2}`.
- `gl_audio_tests` (новый, SDL-free): микс двух клипов; gain master/voice;
  clamp; линейный ресемпл и продвижение курсора; mono→stereo; лимит
  голосов/вытеснение; `SoundBank` резолв (точное, `.wav`, `.ogg`,
  регистр, промах) на fake `Loader`.

Команды проверки:

```powershell
cmake --build build
ctest --test-dir build --output-on-failure
# focused:
build\bin\gl_assets_tests.exe --test-case="*decode_wav*"
build\bin\gl_audio_tests.exe
build\bin\gl_assets_real_tests.exe --test-case="*decode audio*"
```

Ручной гейт (пользователь, агент не подтверждает):

- `build\bin\glgame.exe --play-sound "sounds/sunduk.wav"` — звук слышен;
- в игре открыть диалог с озвучкой — строки `D_PlaySound` слышны;
- `--play-sound "music/gl06.ogg"` — OGG-поток слышен.

Acceptance: полный `ctest` с `GL_GAME_DIR` зелёный; focused-наборы выше
проходят; manual gate — пользователь.

## 11. Файлы и сборка

- Новый статический lib `gl_audio` (`src/audio/`), линкует `gl_assets`.
- `third_party/stb/stb_vorbis.c` (+ `.h`) вендорится; подключается
  реализацией в `gl_assets` (отдельная TU, без правок заголовка).
- `src/platform` получает `audio_device.*` и линкует `gl_audio`+SDL2.
- `tools/glgame` линкует `gl_audio` и `platform`.
- CMake: новые цели/файлы, тест-бинарь `gl_audio_tests`.

## 12. Осознанные ограничения / отклонения

- Линейный gain вместо кривой DARE — калибровать в P8d.
- Резолв (префикс `sounds/dialogs/`, порядок `.wav`/`.ogg`) — правило
  P8a до подтверждения research.
- `D_PlaySound` = независимый one-shot; прерывание/приоритет диалогового
  канала и автоплей по `D_Say` — P8d.
- Нет зацикливания (эмбиент/музыка — P8b), нет 3D (P8c).
- Декод синхронный на main thread; кэш по пути. Для одного звука
  задержка приемлема; фоновую загрузку — при необходимости позже.
- `SoundBank` держит каждый декодированный клип и каждый промах на всё
  время жизни процесса; долгие сессии могут накапливать декодированный
  PCM (особенно 942 диалоговых OGG) — вытеснение/LRU запланировано на
  P8b/P8d.
