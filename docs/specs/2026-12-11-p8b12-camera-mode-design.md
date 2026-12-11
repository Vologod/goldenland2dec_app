# P8-B12 — dynamic camera mode / listener orientation design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Исправление P8-audit **P8-B12** (P1). Research: `docs/research/p8b12-camera-mode.md`
(Task 1 плана). Решение: **D-125**.

## 1. Цель

Привести позиционный аудио-listener к оригиналу: оригинал на реальном `l1_1`
работает с `camera_mode=2` (`listener z=30`, front `(0,0,−1)`, top `(0,−1,0)`),
а порт фиксирует mode 0/1 (`z=1.5`, front `(0,−1,0)`, top `(0,0,1)`). Это
меняет distance-gate/gain и pan. Нужно найти, кто и когда пишет `manager+0x34`,
и поддержать фактический режим (или постоянный mode 2, если динамики нет).

## 2. Evidence (исходное)

- Live `l1_1` (2026-12-10, PID 20272): `camera_mode=2`,
  `listener_pos=(69,69,30)`, `front=(0,0,−1)`, `top=(0,−1,0)`,
  `effect_volume=100`, 4 SENV-записи; mech `a=0` (runtime-мутация, P8-B14).
- `Client.dll` `FUN_120be6c4` (менеджер) ставит `+0x34=2` по умолчанию;
  `FUN_120bcd1c` читает `+0x34` и выбирает ориентацию:
  - modes 0/1: `+0x4c=1.5`, front `(0,−1,0)`, top `(0,0,1)`;
  - mode 2: `+0x4c=+0x40` (default `30.0f`), front `(0,0,−1)`,
    top `(0,−1,0)`.
- Писатель `+0x34` статически не найден (P8c §9). Host `GoldenLand.exe`
  получает менеджер через `GetClientAPI` (`param_2[9]`), поэтому может
  писать его; нужен targeted static/live разбор.
- Порт: `main.cpp:1063` передаёт `z=1.5`; `Mixer` использует
  mode0/1-константы; pan `x_ms=dx, z_ms=-dy`.

## 3. Scope

Входит:

- Research Task 1: найти писателей `manager+0x34` (Client.dll,
  `GoldenLand.exe`, live) и триггеры переключения; снять `+0x40` (z mode2)
  и z для mode 0/1.
- `Mixer`: generic listener `{x,y,z, front, top}`; distance/pan по
  listener-базису (`right = top×front`, `x_ms=dot(d,right)`,
  `z_ms=dot(d,front)`); старые overloads для mode0/1 сохранить.
- `Ambience`: listener overload/проброс z+orientation; `glgame`/`LevelScreen`
  определяют mode по триггеру; при отсутствии динамики — mode 2 default.
- CLI `--camera-mode 0|1|2` (тесты/диагностика; default auto).
- Тесты mode0/1 и mode2, real `l1_1`, full ctest, manual audible gate.

Не входит:

- EAX/reverb (P8-B7), occlusion/doppler/surround.
- Изменение логики камеры/зума/вида; новые экраны.
- P8-B14 runtime-мутация `+0x2C` (отдельный backlog).

## 4. Research gates (Task 1)

`docs/research/p8b12-camera-mode.md`:

1. **Client.dll:** все записи `+0x34` у менеджера (`DAT_12110f14`):
   decompiled grep (`+ 0x34) =`/`[reg+0x34]`), Ghidra xrefs; записать
   RVA/инструкции. Подтвердить constructor default 2.
2. **GoldenLand.exe:** host-писатели `manager+0x34`/`+0x40`; если
   статически не изолируются — отметить и перейти к live.
3. **Live watchpoint:** расширить `tools/live/gl_live_capture` read-only
   режимом наблюдения за `manager+0x34`/`+0x40` (hardware write
   breakpoint через debug attach **или** периодический sampler); пользователь
   переключает виды/камеру. Записать переходы значений, z, время.
   Read-only: без `WriteProcessMemory`/инъекций.
4. **Триггеры:** сопоставить mode с состоянием/видом камеры порта
   (`LevelScreen` camera: x,y,zoom; поворотов нет). Если динамики нет —
   зафиксировать постоянный mode 2 (соответствует live/default).
