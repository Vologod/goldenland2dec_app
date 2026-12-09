# P8b — Music + day/night ambient design

Дата: 2026-12-09. Статус: approved (design), реализация не начата.

Research: `docs/research/p8b-music-ambient.md` (Task 1 плана). Решение: **D-120**.

## 1. Цель

Воспроизводить музыку уровня и день/ночь эмбиент из `BLK_SENV` так, как это
делает оригинал: музыка — потоково (OGG) с зацикливанием, эмбиент — лупы с
переключением день↔ночь и плавным фейдом, громкости из конфига. Это
продолжение P8a (audio core + SFX).

## 2. Scope

Входит:

- `assets`: экспонировать `LvlEnvironment` из `BLK_SENV` (music, day_ambient,
  night_ambient, записи позиционных источников как raw для P8c).
- `audio`: потоковый PCM `StreamSource` + `open_stream` (OGG через `stb_vorbis`, WAV) с
  декод-потоком и SPSC-кольцом; луп; ресемпл к частоте устройства на
  worker-потоке; расширение `Mixer` (stream-голоса, луп sample-голосов,
  handles/stop/fade); контроллер `Soundscape` (музыка + день/ночь эмбиент,
  громкости, фейд).
- `tools/glgame`: чтение `gv_sound_*` из конфига; `apply(env)` при
  загрузке уровня/сейва, `stop()` при смене/выходе, обновление день/ночь
  каждый кадр, `--no-audio`/screenshot без звука.
- Тесты: unit parse `LvlEnvironment` (synthetic+real), path-резолв,
  ring/frame-pull/loop (fake source), громкости/фейд, day/night switch;
  real декод OGG (`music/gl06`) и WAV-луп.

Не входит (отдельные подпроекты):

- глобальная карта и её `.dsc`-soundmap (`music/environment r g b "path"`,
  таблицы `client+0x19170/88/8c`) — экрана карты в порте нет;
- позиционные источники `BLK_SENV` (3D/затухание/пан) — P8c;
- UI-виджеты/клики, погода, Android suspend/resume — P8d;
- точная кривая DARE-volume (используем линейный gain; research уточнит).

## 3. Архитектура и слои

Порядок зависимостей по `AGENTS.md`: SDL только в `platform`/`tools`.

```
assets/    parse_lvl -> LvlEnvironment (music/day/night/sounds)
audio/     StreamSource/open_stream (поток PCM), Mixer (stream+sample голоса), Soundscape
platform/  AudioDevice (callback -> Mixer::mix) — без изменений API
tools/glgame  Soundscape wiring; config gv_sound_*
```

- `audio` зависит только от `assets`+std; SDL-free.
- `Soundscape` живёт в `audio` (не в `game`/`app`), чтобы не нарушать слои;
  `glgame` — координатор верхнего уровня.
- `LvlEnvironment` — в `assets` (парсинг формата), без аудио-зависимостей.

## 4. Данные: `LvlEnvironment`

`src/assets/include/gl/assets/lvl.hpp`:

```cpp
struct LvlEnvSound {           // 48-байтовая запись BLK_SENV (для P8c)
    std::string path;
    float x = 0, y = 0, z = 0, radius = 0;
    float vol_a = 0, vol_b = 0, field6 = 0, field7 = 0;
    std::uint32_t a = 0, b = 0, c = 0, d = 0;
};
struct LvlEnvironment {
    std::string music;         // напр. "music\\GL06.wav"
    std::string day_ambient;   // "sounds\\ambience\\...\\dayloop.wav"
    std::string night_ambient; // "...nightloop.wav"
    std::vector<LvlEnvSound> sounds;
};
struct LvlData { /* ... */ LvlEnvironment environment; };
```

- `parse_lvl` сейчас только валидирует `BLK_SENV` (skip 16 header, u32 count,
  3 строки, count×(путь + 48 байт)); меняем на полный разбор в
  `LvlEnvironment`. 16-байтовый header — непрозрачный (в `l1_1`
  `{-1,-1,-1,-1}`), не интерпретируем.
- `LevelLoader`/`Level` копирует `environment` (для применения в glgame).

## 5. Резолв пути аудио (паритет)

Оригинал (`Client.dll` `FUN_120bef2c`, RVA `0xbef2c`): копирует путь, срезает
завершающее 4-символьное расширение (`.xxx`), затем перебирает список
расширений из таблицы `Client.dll .data` `PTR_DAT_120f9040` (массив указателей
на строки) и берёт первый существующий файл через файловый vtable.

