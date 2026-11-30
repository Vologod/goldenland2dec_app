# P5g — Visual `LE_CastMagic` design

Дата: 2026-11-27. Статус: approved (design), implementation not started.

Research: `docs/research/p5g-visual-cast-magic.md`. Решение: **D-118**.

## 1. Цель

Реализовать скриптовый натив `LE_CastMagic` (`0x2000002`) так, чтобы
поставляемые `.cs` спавнили визуальные заклинания `vis_light`, `vis_gods`,
`vis_elementals`, `vis_dark` в точке `(x, y)` с оригинальными back/front
CSX-анимациями, кадровым таймингом, оффсетами и слоями. Парсер `.mdf` —
общий для всех 97 файлов `magic.pak`.

## 2. Scope

Входит:

- `assets::parse_mdf` — SDL-free разбор `MDF ` формата (97/97).
- `game::MagicCatalog` / `game::MagicRuntime` — загрузка def по имени,
  активные визуальные эффекты, время жизни, без сейва.
- `script`: `NativeServices::magic.cast(name, x, y)`; натив
  `LE_CastMagic` → `supported` (39/65), возврат `0.0`.
- `app::LevelScreen` — спавн и рендер block2/block3 для 4 `vis_*`.
- `glgame` wiring + debug `--cast-magic <name> <x> <y>`; `glscript`
  wiring (лог/рантайм).
- Тесты: unit parser/runtime/native, real MDF 97/97, real script E2E,
  screenshot.

Не входит:

- книга заклинаний и каст игрока, мана, изучение, таргетинг;
- боевые/стат-заклинания, снаряды, урон/лечение, `LE_CastEffect`;
- `magic.scr`-геймплей (`time_apply`, `type_flags`, AP/EP, specials);
- звук `sounds/magic/*`;
- сохранение активных эффектов в сейв;
- блоки 0/1/4 и не-`vis_*` магии; анимации attack/idle.

## 3. Модель данных

`src/assets/include/gl/assets/mdf.hpp`:

```cpp
struct MdfKey {
    std::array<std::uint32_t, 10> words{};   // indexed by byte offset / 4
    std::uint32_t word(std::size_t byte_offset) const;
    float f32(std::size_t byte_offset) const;
};

struct MdfRecord {
    std::int32_t offset_x = 0;               // +0x00
    std::int32_t offset_y = 0;               // +0x04
    std::uint32_t frame_count = 0;           // +0x08
    std::uint32_t field_0c = 0;              // +0x0C
    std::uint32_t field_10 = 0;              // +0x10
    std::uint32_t field_14 = 0;              // +0x14
    std::uint32_t duration_ms = 0;           // +0x18
    std::string startsprite;                 // +0xF0 (UTF-8 after cp1251)
    std::string sprite;                      // +0x1F8
    std::vector<MdfKey> keys;
};

struct MdfFile {
    std::uint32_t timeline_ms = 0;           // MDF+0x04
    std::array<std::vector<MdfRecord>, 5> blocks;
};

Result<MdfFile> parse_mdf(std::span<const std::uint8_t> data);
```

Правила парсера:

- файл начинается с `"MDF "`; иначе `ErrorCode::format`;
- ровно 5 блоков; `count <= 5`; иначе format error;
- `key_count` и длины строк ограничены остатком файла; иначе format error;
- строки — `u32 length` + байты cp1251 → UTF-8;
- каждый `key` — 10 `u32`, порядок чтения из research §2;
- обязательный трейлер `u32 == 1`; отсутствие/иное значение → format error;
- весь файл должен быть прочитан ровно (без лишних байтов).

## 4. Runtime

`src/game/include/gl/game/magic_runtime.hpp`:

```cpp
struct ActiveMagic {
    std::string name;
    std::int32_t x = 0, y = 0;
    std::uint64_t start_ms = 0;
    const gl::assets::MdfFile* def = nullptr;
};

class MagicCatalog {
  public:
    using Loader = std::function<Result<gl::assets::Bytes>(std::string_view name)>;
    explicit MagicCatalog(Loader loader = {});
    Result<const gl::assets::MdfFile*> load(std::string_view name);
    void clear();
  private:
    Loader loader_;
    std::map<std::string, gl::assets::MdfFile, std::less<>> cache_;
};

class MagicRuntime {
  public:
    void set_catalog(MagicCatalog* catalog);
    Result<void> spawn(std::string_view name, std::int32_t x, std::int32_t y,
                       std::uint64_t now_ms);
    void update(std::uint64_t now_ms);
    std::span<const ActiveMagic> active() const;
    void clear();
  private:
    MagicCatalog* catalog_ = nullptr;
    std::vector<ActiveMagic> active_;
};
```

