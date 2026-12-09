# P8c — Positional / 3D ambient design

Дата: 2026-12-09. Статус: implemented (automated green).

Research: `docs/research/p8c-positional-audio.md` (Task 1 плана). Решение: **D-121**.

## 1. Цель

Воспроизводить позиционные источники окружения из `BLK_SENV`
(`LvlEnvironment.sounds`) так, как в оригинале: 3D-затухание и панорама
относительно слушателя-камеры, гейтинг по расстоянию/радиусу и по
дню/ночи. Продолжение P8a/P8b. Не моделируются (deferred):
интервалы/планировщик, приоритеты каналов, `vol_b`, ось z.

## 2. Scope

Входит:

- `audio`: spatial-голоса в `Mixer` (мировая позиция источника, общий
  listener, per-frame distance-gain + L/R pan в пределах радиуса), и
  контроллер `Ambience` (эмиттеры из `LvlEnvSound`: активация по дистанции/
  радиусу, день/ночь-гейтинг; интервалы/приоритеты/`vol_b`/z — deferred).
- `glgame`: listener из **камеры** `LevelScreen` каждый кадр; запуск/стоп
  эмиттеров при загрузке/смене/выходе уровня; день/ночь из календаря.
- Research Task 1: точная семантика записи `BLK_SENV`, модель
  затухания/пана DARE, интервалы/приоритеты (из `Client.dll`; задокументированы,
  но не моделируются).
- Тесты: unit (маппинг/декод, spatial gain/pan, гейтинг), real
  `l1_1` (4 записи), manual audible gate.

Не входит (P8d/позже):

- глобальная карта и `.dsc` soundmap;
- точная кривая громкости DARE (используем найденную/линейную — см. §7);
- UI/погода, Android suspend/resume;
- физическое EAX/окклюзия/реверберация (DARE EAX) — учитываем только если
  research покажет, что оригинал реально использует EAX-параметры
  (`gv_sound_eax`).

## 3. Архитектура и слои

SDL только в `platform`/`tools`; `audio`/`assets` SDL-free.

```
assets/    LvlEnvSound (уже есть, P8b) — без изменений API
audio/     Mixer (spatial stream voices) + Ambience (эмиттеры) — SDL-free
app/       LevelScreen: отдаёт мировую позицию+ориентацию камеры (listener)
tools/glgame  связывание Ambience + камера + день/ночь
```

- `Ambience` в `audio` (знает `LvlEnvSound`, `Mixer`); `glgame` —
  координатор верхнего уровня.
- Listener — из камеры (`LevelScreen`/`glgame`), не из `audio`.

## 4. Research Task 1 (gates parity)

`docs/research/p8c-positional-audio.md` — из `Client.dll` (файл, SHA, RVA,
инструмент):

1. `FUN_120bcd1c` (RVA `0xbcd1c`, size 783) и `FUN_120bd02c`: логика
   активации/затухания/пана; listener pos (`+0x38/+0x3c`) и orientation
   (`+0x44/+0x50/+0x5c`); `_DAT_12131dcc/dc8/de0`, `DAT_12131dd0`.
2. In-memory запись источника (stride `0x3c`): позиция `+0xc/+0x10/+0x14`,
   радиус `+0x28`, флаги `+0x34` (бит `0x40`; биты `1/2` — день/ночь,
   сравнение с `_DAT_12131dcc/dc8`), тайминги `+0x4/+0x74/+0x78`, канал/
   приоритет.
3. **Маппинг 48-байт `BLK_SENV`-записи** (`path` + `x,y,z,radius,vol_a,
   vol_b,field6,field7,a,b,c,d`) → in-memory 0x3c запись: что есть что
   (`vol_a/vol_b` = день/ночь-громкость? `field6/7` = min/max интервал?
   `a,b,c` = флаги/приоритет?). Подтвердить данными `l1_1`.
4. Как записи заполняются из `BLK_SENV` (клиент/host/сообщение). Если
   статически не выводится — пометить unverified + предложить live-оракул
   (чтение памяти запущенной игры) как отдельный шаг; не выдумывать.
5. DARE 3D: `Set3DPosition` (pos+orientation), `Set3DFactors(-1,1,1)`,
   `Apply3D`, `ChannelSet3DPosition`, `SamplePlay3DEx`, `StreamPlay` —
   модель attenuation/pan (rolloff, min/max distance), единицы (мира vs
   экрана).

При расхождении с provisional (§7) — правки в spec/DECISIONS.

## 5. Данные

Используем существующий `gl::assets::LvlEnvSound` / `LvlEnvironment`
(P8b): `x,y,z,radius,vol_a,vol_b,field6,field7,a,b,c,d`. Research §4.3
даёт точный смысл; до подтверждения поля читаются как есть (не
переименовываем).

## 6. Listener = камера

Оригинал (`FUN_120bcd1c`): listener pos = `param_1+0x38/+0x3c` (мировые
координаты камеры в пикселях/тайлах), orientation vectors
`+0x44/+0x50/+0x5c`; `DARE_Set3DPosition`, `Set3DFactors(-1,1,1)`.
Порт: `LevelScreen` отдаёт мировую позицию центра камеры (и направление/up
для пана). Точные единицы (пиксели мира vs клетки) — research §4.1;
listener пересчитывается каждый кадр (как оригинал).

## 7. Затухание и панорама

