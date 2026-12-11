# P8-B17 — day/night ambience crossfade design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Реализация паритета по **P8-B3 Outcome B**. Research:
`docs/research/p8b3-daynight-policy.md`. Решение: **D-132**.

## 1. Цель

Привести day/night ambience к оригиналу: два loop-клипа (DARE samples) с
непрерывным фактором `f` (0..1): day gain `ambient_vol*f`, night
`ambient_vol*(1-f)`, без порога 0.5; start/stop fade 1000 ms; music остаётся
stream. Закрыть P8-B17 и P8-B3.

## 2. Evidence (original)

- `FUN_120afcac` — factor: 0 до 07/после 22, 1 в 08–20, линейные рампы 07/21.
- `FUN_120bc5a4`: day vol = `effect_vol*f`, night = `*(1-f)` каждый тик; старт
  day при `f>0`, night при `f<1`; стоп только при точных `f==0`/`1`;
  fade 1000 ms (`0x3e8`).
- Day/night loops — DARE `SampleLoad` (samples), music — `StreamCreateFile`.
- Порт сейчас: один stream, snap `>=0.5`, fade `gv_sound_fading` (300) —
  отклонение.

## 3. Scope

Входит:

- `audio::Soundscape`: два day/night `AudioClip` loops через `Mixer::play`;
  continuous gains; start/stop 1000 ms; `ClipProvider` для загрузки клипов.
- `apply(env, float factor)` / `set_day_night(float factor)`; bool overload
  для совместимости; `update()` управляет обоими voice.
- `glgame`: передаёт `sound_bank_->get` как ClipProvider; передаёт raw
  `day_night_factor()` без `>=0.5`.
- Тесты: crossfade/endpoints/restart/volume/stop; music stream без
  регрессий; full ctest.
- Docs D-132, P8-B17/B3 close, counts.

Не входит:

- Перевод music на sample; EAX; positional; UI/weather.
- Изменение `Mixer` (кроме использования существующих `play`/`set_gain`/`is_active`).

## 4. Модель

`Soundscape`:

```cpp
using ClipProvider =
    std::function<std::shared_ptr<const gl::assets::AudioClip>(std::string_view)>;
Soundscape(Mixer&, FileLoader, StreamFactory, ClipProvider clips = {});
void apply(const LvlEnvironment&, float day_night_factor);
void set_day_night(float factor);
void set_day_night(bool day); // wrapper 1.0/0.0
void set_ambient_volume(float);
void update();
```

- `apply`: music как раньше (stream); day/night клипы через `clips_(name)`
  (отсутствующий клип → warning, пропуск); сохранить factor; `update()`.
- `update()` для каждого ambient (day target `ambient_vol_*f`, night
  `ambient_vol_*(1-f)`):
  - target > 0 и voice неактивен/нет handle → `mixer.play(clip, 0.0f, true)`
    (or start), затем `set_gain(handle, target, 1000)` (fade-in);
  - target > 0 и активен → `set_gain(handle, target, 0)` только если target
    изменился (continuous, без лишних команд);
  - target == 0 и активен → один `set_gain(handle, 0, 1000)` (fade-out),
    затем voice деактивируется; при возврате factor в (0,1) — restart с
    fade-in 1000;
  - target == 0 и неактивен → ничего.
- `f==0`: day target 0, night `ambient_vol`; `f==1` наоборот. Fade 1000 ms
  фиксирован (не `gv_sound_fading`).
- `set_ambient_volume`: clamp; немедленно пересчитать targets (fade 0).
- `stop`: остановить music, day, night; collect.
- `music_playing()` по-прежнему про music.

`glgame`:

```cpp
soundscape_ = make_unique<Soundscape>(*mixer_, loader, StreamFactory{},
    [this](std::string_view n) { return sound_bank_->get(n); });
...
soundscape_->apply(env, factor);           // factor = day_night_factor(now)
...
soundscape_->set_day_night(day_night_factor(calendar_.now()));
soundscape_->update();
```

## 5. Тесты

- `soundscape apply` стартует music stream + оба ambient clip (если есть).
- factor 0.25: day voice ~25%, night ~75% (два клипа с разными константами,
  Mixer sum; ambient_vol=1); 0.5 → 50/50.
- f=0: day fade-out 1000 ms затем inactive; night full; f=1 обратное;
  возврат f=0.5 → day restart fade-in 1000.
- `set_ambient_volume` масштабирует оба; clamp.
- music stream/volume/stop без регрессий.
- glgame: raw factor passed (no `>=0.5`); `--help` без изменений.
- Full `ctest` с `GL_GAME_DIR`; manual audible gate (пользователь) —
  day/night crossfade.

## 6. Deliverables / D-132

- `src/audio/include/gl/audio/soundscape.hpp`, `src/audio/src/soundscape.cpp`,
  `tools/glgame/main.cpp`, `tests/audio/test_soundscape.cpp`.
- D-132: dual sample loops, continuous f/1-f, 1000 ms, music stream,
  Soundscape ClipProvider; P8-B17/B3 closed.
- STATUS/PROJECT/audit/matrix; P8-13 counts recomputed (port P8-7 likely
  becomes equivalent → 8/3/1).

## 7. Критерии приёмки

- Continuous crossfade f/1-f, two loops, 1000 ms endpoints; no 0.5 snap;
  music stream unchanged.
- Tests/full ctest green; real parser untouched; manual gate open.
- D-132; B17/B3 closed; counts consistent; no other backlog closure.

## 8. Риски

- Mixer play/set_gain async: start then set_gain must be ordered; retry if
  no voice; avoid duplicate starts (track handle/is_active).
- Sample clips memory: two ambient loops decoded and kept; acceptable for
  campaign loops (like original samples), document.
- Fades/endpoint silence must not click; 1000 ms linear fade (Mixer) matches.
- `ClipProvider` отсутствует (тесты/ошибка) → ambient skipped with warning,
  music still plays.