- `MagicCatalog` не владеет VFS: загрузчик задаёт вызывающий. `LevelScreen::load`
  создаёт его из `vfs_`, который переживает экран (никакого публичного
  `from_vfs`, возвращающего каталог с ссылкой на произвольный VFS).
- `MagicCatalog::load`: путь `magic/<name>.mdf` (имя как в `LE_CastMagic`);
  кэш по имени; ошибки чтения/парсинга возвращаются, спавн отклоняется.
- `MagicRuntime::spawn`: неизвестный MDF → `ErrorCode::format`-совместимая
  ошибка и лог warning; `active_` хранит `def` (стабильный адрес из кэша).
- `MagicRuntime::update`: удаляет записи, у которых
  `now_ms - start_ms > timeline_ms + 3000` (`zombie_time`).
- Новые Game/New Game/load → `MagicRuntime::clear()`.
- Сейв не пишет и не читает активные эффекты.

## 5. Натив и сервисы

`src/script/include/gl/script/native_registry.hpp`:

```cpp
struct MagicAccess {
    std::function<void(std::string_view name, std::int32_t x, std::int32_t y)> cast;
};
struct NativeServices { /* ... */ MagicAccess magic; };
```

`native_registry.cpp`:

- `native_cast_magic`: читает `(string, int, int)`; при наличии
  `services.magic.cast` вызывает его; всегда `std::int32_t{0}`
  (оригинал возвращает `0.0`; VM-приведение как у прочих нативов).
- Реестр: `0x2000002` = `supported`, арность 3; `0x2000000`/`0x2000001`
  остаются `unsupported` («requires world/effect runtime»).
- Ожидаемый supported count: **39/65** (было 38).

`glgame`: `services().magic.cast = [this](name,x,y){ request_cast_magic(name,x,y); }`
с очередью до кадра, где `level_` доступен; `glscript`: лог
`script magic: <name> <x> <y>`.

## 6. Рендер

`LevelScreen` получает:

```cpp
Result<void> cast_magic(std::string_view name, std::int32_t x, std::int32_t y,
                        std::uint64_t now_ms);
```

и владеет `MagicRuntime`, `MagicCatalog` и текстурами по `(def, sprite path)`.

Для каждого активного эффекта и каждого блока `2` (back) и `3` (front):

- для каждой записи с непустым `sprite` (commonsprite) загрузить
  `magic/bitmap/<sprite>` через CSX (`decode_csx`), кэш по пути;
- `frames = record.frame_count`; `frame_h = texture.height / frames`;
  если `frames == 0` или не делится — пропустить запись с warning (не падать);
- `keys.size() < 2` → пропустить запись с warning;
- `play_frames = keys[1].word(0x24)`;
  `delay_ms = keys[0].f32(0x04)`;
  `play_frames == 0` или `delay_ms <= 0` → пропустить запись с warning;
  `anim_ms = play_frames * delay_ms`;
- `local_ms = now_ms - start_ms`; номер кадра:
  `1 + min(play_frames - 1, floor(local_ms / delay_ms))`
  (играются кадры `1..play_frames`, кадр 0 пустой);
  после `anim_ms` — последний кадр;
- мир: `wx = x + record.offset_x`, `wy = y + record.offset_y`;
  экран: `screen = world_to_screen(wx, wy)`; якорь — bottom-center;
- opacity = `min(255, keys[0].word(0x14))`, `256` → `255`;
- draw order: block2 после статиков/анимаций уровня и до персон;
  block3 после персон/героя (вне масок); HUD поверх.
- Каждая запись не рисуется после своего `duration_ms`; эффект остаётся в
  runtime до `timeline_ms + 3000`, затем удаляется.