Реализация `audio::resolve_audio_path(loader, name)`:
1. Нормализовать (`normalize_virtual_path`).
2. Если путь уже оканчивается на известное аудио-расширение (`.wav`/`.ogg`) и
   файл существует — вернуть его.
3. Иначе срезать `.xxx` (если последние 4 символа — `.<ext>`) и перебрать
   кандидатов `base + ext` в порядке расширений. Порядок — **`.wav`, затем
   `.ogg`** (подтверждено research Task 1: массив `PTR_DAT_120f9040` =
   `.wav`, `.ogg`, sentinel; поэтому `music\GL06.wav` → пробуем `gl06.wav`
   (нет) → `gl06.ogg` есть; `dayloop.wav` найден сразу).
4. Не найдено — `std::nullopt` + warning.

`SoundBank` (P8a, для SFX) не меняется; для музыки/эмбиента используется
отдельный резолвер (они не `sounds/dialogs/`).

## 6. Потоковый PCM: `StreamSource` + `open_stream`

`src/audio/include/gl/audio/stream_source.hpp` (интерфейс) и
`audio_stream.hpp` (фабрика):

```cpp
class StreamSource {                 // интерфейс; конкретная реализация — в .cpp
  public:
    virtual ~StreamSource() = default;
    virtual int pull(std::int16_t* out, int frames) = 0; // audio-thread
    virtual bool finished() const = 0;                   // не-loop достиг EOF
    virtual void request_stop() = 0;                     // main thread
    virtual bool valid() const { return true; }
};

enum class StreamFormat { wav, ogg };

std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format,
    bool loop, int out_rate);
```

- Конкретная реализация (в `audio_stream.cpp`) владеет worker-потоком;
  деструктор — `request_stop` + join worker. Копирование запрещено; поток
  открывается через `open_stream` и удерживается `shared_ptr`.
- `pull`: копирует до `frames` стерео S16 при `out_rate`; возвращает сколько
  кадров заполнено (0..frames); при underrun остаток — ноль.
- Аудио-поток взаимодействует только через виртуальные методы `StreamSource`.

Worker-поток (off real-time):
- Decode: OGG — `stb_vorbis_open_memory` + `get_samples_short_interleaved`;
  WAV — разбор `RIFF/fmt/data` и чтение PCM чанками.
- Конвертация каналов: mono→стерео (дублирование), стерео→стерео.
- Ресемпл источника к `out_rate` — **на worker** (линейная интерполяция),
  чтобы аудио-поток только копировал готовые стерео-кадры.
- Луп: на EOF и `loop` — seek в начало (`stb_vorbis_seek_start` / wav offset 0)
  и продолжать; иначе `finished=true`.
- SPSC-кольцо готовых стерео S16 кадров (например, 1 с при `out_rate`);
  producer — worker (заполняет, ждёт на `mutex`+`condition_variable` только
  при заполнении), consumer — аудио-поток (`pull`, без блокировок/аллокаций).
- Underrun: `pull` возвращает доступные кадры (остаток остаётся нулём);
  позиция не «убегает», продолжение после заполнения.

`Mixer::output_rate()`/`output_channels()` (2, stereo) дают `out_rate` для
`open_stream`.

## 7. Расширение `Mixer`

`src/audio/include/gl/audio/mixer.hpp` (дополнения; P8a API сохраняется):

```cpp
using VoiceHandle = std::uint32_t;
VoiceHandle play(std::shared_ptr<const gl::assets::AudioClip> clip,
                 float gain = 1.0f, bool loop = false);
VoiceHandle play_stream(std::shared_ptr<const StreamSource> stream, float gain = 1.0f);
void stop(VoiceHandle handle);
void set_gain(VoiceHandle handle, float gain, std::uint32_t fade_ms = 0);
void collect();               // main thread: освобождает retired (потоки/клипы)
int output_rate() const;
int output_channels() const;
```

- Командная SPSC-очередь (P8a) расширяется вариантами: `start_clip`,
  `start_stream`, `stop`, `set_gain`. Все команды — от main-потока,
  выполняются в `drain_commands()` на аудио-потоке (no alloc/lock).
- Голос: `handle`, `gain`→`target` с шагом фейда (per-sample, `fade_ms`),
  `loop` для sample (по EOF `pos -= frame_count`), stream — вызывает
  `stream->pull` в выходной буфер и применяет gain; не-loop EOF → deactivate.
