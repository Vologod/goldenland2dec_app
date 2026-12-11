# P8-B5 — DS3D speaker geometry confirmation design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Закрытие P2 P8-audit **P8-B5**. Research:
`docs/research/p8b5-ds3d-geometry.md`. Решение: **D-130**.

## 1. Цель

Подтвердить, что оригинал на этой системе использует stereo-геометрию
`[-90°,+90°]`, принятую портом (P8-11 `partial`), или обнаружить другую
конфигурацию. Проверка — DARE speaker config + DS3D speaker angles, без
изменения production-кода.

## 2. Evidence (исходное)

- P8-11: DS3D distance/tan-pan извлечены; stereo `[-90,+90]` — assumption
  (P8-B5), `owner+0xac/+0xb0` (count/angles) читаются в
  `CMultiPan3dObject`/`FUN_510a656d`, но runtime-значения не сняты.
- DARE экспортирует `_DARE_GetSpeakerConfig@4`/`_DARE_SetSpeakerConfig@4`;
  `DARE_Init` создаёт DirectSound и listener.
- Порядок спикеров/углы зависят от `DSSPEAKER_CONFIG/GEOMETRY`
  (mono/stereo/headphone/quad/5.1/7.1; geometry wide/narrow).
- Порт: stereo `[-90,+90]` (Wine/DS3D), manual gate open.

## 3. Scope

Входит:

- Static DARE: `DARE_GetSpeakerConfig`/`SetSpeakerConfig`/`Init` — откуда
  конфиг, где хранится, вызывает ли `IDirectSound8::GetSpeakerConfig`;
  связь с CMultiPan `owner+0xac/+0xb0`.
- 32-bit read-only probe: `LoadLibrary(dare.dll)`, `DARE_Init`,
  `DARE_GetSpeakerConfig` → печать `DSSPEAKER_CONFIG/GEOMETRY`;
  без attach к игре, без записи в процесс.
- Опционально live: прочитать DARE-global конфиг из запущенной игры, если
  статически найден; иначе пропустить.
- Сопоставить config с углами (stereo wide `[-90,+90]`, иное — фиксировать);
  при возможности снять runtime angles через `owner+0xb0`.
- Update P8-11/B5, matrix, STATUS/PROJECT, D-130.

Не входит:

- Реализация surround/иной pan; изменение `Mixer`.
- EAX/occlusion.
- Новые live-интервенции сверх read-only.

## 4. Research gates

`docs/research/p8b5-ds3d-geometry.md`:

1. Disasm/decompile `DARE_GetSpeakerConfig`/`SetSpeakerConfig`/`Init`;
   записать RVA, глобал конфига, вызовы DirectSound.
2. Собрать 32-bit probe (`tools/live/speaker_probe.cpp`, exe ignored):
   ```
   LoadLibrary("dare.dll") -> DARE_Init(0,44100,0,0)
   DARE_GetSpeakerConfig(&config) -> print config/geometry
   DARE_Free()
   ```
   Запустить локально; записать вывод.
3. Если config = stereo/headphone: определить geometry (wide/narrow) и
   сопоставить с углами; static/Wine/dsound evidence для `[-90,+90]`.
   Если удастся, снять live `owner+0xb0` angles из игры (опция).
4. Если config surround/иная: зафиксировать, что порт stereo assumption
   неверен для этой системы → backlog.
5. Если probe/static не дают — unverified, без догадок.

## 5. Outcomes

- **A. stereo wide + angles confirmed** (probe/dsound/Wine/live):
  P8-B5 закрыт, P8-11 speaker-geometry поднят до verified/closed (с
  evidence).
- **B. другая конфигурация** (surround/narrow): P8-B5 open, backlog;
  port stereo assumption documented.
- **C. unverified** (probe/device недоступны): оставить partial, записать
  что нужно.

## 6. Deliverables

- `docs/research/p8b5-ds3d-geometry.md`.
- `tools/live/speaker_probe.cpp` (+ README, exe ignored), если используется.
- `docs/DECISIONS.md` **D-130**.
- Правки audit P8-11/B5, matrix, STATUS/PROJECT; план/checkboxes.

## 7. Критерии приёмки

- DARE config source/global с RVA; probe output; geometry→angles evidence.
- Outcome A/B/C; P8-11/B5 обновлены без overclaim.
- Production-код не изменён; docs UTF-8; manual gate не подтверждается.