Per-voice: позиция источника (мира) − listener → `dx,dy`; гейт по внешней
дистанции `outer=field7` (в оригинале слышно при `d²<=outer²`; порт использует
строгое `<`, см. §14). Внутри `outer` — attenuation и L/R-пан:
full-volume до `inner=field6` (DARE minDist, если `field6>0`), линейно до нуля
на `outer=field7` (DARE maxDistance), equal-power pan по `dx/outer`. Громкость
`vol_a` — базовый gain. Затухание/пан применяются **на чанк** (константа на
буфер микшера), не per-sample. Точная кривая DARE (rolloff, `Set3DFactors`)
не извлекается — осознанное отклонение (DECISIONS D-121/STATUS).

## 8. `Ambience` контроллер

- `Ambience(Mixer&, FileLoader, StreamFactory={})`; на `apply(const
  std::vector<LvlEnvSound>&)` создаёт эмиттеры: резолв пути, непрерывный
  loop-стрим, позиция, `inner=field6`, `outer=field7`, `vol_a`, флаги `c`.
- `update(listener_x, listener_y, day)` каждый кадр: выставляет listener и
  мьют по день/ночь-битам `c` (0x1/0x2), вызывает `collect()`. Громкость и
  панорама считаются в `Mixer` (см. §9).
- `stop()`; при отсутствии записей — no-op.
- Не реализованы (deferred): интервалы/планировщик, лимит/приоритет каналов,
  `vol_b`, ось z, точная кривая DARE сверх inner/outer.

## 9. Mixer (spatial)

Дополнение к P8b Mixer: spatial-голос хранит `world_x/world_y`,
`inner_radius`/`outer_radius` (= `field6`/`field7`), `base_gain`; за один
`mix` вычисляет `att*pan*base_gain` и применяет **константой на чанк** к
стерео стрима (L/R раздельно) при текущем `listener_` (atomic snapshot на
кадр), не per-sample. `set_listener` — main->audio через atomic snapshot (без
блокировок). Отдельного лимита/приоритета нет — общий пул/эвикция P8a/P8b.
Retire-очередь как P8b.

## 10. glgame/LevelScreen

- `LevelScreen` (или `glgame`) отдаёт `camera_world_center()` +
  `camera_forward/up` (мировые координаты; из камеры изо-вида). Точная
  формула — из существующего кода камеры (P1) + research единиц.
- `Game` держит `Ambience`; на `load_level`/`load-save` — `apply(sounds)`;
  каждый кадр после календаря — `update(camera..., day_night_factor>=0.5)`;
  при смене/выходе/ESC — `stop()` (как P8b soundscape).
- `--no-audio`/screenshot — без аудио.

## 11. Ошибки / деградация

- Пустой путь или `field7<=0` — запись пропускается (без загрузки).
- Резолв пути / открытие стрима не удались — warning + пропуск; игра идёт.
- Нет listener/камеры — эмиттеры тихие (или не стартуют).
- Underrun/ошибка стрима — тишина; для loop — повтор без падения.
- День/ночь-биты `c` (0x1/0x2) — только mute; интервалы/приоритет не
  реализованы и не тестируются.

## 12. Тестирование / приёмка

- Unit: decode/маппинг `l1_1` записей (synthetic+real), spatial gain/pan
  math (позиции/камера), `dist²<outer²` гейт, день/ночь-флаги,
  `inner=field6` vs `field3` (regression); fake streams для детерминизма.
- Real: `l1_1` → 4 записи; эмиттеры активируются в радиусе камеры.
- Manual (пользователь): позиционные звуки затухают/панорамируются при
  движении камеры/героя; день/ночь влияет.
- Полный `ctest` с `GL_GAME_DIR` — 23/23 (пройдено).

## 13. Файлы/сборка

- `src/audio/include/gl/audio/ambience.hpp`, `src/audio/src/ambience.cpp`.
- `src/audio/{include,src}`: spatial-расширение `Mixer` (или
  `spatial_mixer`), тесты `tests/audio/test_ambience.cpp`,
  `test_spatial.cpp`; real в `gl_audio_real_tests` (если нужно — env).
- `tools/glgame/main.cpp`, `src/app/...level_screen` (listener accessor).
- CMake: `gl_audio` источники/тест-кейсы.

## 14. Осознанные ограничения / отклонения

- Listener = камера (подтверждено `FUN_120bcd1c`); точные единицы/модель —
  research.
- Если DARE attenuation/pan/EAX не извлекается — provisional linear+equal-
  power (DECISIONS/STATUS), заменяется после live-оракула.
- Интервалы/рандом и приоритеты каналов — только если research подтвердит;
  иначе повторяем наблюдаемое поведение.
- EAX/окклюзия/реверберация — вне P8c, если не подтверждены.
- **Live oracle (2026-12-09):** маппинг 48 B→0x3c подтверждён из памяти
  `GoldenLand.exe`: `+0x18`=radius(field3, не затухание), `+0x1C`=vol_a,
  `+0x20`=vol_b, `+0x24`=field6, `+0x28`=**field7 (внешняя дистанция гейта)**,
  `+0x2C`=a, `+0x30`=b, `+0x34`=c(флаги), `+0x38`=d; listener=камера (cells).
  Точная кривая DARE (внутри `dare.dll`) не выводима → аппроксимация:
  full-volume до `inner=field6` (DARE minDist), линейно до 0 на `outer=field7`,
  equal-power pan, gain на чанк; `vol_a` — базовый gain. Задокументированное
  отклонение. **Не моделируются (deferred):** интервалы/планировщик, приоритет
  каналов, `vol_b`, ось z, граница `d²<=outer²` (порт: строгое `<`).
