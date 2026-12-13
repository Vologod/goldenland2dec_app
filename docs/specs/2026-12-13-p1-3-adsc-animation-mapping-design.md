# P1-3 — ADSC animation mapping fix design

Дата: 2026-12-13. Статус: approved (пользователь, 2026-12-13).

Закрытие P1-3 (`contradicted`) из P0–P1 parity audit (D-138). Research:
`docs/research/parity-audit-p0-p1-2026-12-13.md` §0–§3. Решение: **D-140**.

## 1. Root cause (verified)

Оригинал (`Client.dll`):
- загрузчик `0x1202aa00…0x1202b240` строит массив `anims[i]` из
  `anim_<i>.csx` + `lao[i]` для `i = 0..max(number)`;
- рендер `FUN_1202d984`: `imul ecx,[desc+0x114],0x858` (`number`) →
  `&anims[number]` → `draw(anims[number], desc.x, desc.y)`.
- Эффективно: **для каждого ADSC-описания** файл `anim_<desc.number>.csx`,
  нарезка/тайминг по `lao[desc.number]`, позиция `(desc.x, desc.y)`;
  дубли `number` → один файл в нескольких позициях.

Порт (`level_loader.cpp:224-268`) сортирует описания по `number`, грузит
`anim_<sorted_index>` + `lao[i]` с `min(desc,lao)` → неверно на
`l3_2/l4_1/l4_2/l89_1_a` (audit §3). Данные (проверено):
`l3_2` [1,0,0]; `l4_1` [0,0]; `l4_2` [0,0]; `l89_1_a` [1,2,4,0];
`anim_4` 1400×41700, LAO=4, stale `lao[3]` height 834 → 50 кадров.

## 2. Scope

Входит:

- `level_loader.cpp`: грузить анимации **по `description.number`** (кэш по
  номеру), одна запись `LevelAnimation` на каждое описание (file order),
  без сортировки и без `min(desc,lao)`.
- `lao[number]` для height/delay; если `number >= lao.size()` — использовать
  последнюю запись (`lao.back()`; stale-поведение оригинала, inferred).
- Тесты: обновить `l1_1` (по number), добавить real-кейсы `l3_2`,
  `l4_1`, `l4_2`, `l89_1_a`.
- Docs: matrix P1-3 verified; STATUS закрыть P1-3; D-140; research note.

Не входит:

- P0-19 (CSX frames ceil vs floor) — отдельный P2.
- P1-10-repro (loader/asset sweep) — отдельный.
- Изменение `LevelAnimation`/рендера (frames копируются для дублей).

## 3. Модель

`level_loader.cpp`, заменить блок `if (!lao.empty()) {…}`:

```cpp
        if (!lao.empty()) {
            std::map<std::uint32_t, LevelAnimation> cache;
            std::set<std::uint32_t> failed;
            for (const LvlDescription &description : lvl->animations) {
                if (failed.count(description.number) != 0) continue;
                auto found = cache.find(description.number);
                if (found == cache.end()) {
                    const std::string path = pack_path(
                        level.pack,
                        "bitmaps/animated/anim_" + std::to_string(description.number) + ".csx");
                    auto data = vfs.read(path);
                    if (!data) {
                        warn("level '" + level.name + "': " +
                             contextual(data.error(), "skipping animation", path).message);
                        failed.insert(description.number);
                        continue;
                    }
                    auto csx = decode_csx(data.value());
                    if (!csx) {
                        warn("level '" + level.name + "': " +
                             contextual(csx.error(), "skipping animation", path).message);
                        failed.insert(description.number);
                        continue;
                    }
                    const std::size_t index = std::min<std::size_t>(
                        description.number, lao.size() - 1);
                    auto frames = slice_csx_frames(csx.value(), lao[index].height);
                    if (!frames) {
                        warn("level '" + level.name + "': " +
                             contextual(frames.error(), "skipping animation", path).message);
                        failed.insert(description.number);
                        continue;
                    }
                    LevelAnimation asset;
                    asset.number = description.number;
                    asset.delay_ms = lao[index].delay;
                    asset.frames = std::move(frames.value());
                    found = cache.emplace(description.number, std::move(asset)).first;
                }
                LevelAnimation animation = found->second;
                animation.x = description.x;
                animation.y = description.y;
                level.animations.push_back(std::move(animation));
            }
        }
```

Удалить `stable_sort` и warning `descriptions.size() != lao.size()`.
Добавить `#include <map>` и `#include <set>`.

Инварианты:
- `level.animations.size() == lvl->animations.size()` (кроме failed load:
  тогда меньше).
- Порядок = file order описаний.
- `number`/x/y из описания; frames/delay из файла `anim_<number>` и
  `lao[number]` (или `lao.back()` для out-of-range).
- Дубли `number` → отдельные записи, одинаковые frames (копия).

## 4. Тесты (`tests/assets/test_level_loader.cpp`)

- `l1_1`: перебрать описания LVL (parse_lvl) и `level->animations`; для
  каждого `number/x/y` совпадают; frames width/height/count и delay —
  из `anim_<number>.csx` и `lao[number]`.
- `l3_2`: 3 анимации, numbers `[1,0,0]`, позиции `(432,783)`,
  `(2087,230)`, `(579,-272)`; frames из `anim_<number>`, delay
  `lao[number].delay`.
- `l4_1`: 2 анимации, обе number 0, позиции `(57,305)`, `(1932,691)`,
  frames width == `anim_0` width.
- `l4_2`: 2 анимации, обе number 0, позиции `(2159,1789)`, `(2523,1577)`.
- `l89_1_a`: 4 анимации, numbers `[1,2,4,0]`, позиции из dump; для
  number 4 — frames width 1400, `frames.size() == 50`, `delay_ms == 100`
  (stale `lao[3]`, inferred).
- Гейт `GL_GAME_DIR`; тесты в `gl_assets_real_tests`.

## 5. Deliverables

- `src/game/src/level_loader.cpp`; `tests/assets/test_level_loader.cpp`.
- `docs/research/parity-audit-p0-p1-2026-12-13.md` (P1-3 fixed note),
  `docs/research/parity-matrix.md`, `docs/STATUS.md`, `docs/DECISIONS.md`
  **D-140**.
- Spec/plan.

## 6. Критерии приёмки

- Real-тесты `l1_1/l3_2/l4_1/l4_2/l89_1_a` зелёные; `l89_1_a` рисует
  `anim_4` (50 кадров).
- `level.animations` в file order, одна запись на описание, дубли
  корректны.
- Full `ctest` с `GL_GAME_DIR` зелёный; screenshot-тесты не сломаны.
- Matrix P1-3 verified; STATUS closed; D-140; docs UTF-8.

## 7. Риски

- Stale `lao.back()` для out-of-range number — inferred из ReadFile
  past-EOF; на retail только `l89_1_a`; записать residual.
- Дубли frames копируются (память); дублей мало (≤2 на уровень).
- P0-19 ceil/floor остаётся; `l89_1_a` 41700/834 делится ровно, влияния
  нет.
- Тесты декодируют несколько крупных CSX (1400×41700) — разово.
