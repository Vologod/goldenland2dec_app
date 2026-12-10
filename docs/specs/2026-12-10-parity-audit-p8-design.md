# Parity audit P8 (audio) — full re-verification design

Дата: 2026-12-10. Статус: approved (пользователь, 2026-12-10).

Первый срез программы полной ре-верификации P0–P8d. Решение: **D-124**.

## 1. Цель

Заново подтвердить каждый пункт P8a–P8d по оригинальным бинарникам и
live-памяти, сверить с реализацией/тестами порта, обновить
`parity-matrix` и сформировать приоритетный backlog. Production-код не
меняется; найденные расхождения — отдельные задачи.

## 2. Scope

Аудит покрывает все P8-пункты:

- **P8-1** Client импорты/вызовы DARE, роли `DARE_*` API.
- **P8-2** `D_PlaySound` (`0x1000007`) и диалоговая озвучка
  (`sounds/dialogs/`, резолв имени/расширений).
- **P8-3** Аудио path resolver (`FUN_120bef2c`): strip extension, порядок
  `.wav`→`.ogg`, casefold.
- **P8-4** `gv_sound_*` слоты/дефолты (music/effect/fading/EAX), откуда
  читаются (Server/Client/config), какие реально применяются.
- **P8-5** `BLK_SENV` формат и маппинг 48 B → in-memory `0x3c` (позиция,
  `radius`, `vol_a/vol_b`, `field6/field7`, `a,b,c,d`).
- **P8-6** Listener: позиция камеры, z, camera mode `+0x34`, ориентация
  (front/top), `Set3DPosition`/`Apply3D` каждый кадр.
- **P8-7** Музыка/день-ночь: `DARE_StreamCreateFile`/`StreamPlay`, флаги
  loop, day/night crossfade (`flags&3`), пороги.
- **P8-8** Scheduler: loop `0x80`, random interval `0x8`, `a,b`
  (децисекунды), первый запуск/overdue, громкость `vol_b`, таймеры
  `+0x04/+0x74/+0x78`, группы `+0x38`.
- **P8-9** `vol_a` (`+0x1c`) = EAX mix, `cfg=gv_sound_effect_vol`
  (`DAT_12106b08+0x8c`), `cfg==0`, объёмная шкала.
- **P8-10** DARE 3D: `SamplePlay3DEx`/`ChannelSet3DPosition`/
  `ChannelSet3DAttributes(360,360,100)`/`Set3DFactors(-1,1,1)`/
  `ChannelSetEAXMix`, порядок аргументов, единицы.
- **P8-11** DS3D distance/pan (dsound): min/max, rolloff=1, distance
  factor, `d>max`, tangent pan, near-field, speaker geometry assumption.
- **P8-12** EAX/reverb/occlusion/obstruction/doppler/cone: используются ли
  игрой (реальные параметры/вызовы), статус в порте.
- **P8-13** Порт: `src/audio`, `platform` AudioDevice, `glgame` wiring;
  unit/real/screenshot-тесты и покрытие каждого пункта.
- **P8-14** Manual audible gates P8a–P8d (статус, не подтверждается
  агентом).
- **P8-15** Android-готовность аудио (SDL backend, lifecycle) — только
  аудит текущего состояния (реализация — P9).

## 3. Метод и уровни evidence

- **Static (обязателен):** свежий разбор `Client.dll`, `Server.dll`,
  `GoldenLand.exe`, `dare.dll`, `dsound.dll`. `llvm-objdump`/Ghidra;
  в отчёте — файл, SHA-256, `ImageBase`, VA/RVA, инструмент, вывод.
  Декомпилятор — только с проверкой дизассемблером для регистровых
  аргументов/склеенных структур.
- **Data (обязателен для форматов):** реальные `l1_1`/ассеты, полные
  sweep'ы (0/N), не «на глаз».
- **Live (разрешён, где статики недостаточно):** read-only чтение памяти
  запущенного оригинала через расширение `tools/live` (см. §4).
- **Port (обязателен):** сверка кода и тестов; покрытие/пропуски.
- **Manual (пользователь):** audible gates; агент фиксирует только статус
  `open/passed by user`.
