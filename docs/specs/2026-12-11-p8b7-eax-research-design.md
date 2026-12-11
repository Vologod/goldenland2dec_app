# P8-B7 — EAX reverb research (research-gated) design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

Закрытие P1 P8-audit **P8-B7** (EAX reverb). Research:
`docs/research/p8b7-eax.md` (Task 1 плана). Решение: **D-126**.

## 1. Цель

Определить, что реально делает EAX в оригинале на текущей системе: вызывает
ли игра EAX-параметры, как их обрабатывает `dare.dll`/DirectSound, и слышен
ли эффект. По результату — либо закрыть B7 как no-op с доказательством, либо
зафиксировать измеренную модель/параметры для отдельного implementation-spec.
Production-код в этом срезе не меняется.

## 2. Evidence (исходное)

- P8-аудит: Client импортирует `_DARE_SetEAXParameters@16` и
  `_DARE_ChannelSetEAXMix@8`; вызов `SetEAXParameters` гейтится
  `gv_sound_eax` (`0x120BD694–0x120BD6C1`, config `[0x12106AFC]+0x8C`);
  `ChannelSetEAXMix` вызывается per-source (`0x120BD4AF`) с `+0x1c`
  (`vol_a`). Дефолт `gv_sound_eax=1` (P8-аудит).
- `dare.dll` SHA
  `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31`,
  `DARE_SetEAXParameters` RVA `0x9900`, `DARE_ChannelSetEAXMix` RVA `0x9810`.
- `dsound.dll` (SysWOW64) SHA
  `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5`,
  v10.0.22000.2176; DS3D/EAX property-set support на Windows 11
  неочевидна — проверяется.
- Порт EAX не моделирует (`Mixer` не имеет reverb/EAX).
- Manual audible gate P8 — open.

## 3. Scope

Входит:

- Static Client: `gv_sound_eax`, источник `env/vol/decay/damp`, момент
  вызова, `ChannelSetEAXMix` (`vol_a`), привязка к уровням/конфигу.
- Static DARE: `SetEAXParameters`/`ChannelSetEAXMix` — какие
  DirectSound property sets/IDs/структуры, error handling, software vs
  property path, сохраняются ли значения при ошибке.
- Static/live dsound: поддержка EAX/DS3D property sets на SHA; возвраты
  unsupported/ошибки; реальный эффект.
- При статической неоднозначности — 32-bit read-only harness:
  `dare.dll` + известный WAV + EAX on/off + WASAPI loopback; сравнить
  хвост/затухание. Без записи в процесс, инъекций, DRM.
- Manual: пользователь может сравнить `gv_sound_eax=1/0` (если UI/config
  позволяет).
- Обновление STATUS/PROJECT/backlog, D-126.

Не входит:

- Реализация reverb/EAX в порте (при outcome C — отдельный spec/plan).
- Полный EAX 1/2/3/4 набор, occlusion/obstruction.
- Изменение `vol_a`/scheduler (P8-B14).

## 4. Research gates (Task 1)

`docs/research/p8b7-eax.md`:

1. **Client:** дизасм `0x120BD694–0x120BD6C1` и call site
   `DARE_SetEAXParameters`: аргументы (`env, vol, decay, damp`), откуда
   берутся (конфиг/уровень/константы), условие `gv_sound_eax`.
   `ChannelSetEAXMix` на `0x120BD4AF`: источник `+0x1c`, значения.
2. **DARE:** Ghidra/objdump `0x10009900`/`0x10009810`; определить:
   - использует ли `IDirectSoundBuffer::SetFX`/property set
     (`DSFX_I3DL2REVERB`, `DSPROPERTY_EAX...`), какие GUID/IDs;
   - что происходит при ошибке (`DSERR_UNSUPPORTED`): сохраняет ли
     параметры и продолжает, или эффект отсутствует;
   - как `ChannelSetEAXMix` влияет на wet/dry.
3. **dsound:** статически/через capability probe определить поддержку
   используемых property sets на текущем SHA; если DARE вызывает
   unsupported — зафиксировать no-op.
4. **Live/manual:** если статически неоднозначно, собрать 32-bit harness:
   `LoadLibrary(dare.dll)`, `DARE_Init`, `SampleLoad` (WAV), loop, EAX
   on/off; WASAPI loopback записывает систему; сравнить RMS хвоста
   (после конца клипа) и спектр. Файлы capture — temp, не коммитятся.
   Пользователь может подтвердить/опровергнуть audible эффект.
5. **Outcome:** явно A/B/C (см. §5) с evidence; при неудаче — unverified,
   без догадок.

## 5. Outcomes

- **A. no-op/unsupported:** DARE вызывает property set, но dsound
  возвращает unsupported/игнорирует; либо эффект не слышен и нет
  модификации сигнала. → D-126 закрывает P8-B7 как no-op; порт не
  меняется; в STATUS/matrix зафиксировать evidence.
- **B. активен, но параметры/эффект малы или не влияют на игровой
  микс:** записать mapping/измерения, перевести B7 в P2/P3 backlog или
  закрыть с обоснованием.
- **C. активен и нужен паритет:** этот срез даёт извлечённые параметры и
  измеренную модель (IR/параметры); реализация — отдельный spec/plan
  (reverb DSP), без встраивания в этот срез.

## 6. Harness (только если нужен)

- 32-bit (i686) read-only; `tools/live/eax_probe.cpp` (не коммитится exe).
- `DARE_Init(0,44100,0,0)`, `DARE_SampleLoad`, `DARE_SamplePlayEx`,
  `DARE_SetEAXParameters(env,vol,decay,damp)`, `DARE_ChannelSetEAXMix`.
- WASAPI loopback: отдельный recorder (64-bit или PowerShell) пишет
  default output; сравнить `EAX on` vs `off` (RMS хвоста, спектр).
- Если EAX unsupported — harness фиксирует код ошибки/поведение; это и
  есть no-op evidence.

## 7. Deliverables

- `docs/research/p8b7-eax.md` — Client/DARE/dsound evidence, outcome A/B/C,
  параметры, измерения, что не проверено.
- `docs/DECISIONS.md` **D-126** — outcome и решение по B7.
- `docs/STATUS.md` — P8-B7 статус (closed no-op / backlog) и residual.
- `docs/PROJECT.md` — P8 row audit/backlog update.
- Harness (если использован) — `tools/live/eax_probe.cpp` + README,
  32-bit build, exe/captures не коммитятся.

## 8. Критерии приёмки

- Client call site/arguments and `gv_sound_eax` evidence with RVA.
- DARE property-set/API behavior with RVA; dsound support/no-op evidence.
- Явный outcome A/B/C; при A — B7 закрыт, production-код не изменён.
- При B/C — параметры/mapping и рекомендация отдельного spec; B7 не
  закрывается ложно.
- Docs UTF-8; manual audible gate — пользователь.

## 9. Риски / Open Questions

- Windows 11 может не поддерживать EAX property sets; тогда оригинал тоже
  no-op (при условии, что DARE не имеет software fallback).
- DARE может иметь собственный software reverb — статически проверяется.
- Loopback зависит от аудиоустройства; если недоступен — статический
  outcome + unverified audible.
- `gv_sound_eax` может быть выключен в пользовательском конфиге; проверить
  runtime/config, не только дефолт.