`glgame --cast-magic <name> <x> <y>`: при загруженном уровне вызывает
`LevelScreen::cast_magic` до первого кадра; для скриншотов без диалога.
Время спавна берётся из `LevelScreen::magic_clock_ms()` (часы рендера,
обновляются каждый кадр), а не `simulation().time_ms()`.

## 7. Ошибки

- Битый/неполный MDF: `format` error из `parse_mdf`; catalog не кэширует,
  runtime не спавнит, лог `warning`.
- Неизвестное имя (`magic/<name>.mdf` нет): `not_found`; натив всё равно
  `0.0` (как оригинал при lookup fail).
- Отсутствующий/битый CSX: запись пропускается, эффект продолжает жить,
  лог `warning`; остальные записи рисуются.
- Делимость `height / frames` не выполняется: запись пропускается.

## 8. Тестирование и приёмка

Unit / synthetic:

- `parse_mdf`: минимальный валидный файл; bad magic, count>5, обрезанная
  строка/key, отсутствующий/иной трейлер, лишние байты → format.
- parser: header/key offsets, `startsprite`/`sprite`, cp1251→UTF-8.
- `MagicRuntime`: spawn/update/expire (`timeline+3000`), `clear`,
  неизвестное имя, отсутствующий catalog.
- native: `LE_CastMagic` вызывает `magic.cast` с name/x/y и возвращает 0;
  registry: `0x2000002` supported, 39/65.
- VM E2E (synthetic `.cs`): вызов натива даёт один spawn.

Real data:

- `magic.pak` 97/97 `.mdf` парсятся; пофайловые `timeline`, block counts,
  record counts и sprite paths совпадают с research §4 (0/N).
- `vis_light`, `vis_gods`, `vis_elementals`, `vis_dark`: точные значения
  `timeline`, block counts, `frames`, offsets, `duration`, `delay`,
  `play_frames`, opacity.
- real `.cs` 5 диалогов: `parse_cs` даёт ровно 7 `LE_CastMagic` с точными
  `(name,x,y)` (статический разбор операндов); synthetic VM E2E даёт spawn.
- screenshot: `glgame --cast-magic vis_light 342 1152` и остальные 3 —
  эффект виден back/front; кадры меняются во времени (2 скриншота).

Команды проверки (после реализации):

```powershell
cmake --build build
build\bin\gl_assets_tests.exe --test-case="*mdf*"
build\bin\gl_assets_real_tests.exe --test-case="*mdf*"
build\bin\gl_game_tests.exe --test-case="*magic*,*cast_magic*"
build\bin\gl_script_tests.exe --test-case="*cast_magic*"
build\bin\glgame_screenshot_tests.exe --test-case="*cast_magic*"
ctest --test-dir build --output-on-failure
```

Manual gate (пользователь): визуальная сверка 7 сцен с оригиналом —
back/front, положение, размер, прозрачность, длительность.

## 9. Решения / риски

- D-118 фиксирует: opacity vs render mode (`key[0]+0x14`), bottom-center
  якорь, порядок слоёв, поведение после `timeline` — приняты как в §6;
  при расхождении с оригиналом на manual-гейте правится реализация и
  решение, без ослабления тестов.
- Риск: `magic/bitmap/<sprite>` может быть BMP (не CSX). Для `vis_*` все
  спрайты CSX; не-CSX спрайты грузятся через `decode_image` (BMP), но
  рендер-парity для них не заявляется в P5g.
- Риск: `zombie_time` может визуально что-то рисовать; P5g не рисует
  после `timeline`; проверяется manual-гейтом.
- Производительность: CSX-листы большие (до 240×13440); текстуры
  кэшируются по пути; кадр рисуется как sub-rect одного texture.

## 10. Handoff

Следующий шаг — план реализации (`writing-plans`) и задачи:

1. `parse_mdf` + unit/real тесты.
2. `MagicCatalog`/`MagicRuntime` + тесты.
3. Натив `LE_CastMagic` + registry + VM E2E; `glscript` wiring.
4. `LevelScreen::cast_magic` + рендер + screenshots.
5. `glgame` wiring + `--cast-magic`; real E2E 5 диалогов.
6. Финал: полный `ctest`, manual-гейт, D-118, STATUS/PROJECT.
