# P8c-followup — Ambient scheduling + `vol_b` design

Дата: 2026-12-10. Статус: approved (пользователь, 2026-12-10).

Продолжение P8b/P8c. Research: `docs/research/p8c-followup-ambient-scheduling.md`
(создаётся Task 1 плана), опирается на `docs/research/p8c-positional-audio.md`.
Решение: **D-122**.

## 1. Цель

Устранить расхождения P8c с оригиналом, подтверждённые user-oracle 2026-12-09:
`bulk` не должен звучать непрерывным loop-ом (periodic/rare), а громкость
позиционных источников должна браться из того поля, что читает клиент
(`+0x20`, `vol_b`), с учётом `gv_sound_effect_vol`. Это client-side
планировщик; DARE-кривая затухания/пана не входит.

## 2. Scope

Входит:

- `audio::Ambience`: планировщик источников как `FUN_120bc5a4` →
  `FUN_120bd02c`: loop (`c & 0x80`) vs one-shot; интервалы `a,b`
  (децисекунды) + случайный интервал (`c & 0x8`); гейт день/ночь при
  запуске; повторная постановка после окончания one-shot.
- Громкость: `vol_b` (`+0x20`), `0 → полная`, масштаб `cfg =
  gv_sound_effect_vol/100`; `cfg == 0` — позиционные звуки не стартуют.
  `vol_a` (`+0x1c`) — EAX-mix, не громкость; не моделируется.
- `Mixer::is_active(VoiceHandle)`: отличить «ещё играет» от «one-shot
  закончился»; `Voice::active` становится `std::atomic<bool>` (чтение с
  control-потока без гонки).
- `tools/glgame`: `set_effect_volume(effect_vol/100)`; передача `now_ms`
  (`SDL_GetTicks64()`, уже есть в цикле) в `Ambience::update`.

Не входит (отдельные подпроекты):

- **DARE кривая затухания/пана** (`dare.dll`, DirectSound3D/EAX):
  minDist/maxDist/rolloff, sentinel `−1/−101`, `Set3DFactors(−1,1,1)`.
  «mech слишком громкий» этим срезом не чинится: у `mech` `vol_b=1.0`;
  причина — provisional линейная кривая порта vs DARE. Следующий
  подпроект (research `dare.dll`).
- Группы `d` (`+0x38`): в `l1_1` все `d=0`; для `d!=0` источники
  планируются индивидуально (group-cap не моделируется).
- Случайное смещение позиции по кругу (флаг `0x4`), `0x40` (2D-запуск),
  `0x100` (моно-VAM), EAX-параметры, continuous day/night-кроссфейд
  интервала (нужен float-фактор; в `l1_1` флагов `0x1/0x2` нет).
- Пауза/Android lifecycle аудио.

## 3. Research-факты (источник истины)

`Client.dll` SHA-256
`FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`,
ImageBase `0x12000000`. Подтверждено дизассемблером
(`llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`):

- `FUN_120bd02c` (RVA `0xbd02c`): `0x120bd069 call 0x120bf800` (RVA
  `0xbf800` = обёртка `DARE_ChannelIsActive`), `0x120bd06e cmp eax,1;
  0x120bd071 je return` — **играющий канал не трогаем**; `0x120bd095
  cmp [rec+4],[this+0x78]; jae 0x120bd262` — `rec[+4] < prevFrame` →
  перепланировать и выйти, иначе — запуск (play path).
- Громкость: `0x120bd2bd fld [rec+0x20]`; `cfg =
  [DAT_12106b08+0x8c]`; `cfg==0` → `0x120bd2b7 je 0x120bd642` (выход без
  запуска).
- EAX: `0x120bd4a3 push [rec+0x1c]; call 0x120bf7c4` (RVA `0xbf7c4` =
  `DARE_ChannelSetEAXMix`) — `vol_a` не громкость.
- `FUN_120bcd1c` (RVA `0xbcd1c`): `0x120bcf08 fld [rec+0x20]`,
  `0x120bcfb0 fild [cfg+0x8c]; 0x120bcfb6 fmul [rec+0x20]` — та же
  громкость при обновлении listener.
- Интервалы/флаги: планировщик `FUN_120bc5a4`/`FUN_120bd02c` и live-оракул
  `BLK_SENV → 0x3c` (P8c research §7, live 2026-12-09): `a → +0x2c`,
  `b → +0x30`, `c → +0x34`, `d → +0x38`; `a,b` умножаются на `100` (мс);
  `0x8` — случайный интервал `[a*100, b*100)`, `0x80` — loop, `0x1/0x2` —
  night/day-only.

## 4. Данные (`l1_1`, verified)