- **Retirement:** stream-голоса держат `shared_ptr<const StreamSource>`;
  при deactivate/stop аудио-поток перемещает `shared_ptr` в SPSC-очередь
  retired; `collect()` (main thread) освобождает их → деструктор
  `StreamSource` (join worker) выполняется на main-потоке, не на аудио.
  Sample-клипы тоже могут освобождаться через retired (страховка, хотя
  `SoundBank` их удерживает).
- Границы: не более 32 голосов (как P8a), вытеснение старейшего; stream и
  sample — общий пул.

## 8. `Soundscape` (контроллер)

`src/audio/include/gl/audio/soundscape.hpp`:

```cpp
using FileLoader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;

class Soundscape {
  public:
    Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory = {});
    void set_music_volume(float v);   // 0..1
    void set_ambient_volume(float v); // 0..1
    void apply(const gl::assets::LvlEnvironment& env, bool day);
    void set_day_night(bool day);
    void update();                    // mixer.collect()
    void stop();
};
```

- `apply`: сохранить пути; если музыка изменилась — остановить старую и
  открыть новый stream (loop=true) с `music_gain`; установить день/ночь
  эмбиент соответственно (day/night), открыть/сменить loop-stream с
  `ambient_gain`.
- `set_day_night`: при изменении — crossfade:
  1. старый ambient: `set_gain(0, fade_ms)`;
  2. новый ambient: `play_stream(new_stream, gain=0)`, затем
     `set_gain(new_handle, ambient_gain, fade_ms)`.
  `Mixer` деактивирует голос, когда `target==0` и текущий gain достиг 0
  (плавно, per-sample). Никаких таймеров в `Soundscape` нет: голос
  self-removing по фейду. Если новый поток не открылся — старый остаётся
  играть (деградация), warning.
- `stop`: остановить музыку и эмбиент, `collect`.
- `set_music_volume`/`set_ambient_volume` — `set_gain(handle, vol, 0)` для
  активных (или сохранение для следующих). Громкости линейные `0..1`.
- Path-резолв через `resolve_audio_path(loader, name)`; формат по
  расширению (`.ogg`→ogg, иначе wav). Если stream открыть не удалось —
  warning, тишина.
- `factory` по умолчанию — `open_stream`; в тестах подменяется
  фейковым потоком для детерминизма.

## 9. Громкости и конфиг (паритет)

Из `Client.dll`/`Server.dll` (defaults): `gv_sound_music_vol=0x23 (35)`,
`gv_sound_effect_vol=100`, `gv_sound_speak_vol=100`, `gv_sound_fading=300`.
Маппинг P8b (линейно `value/100`, clamp 0..1):

- музыка → `gv_sound_music_vol` (default 35 → 0.35);
- эмбиент → `gv_sound_effect_vol` (default 100 → 1.0);
- фейд переключения → `gv_sound_fading` мс (default 300).

`glgame` читает ключи из `gl::core::Config` (`get_int`), с дефолтами выше.
Точный маппинг в DARE volume (кривая) — research Task 1; P8b применяет
линейный gain, расхождение фиксируется в `DECISIONS`.

## 10. Интеграция в glgame

- После `init_audio()` (P8a) создать `Soundscape(*mixer_, loader, factory)`;
  loader — `vfs_.read`.
- На успешной загрузке уровня (`load_level`) и после `--load-save`:
  `soundscape.apply(level.environment, day)` где `day =
  day_night_factor(calendar_.now()) >= 0.5f` (порог — provisional, research
  уточнит; при 0/1 факторе переключение очевидно).
- В игровом цикле каждый кадр: `soundscape.set_day_night(...)`;
  `soundscape.update()` (collect).
- При смене уровня/New Game/закрытии — `soundscape.stop()` до сброса уровня.
- `--no-audio`/screenshot — `Soundscape` не создаётся.
- Порядок членов в glgame: `mixer_ → sound_bank_ → soundscape_ →
  audio_device_`; при уничтожении объекты идут в обратном порядке —
  **device → soundscape → bank → mixer** (callback устройства останавливается
  первым, mixer уничтожается последним).

## 11. Ошибки / деградация

- Нет файла/декод не удался → warning, соответствующий поток тишины; игра
  продолжается.
- Worker-поток: любая ошибка декода → `finished=true`, `pull` даёт
  тишину; без исключений на аудио-потоке.
- Underrun → тишина на недостающих кадрах (без desync).
- `request_stop` идемпотентен; деструктор безопасен без `stop`.

## 12. Тестирование и критерии приёмки

Автотесты:

