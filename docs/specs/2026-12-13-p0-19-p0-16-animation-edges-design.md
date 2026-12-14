# P0-19 + P0-16 — animation edge fixes design

Дата: 2026-12-13. Статус: approved (пользователь, 2026-12-13).

Закрытие P0-19 (CSX frames floor) и P0-16 (`delay<=0 → 1`) из P0–P1
parity audit (D-138). Research: `docs/research/parity-audit-p0-p1-2026-12-13.md`
§P0-14…20. Решение: **D-141**.

## 1. Root cause (verified)

**P0-19** `Client.dll` `0x120215b4`/`0x120215f7`: `idiv ebp` →
`frame_count = image_height / frame_height` (floor), кадры
`y = 0, h, 2h, …`, **остаток отбрасывается**, короткого последнего кадра
нет. Порт `csx_frames.cpp:24-39` использует ceil и короткий последний кадр.

**P0-16** `Client.dll` `0x12021721`/`0x1202182a`: если `delay <= 0`,
`[obj+0x20]=[obj+0x24]=1`. Порт `animation.cpp:6` при `delay_ms==0`
возвращает кадр 0 (заморозка). Retail: 0/84 нулевых delay, 0/83
неделимых высот → влияния на текущих данных нет, но поведение неверно.

## 2. Scope

Входит:

- `slice_csx_frames`: `frame_count = height / frame_height` (floor),
  полные кадры, остаток отбрасывается. Сохранить guard `frame_height==0`
  или `> height` (порт-защита).
- `animation_frame_index`: `delay_ms==0 → 1` (эквивалент
  `[obj+0x20]=1`); `frame_count==0 → 0`.
- Unit-тесты `test_csx_frames.cpp` и `test_animation.cpp`.
- Docs: matrix P0-19/P0-16 verified; STATUS closed; D-141; research notes.

Не входит:

- P1-3 mapping (закрыт D-140); P0-16 person animations
  (`person_render.cpp` уже `delay>0?delay:1`).
- Изменение `LevelAnimation`/рендера.

## 3. Модель

`csx_frames.cpp`:

```cpp
    const auto frame_count =
        static_cast<std::size_t>(static_cast<std::uint64_t>(image.height) / frame_height);
    if (frame_count == 0) {
        return format_error("CSX frame slice: frame taller than the image");
    }
    std::vector<Image> frames;
    frames.reserve(frame_count);
    for (std::size_t i = 0; i < frame_count; ++i) {
        const std::uint32_t top = static_cast<std::uint32_t>(i) * frame_height;
        const auto offset = static_cast<std::size_t>(top) * image.width;
        const auto count = static_cast<std::size_t>(frame_height) * image.width;
        Image frame;
        frame.width = image.width;
        frame.height = frame_height;
        frame.rgba.assign(image.rgba.begin() + offset, image.rgba.begin() + offset + count);
        frames.push_back(std::move(frame));
    }
    return frames;
```

(Guard `frame_height > image.height` уже отсекает `frame_count==0`;
`frame_count==0` оставить защитой.)

`animation.cpp`:

```cpp
std::size_t animation_frame_index(std::uint64_t elapsed_ms, std::uint32_t delay_ms,
                                  std::size_t frame_count) {
    if (frame_count == 0) return 0;
    const std::uint64_t delay = delay_ms == 0 ? 1 : delay_ms;
    return static_cast<std::size_t>((elapsed_ms / delay) % frame_count);
}
```

## 4. Тесты

`test_csx_frames.cpp`:
- 2×6 / 2 → 3 кадра (без изменений).
- 2×6 / 4 → **1** кадр высотой 4; остаток 2 строки отброшен
  (заменить `last frame may be shorter`).
- 2×5 / 2 → 2 кадра высотой 2 (остаток 1 строка отброшен) — новый кейс.
- invalid/empty guards без изменений.

`test_animation.cpp`:
- `delay==0` → 1 ms: `(0,0,4)==0`, `(1,0,4)==1`, `(4,0,4)==0`,
  `(501,0,4)==1`.
- `frame_count==0` → 0; остальные кейсы без изменений.

## 5. Deliverables

- `src/assets/src/csx_frames.cpp`; `src/render/src/animation.cpp`.
- `tests/assets/test_csx_frames.cpp`; `tests/render/test_animation.cpp`.
- `docs/research/parity-audit-p0-p1-2026-12-13.md`,
  `docs/research/parity-matrix.md`, `docs/STATUS.md`,
  `docs/PROJECT.md`, `docs/DECISIONS.md` **D-141**.
- Spec/plan.

## 6. Критерии приёмки

- Floor-нарезка (без короткого кадра), remainder dropped; `delay==0`
  эквивалентен 1 ms.
- Unit-тесты зелёные; `l89_1_a` `anim_4` 50 кадров (41700/834) остаётся.
- Full `ctest` с `GL_GAME_DIR` зелёный.
- Matrix P0-19/P0-16 verified; STATUS closed; D-141; tally
  `19 verified / 11 partial / 1 unverified / 0 contradicted / 1 superseded`
  (P0-16 уже был verified до фикса, поэтому инкремент только от P0-19).
- Docs UTF-8.

## 7. Риски

- Floor меняет поведение только на неделимых высотах (retail 0/83;
  `l89_1_a` делится ровно).
- `delay==0` retail 0/84; изменение безопасно.
- Guard `frame_height > image.height` остаётся port-защитой (оригинал
  клампит); зафиксировать как residual.