| # | path | vol_a | vol_b | field6 | field7 | a | b | c |
|---|---|---|---|---|---|---|---|---|
| 0 | mech.wav | 1.0 | 1.0 | 4.1 | 63.8 | 25 | 40 | 0x80 (loop) |
| 1 | bulk.wav | 1.0 | 0.70 | 3.9 | 60.5 | 14 | 43 | 0x8 (random) |
| 2 | bulk.wav | 1.0 | 0.76 | 3.7 | 52.9 | 14 | 31 | 0x8 |
| 3 | bulk.wav | 1.0 | 0.70 | 3.4 | 50.4 | 12 | 31 | 0x8 |

`mech` — непрерывный loop; `bulk` — one-shot с паузой 1.4–4.3 s после
окончания клипа. Ассет `sounds\locations\bulk.wav` — один клип, не loop.

## 5. Архитектура и слои

```
assets/   LvlEnvSound (без изменений)
audio/    Ambience (планировщик, SDL-free) + Mixer::is_active (atomic flag)
tools/glgame  now_ms + gv_sound_effect_vol → Ambience
```

SDL только в `platform`/`tools`; `audio` остаётся SDL-free.

### 5.1 `Ambience` API

```cpp
using RandomFn = std::function<float()>; // [0,1)
Ambience(Mixer&, FileLoader, StreamFactory = {}, RandomFn = {});
void set_effect_volume(float v); // clamp 0..1; до apply
void apply(const std::vector<gl::assets::LvlEnvSound>& sounds);
void update(float listener_x, float listener_y, bool day, std::uint64_t now_ms);
void stop();
```

- `apply` резолвит путь и **загружает bytes один раз**; stream создаётся
  на каждый запуск (bytes переиспользуются). Ошибки резолва/загрузки —
  warning и пропуск источника (как P8c).
- `RandomFn` по умолчанию — собственный ГПСЧ (`std::mt19937`,
  seed от `std::chrono::steady_clock`); в тестах инъекция
  детерминированной последовательности.
- `update(now_ms)` — единственный владелец таймеров; `prev_ms`
  инициализируется первым вызовом.

### 5.2 Состояние эмиттера

```cpp
struct Emitter {
  Mixer::VoiceHandle handle = 0;
  std::shared_ptr<const gl::assets::Bytes> bytes;
  StreamFormat format = StreamFormat::wav;
  float x = 0.0f, y = 0.0f, inner = 0.0f, outer = 0.0f, gain = 1.0f;
  std::uint32_t flags = 0;
  std::uint32_t interval_min_ms = 0; // a*100
  std::uint32_t interval_span_ms = 0; // (b-a)*100 при 0x8 и a<b, иначе 0
  std::uint64_t next_ms = 0;
  std::uint64_t pending_deadline_ms = 0; // дедлайн материализации старта
  bool loop = false;
  bool muted = false;
  bool seen_active = false; // голос уже был активен после запуска
};
```

### 5.3 Планировщик (точная модель)

На `apply`: `next_ms = 0`; `prev_ms` не задан (`have_prev = false`).

На `update(x, y, day, now)`:
1. Если `!have_prev`: `prev_ms = now`, `have_prev = true`.
2. `mixer_.set_listener(x, y)`.
3. Для каждого эмиттера:
   - Если `handle != 0`:
     - `mixer_.is_active(handle)` → `seen_active = true`; обновить
       `mute` по фазе (для active loop с флагами `0x1/0x2`);
       продолжить.
     - `seen_active` (голос уже играл и закончился) → `handle = 0`;
       перейти к проверке `next_ms` (one-shot перепланируется).
     - иначе (`seen_active == false`) и `now >= pending_deadline_ms` →
       `mixer_.stop(handle)`, `handle = 0`, `schedule(now)`;
       продолжить. Это защита от wedge: поставленный, но так и не
       материализованный/отброшенный старт не блокирует эмиттер.
     - иначе — ждать (продолжить): старт поставлен, но аудио-callback
       ещё не подтвердил активность; перезапуск не выполняется.
   - `handle == 0` (закончился/не запускался/сброшен).
   - Если `next_ms > now` — продолжить.
   - Если `next_ms < prev_ms` — **просрочен**: `next_ms = now +
     interval()`; продолжить (играть в этом кадре нельзя).
   - Иначе `prev_ms <= next_ms <= now` — момент запуска:
     - гейт день/ночь: night-only (`0x1`) при `day==true`, day-only
       (`0x2`) при `day==false` → `next_ms = 1` (просрочено), продолжить;
       на следующем `update` это уйдёт в ветку `next_ms < prev_ms` и
       перепланируется через интервал (как оригинал);
     - `effect_volume <= 0` → `next_ms = now + interval()`, продолжить;
     - создать stream с `loop`; если не удалось →
       `next_ms = now + interval()`, продолжить;
     - `handle = mixer_.play_positional_stream(stream, x, y, inner,
       outer, gain)`; `seen_active = false`; `muted = false`;
       `pending_deadline_ms = now + grace`, где
       `grace = max(interval_min_ms, 250 ms)`; `next_ms` не менять. При
       `handle == 0` — `next_ms = now + interval()`.