- Каждый пункт получает статус `verified/partial/unverified/missing/
  contradicted/superseded` и evidence-ссылки. Новый reverse — только для
  противоречий/load-bearing пунктов; иначе `unverified`, без догадок.

## 4. Live audio capture (`tools/live`)

Добавить read-only режим к существующему 32-bit `gl_live_capture`:

```text
gl_live_capture.exe --audio-scan --pid <pid> --out <file>
                    [--client <dll>] [--timeout <sec>]
```

- Attach как в `--scan-only`: без breakpoints; только
  `PROCESS_VM_READ`/`OpenProcess` + module enumeration; никогда
  `WriteProcessMemory`, remote threads, injection, DRM.
- Читает после загрузки уровня (пользователь запускает игру и уровень):
  - `Client.dll` base (ASLR-safe) и размер;
  - `DAT_12110f14` (RVA `0x110f14`) → manager; `+0x04` array, `+0x08`
    count; записи stride `0x3c`: `+0x04/+0x08` таймеры, `+0x0c..+0x14`
    позиция, `+0x18` radius, `+0x1c` vol_a, `+0x20` vol_b, `+0x24/+0x28`
    min/max, `+0x2c/+0x30` a/b, `+0x34` flags, `+0x38` group;
  - listener: `+0x38/+0x3c` клетки, `+0x44/+0x48/+0x4c` pos z,
    `+0x50..+0x64` orientation, `+0x34` camera mode;
  - `DAT_12106b08+0x8c` (effect volume, если читаемо);
  - таймеры `+0x74/+0x78`.
- Формат `gl-audio-live-1` (UTF-8, `key=value`, `#` provenance), без
  персональных данных; файл не коммитится (`.local/`/temp).
- Ошибки/недоступность → `.partial`/exit code; не фабриковать значения.
- 32-bit build тем же i686 toolchain; smoke `--help`.

## 5. Deliverables

- `docs/research/parity-audit-p8-2026-12-10.md`: таблица P8-1…P8-15,
  evidence, live-значения, расхождения, «что не проверено».
- `docs/research/parity-matrix.md`: заменить единственную stale-строку
  P8 на P8-1…P8-15 со статусами и ссылками.
- `docs/STATUS.md`: раздел «P8 audit backlog» — пункты с приоритетом
  **P0** (неверное поведение), **P1** (паритет кампании), **P2**
  (robustness/UI), **P3** (docs), acceptance, команда проверки,
  зависимости.
- `docs/DECISIONS.md`: **D-124** — политика полной ре-верификации
  (static/data/live/port/manual, словарь статусов, приоритеты, запрет
  догадок).
- `tools/live/gl_live_capture.cpp` + README: `--audio-scan`.

## 6. Критерии приёмки

- Каждый P8-пункт имеет статус и evidence (файл/SHA/RVA или live-ключ
  или test/decision); нет пунктов без источника.
- Live-захват `l1_1` записан (или `unverified` с причиной, если игра
  недоступна) и содержит manager/listener/camera mode/rec-поля.
- Static-команды воспроизводимы; DS3D/dsound SHA зафиксирован.
- Matrix/STATUS/D-124 обновлены; backlog приоритизирован.
- Production-код не изменён; `tools/live` собирается 32-bit, smoke OK.
- Docs UTF-8 без BOM/NUL; manual gates — пользователь.

## 7. Вне scope

- Исправление расхождений (отдельные задачи по backlog).
- Реализация EAX/occlusion/doppler/surround/camera mode 2.
- Полная live-ре-верификация других подпроектов (следующие срезы
  программы).
- Android lifecycle реализация (P9).

## 8. Риски / Open Questions

- Live может быть недоступен (игра не запускается/anti-debug/нет прав) →
  пункт `unverified` + backlog, без подгонки.
- `dsound.dll` версионно-зависим; SHA фиксируется, поведение может
  отличаться на другой ОС/железе.
- Speaker geometry в DS3D читается в runtime; порт использует stereo
  assumption — аудит фиксирует как `partial` при отсутствии live.
- Некоторые claims — только manual audible (агент не подтверждает).