5. Если ни static, ни live не дают триггер — `unverified` + fallback
   mode 2; не выдумывать.

Все значения — с файлом/SHA/RVA/live-ключом и timestamp.

## 5. Модель и API

- `Mixer`:
  ```cpp
  struct Listener {
      float x = 0, y = 0, z = 0;
      float front_x = 0, front_y = -1, front_z = 0; // mode 0/1 default
      float top_x = 0, top_y = 0, top_z = 1;
  };
  void set_listener(const Listener&);
  ```
  `right = normalize(top × front)`; для positional:
  `x_ms = dot(d, right)`, `z_ms = dot(d, front)`, `r = sqrt(x_ms²+z_ms²)`,
  `azimuth = atan2(x_ms, z_ms)`; distance `d = |source−listener|`.
  Mode0/1: front `(0,−1,0)`, top `(0,0,1)` → старые значения
  (`x_ms=dx`, `z_ms=−dy`, stereo pan). Mode2: front `(0,0,−1)`,
  top `(0,−1,0)` → `x_ms=dx`, `z_ms=−dz` (top-down; pan от `dx`,
  `dy` в pan не входит).
- `set_listener(x,y)`/`(x,y,z)` остаются как mode0/1 convenience для
  тестов; production использует `Listener`.
- `Ambience`:
  - `update(const Mixer::Listener&, bool day, uint64_t now_ms)`;
  - старые overloads сохранить (z=0/mode0/1) для тестов.
- `glgame`/`LevelScreen`:
  - `game::camera_listener(const Camera&, int mode)` (или эквивалент),
    возвращает `Mixer::Listener`; mode 0/1: z=1.5; mode 2: z=30
    (или `+0x40`, если research покажет динамику).
  - mode определяет `game::camera_mode_from_state(...)` по
    исследованному триггеру; если триггер не найден — `kDefaultCameraMode=2`.
  - `--camera-mode 0|1|2` переопределяет auto для тестов/диагностики.

## 6. Тесты

Mixer unit:

- mode0/1: прежние pan/distance/z-кейсы (регрессия).
- mode2: listener `(0,0,30)` front `(0,0,−1)` top `(0,−1,0)`:
  - source `(0,0,0)` → `d=30`, pan center (x_ms=0,z_ms=30);
  - source east `(5,0,0)` → `x_ms=5`, `z_ms=30`, pan small right
    (`atan2(5,30)`), gain `min/d`;
  - source north `(0,5,0)` → `x_ms=0`, `z_ms=30` → center (dy не влияет);
  - source near listener in z (`(0,0,29)`) → near-field path exercised.
- `Listener` cross/product normalization; invalid/zero front/top fallback
  to mode0/1 constants (documented).
- Ambience: mode2 listener z test; old scheduler/volume/gate tests unchanged.
- Real `l1_1`: позции/записи не меняются; при mode2 mech дальше max →
  silent at the captured camera position; bulk gain ≈ min/d.
- glgame: `--camera-mode` parse/help; `--help` flags unchanged otherwise.
- Full `ctest` с `GL_GAME_DIR`; manual audible gate (пользователь).

## 7. Критерии приёмки

- Research: писатель/триггер mode (или доказанное отсутствие динамики)
  с RVA/live evidence; `+0x40`/z зафиксированы.
- Generic listener реализован; mode0/1 и mode2 unit-таблицы зелёные;
  real `l1_1`; full ctest 0 failed.
- `--camera-mode` работает; default соответствует оригиналу (mode2 при
  отсутствии динамики).
- D-125; STATUS/PROJECT/research обновлены.
- Manual audible gate — пользователь; агент не подтверждает.

## 8. Риски / Open Questions

- Host-писатель может быть недоступен статически; live watchpoint может
  не поймать переключение, если игра не меняет mode (тогда mode2 постоянный).
- Реальный `+0x40` может отличаться от 30 на других уровнях/видах.
- Pan mode2 (top-down) почти центрирован при больших z; это ожидаемо, но
  проверить manual-гейтом.
- `+0x2C` (P8-B14) не входит; live-значения `a` могут меняться независимо.