- `gl_assets_tests`: `parse_lvl` отдаёт `LvlEnvironment` (music/day/night/
  sounds) на синтетическом `BLK_SENV`; сохранение прежней строгой валидации.
- `gl_assets_real_tests`: `l1_1` → `music` = `music\GL06.wav`, day/night
  пути dayloop/nightloop, `sounds.size()==4` (или фактическое).
- `gl_audio_tests`:
  - `resolve_audio_path`: `.wav`→существующий `.ogg`; порядок `.wav`→`.ogg`
    (подтверждён research); промах.
  - `StreamSource`/`open_stream`: реальный короткий OGG/WAV стрим — `pull` даёт ненулевые
    кадры, луп повторяет (значения совпадают на стыке), `finished` для
    не-loop; `request_stop`/деструктор без зависаний.
  - `Mixer`: sample-loop (возврат к началу), stream-голос (pull→выход),
    fade (`set_gain` плавно), `stop`, retirement/`collect` (деструктор
    stream не на аудио-потоке — проверить флагом/счётчиком), handles.
  - `Soundscape` (fake stream factory + fake loader): apply ставит музыку и
    day-ambient; set_day_night переключает и делает crossfade (старый гасится,
    новый появляется); stop; громкости применяются.
- Real: `gl_assets_real_tests --test-case="*audio real*"` (+music stream).

Команды проверки:

```powershell
cmake --build build
build\bin\gl_audio_tests.exe
build\bin\gl_assets_tests.exe --test-case="*lvl*,*decode_wav*"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_assets_real_tests.exe --test-case="*audio real*,*lvl*"
ctest --test-dir build --output-on-failure
```

Ручной гейт (пользователь; агент не подтверждает):

- `glgame --level l1_1` — слышна музыка уровня (`gl06`), лупится;
- смена день/ночь (или `--sim-ms`/время) — эмбиент day↔night с фейдом;
- смена уровня/выход — музыка меняется/останавливается;
- `--no-audio` — тишина.

## 13. Файлы и сборка

- `src/assets/{include,src}/lvl.*` — `LvlEnvironment`.
- `src/audio/include/gl/audio/{audio_stream,soundscape}.hpp`,
  `src/audio/src/{audio_stream,soundscape}.cpp`.
- `src/audio/include/gl/audio/mixer.hpp` + `src/audio/src/mixer.cpp` —
  stream/loop/fade/handles/retirement.
- `src/audio/src/audio_path.cpp` (резолвер) + заголовок.
- `tools/glgame/main.cpp` — config `gv_sound_*`, `Soundscape` wiring.
- Тесты: `tests/audio/test_audio_stream.cpp`, `test_soundscape.cpp`,
  `test_audio_path.cpp`, доп. кейсы `test_mixer.cpp`;
  `tests/assets/test_lvl.cpp` (+ real).

## 14. Осознанные ограничения / отклонения

- Линейный gain вместо кривой DARE — research/P8d.
- Порог день/ночь = 0.5 (provisional), точная политика переключения —
  research.
- Эмбиент как поток (WAV) даже если оригинал мог использовать sample;
  наблюдаемое поведение (луп/фейд) совпадает.
- Глобальная карта и позиционные эмиттеры — вне P8b.
- Один источник музыки и один эмбиент-канал (day/night); layered/edit
  сцены — нет.
- **Инвариант освобождения sample-голосов:** голоса `AudioClip` освобождаются
  `clip.reset()` на аудио-потоке; это безопасно, потому что `SoundBank`
  удерживает каждый клип на всё время жизни процесса. Потоки, в отличие от
  клипов, освобождаются на main-потоке через retired-очередь и
  `Mixer::collect()`.
- **Инвариант резолва пути:** резолвер сначала пробует явный существующий
  `.wav`/`.ogg`, затем срезает расширение и перебирает `.wav`→`.ogg`.
  Оригинал всегда срезает расширение; расхождение возможно только если
  существуют оба файла `foo.wav` и `foo.ogg` (в поставляемых данных такого
  нет).

## 15. Research Task 1 (до кода; gates parity)

`docs/research/p8b-music-ambient.md`: порядок/набор расширений
`PTR_DAT_120f9040`; как `BLK_SENV` попадает в клиент (host/сообщение);
аргументы `DARE_StreamPlay` (loop) и параметры `gv_sound_fading`; механизм
эмбиента (stream vs sample) и политика переключения день↔ночь; маппинг
`gv_sound_*` в DARE volume. Расхождения фиксируются в `DECISIONS`.