4. `prev_ms = now`.
5. `mixer_.collect()`.

`interval()`:
```
base = a * 100
extra = (flags & 0x8 && a < b)
      ? std::llround((b - a) * 100.0 * rand01())
      : 0
return base + extra
```

`inner = field6` (если `<= 0` или `>= field7` → `0`), `outer = field7`.
`gain = (vol_b > 0 ? clamp(vol_b,0,1) : 1.0) * effect_volume`.

Обоснование поведения:
- первый звук — после одного интервала (начальный `+0x04` просрочен
  относительно `prevFrame`, оригинал планирует, не играет);
- one-shot перепланируется на первом кадре после окончания
  (`handle` неактивен, `next_ms` старый `< prev_ms`);
- loop, пока активен, не перезапускается (`ChannelIsActive==1`);
- ошибки/`cfg==0` перепланируются через интервал (порт-обработка без
  оригинала; документируется в research);
- поставленный старт, который не материализовался (голос отброшен или
  потерян), ограничен `pending_deadline_ms` и перепланируется
  (порт-обработка без оригинала; `grace = max(a*100, 250 ms)`).

### 5.4 `Mixer::is_active`

`Voice::active` → `std::atomic<bool>`; запись `active = true` —
дефолтный `seq_cst` store (функционально не слабее release), чтение в
`is_active` — `active.load(std::memory_order_acquire)`.
`bool Mixer::is_active(VoiceHandle) const` сканирует `voices_`,
сравнивая `handle` только после `active.load(acquire)`. `handle`
пишется аудио-потоком до `active=true` (seq_cst, функционально не
слабее release), поэтому чтение безопасно. `handle == 0` → `false`.

### 5.5 Проводка `glgame`

- `init_audio()`: после создания `ambience_` —
  `ambience_->set_effect_volume(std::clamp(effect_vol,0,100)/100.0f)`.
- `run_interactive()`: `ambience_->update(center.x, center.y, day, now)`,
  где `now` уже вычислен как `SDL_GetTicks64()`.
- Смена/загрузка уровня, ESC→меню, выход — существующий `stop()`
  сбрасывает таймеры (`have_prev=false`, `emitters_` очищаются).

## 6. Тесты

Unit (`tests/audio/test_ambience.cpp`, fake clock/rand/streams):

1. bulk-like (`0x8`, `vol_b=0.7`): `apply` не создаёт stream; первый
   запуск не раньше `a*100`; stream `loop=false`; после окончания —
   следующий запуск в `[a*100, b*100)` (rand=0 и rand≈1).
2. mech-like (`0x80`): stream `loop=true`; после запуска не
   перезапускается; при потере активности — перепланирование.
3. `vol_b` — эффективный gain; `vol_b=0` → полная громкость; `vol_a`
   игнорируется.
4. `set_effect_volume(0.5)` масштабирует gain; `0` — stream не
   создаётся.
5. day/night гейт при запуске (night-only не играет днём; запускается
   после смены фазы + интервала).
6. `stop()` останавливает активные и сбрасывает таймеры.
7. Ошибка открытия stream → повтор через интервал (нет busy-loop).

`tests/audio/test_mixer.cpp`: `is_active` true после `play`, false после
`stop`; false для чужого/нулевого handle.

Real: `l1_1` — 4 `environment.sounds` с ожидаемыми
`vol_b/field6/field7/a/b/c` (парсер P8b; существующий real-набор
`gl_assets_real_tests`). Полный `ctest` с `GL_GAME_DIR`.

## 7. Критерии приёмки

- Unit + Mixer-тесты зелёные; real `l1_1` поля совпадают.
- Полный `ctest` с `GL_GAME_DIR` — 0 failed.
- `glgame --help` без изменений.
- Research c RVA/дизассемблером; D-122; STATUS/PROJECT обновлены.
- Manual audible gate (пользователь): `bulk` периодический, не
  непрерывный; `bulk` тише прежнего (vol_b); `mech` по-прежнему может
  быть громче оригинала — это DARE-кривая (следующий подпроект).

## 8. Риски / Open Questions

- Начальное значение `+0x04` в оригинале live не снято (в P8c сняты
  поля записи, но не таймеры). Модель «просрочен → планировать»
  соответствует коду; фактическая задержка первого старта —
  provisional.
- Интервал измеряется от кадра обнаружения окончания one-shot
  (оригинал делает то же на первом кадре после `ChannelIsActive != 1`).
- Группы `d!=0`, `0x4`, `0x40`, `0x100`, day/night-кроссфейд интервала
  не моделируются (в `l1_1` не встречаются).
- Точная кривая DARE и «тишина mech» — отдельный подпроект.
