# P8-B14 — mech `+0x2C` runtime mutation design

Дата: 2026-12-11. Статус: approved (пользователь, 2026-12-11).

> **Актуализация (D-128):** гипотеза «runtime mutation» этого датированного
> spec снята — статика/live показали load-time обнуление `a` при `c&0x80`;
> порт отклоняется на loop-пути, фикс — **P8-B16**.

Закрытие P2 P8-audit **P8-B14**. Research:
`docs/research/p8b14-mech-interval.md`. Решение: **D-128**.

## 1. Цель

Объяснить расхождение `mech +0x2C` (`a`): SENV и prior live (2026-12-09)
показывали `25`, текущий live (2026-12-10/11) — `0`, при `b=40, c=0x80`.
Определить, кто и когда мутирует `+0x2C` (host fill → Client runtime), влияет
ли это на loop-поведение, и совпадает ли порт. Production-код не меняется.

## 2. Evidence (исходное)

- `BLK_SENV` `l1_1` mech: `a=25, b=40, c=0x80` (loop), bulk `a=14/12,
  b=43/31, c=0x08` (random interval).
- Prior live 2026-12-09 (`p8c`): mech `a=25`.
- Live 2026-12-10/11 (`--audio-scan`, PID 20272/18352/20492): mech `a=0`,
  bulk `a` стабильно 14/12; `c` не менялся.
- Порт: `Ambience` для loop (`c&0x80`) не использует `a`/`b`; one-shot bulk
  использует `a*100 + rand*(b-a)*100`.

## 3. Scope

Входит:

- Static: все записи `+0x2C`/`+0x30` в запись менеджера
  (`[manager+4]+i*0x3c`) в Client.dll и `GoldenLand.exe` (host fill).
- Live timeline: повторные read-only `--audio-scan` (≈1 s) на `l1_1`,
  зафиксировать `a,b,c,timer +0x04,id` до/после первого loop-play и/или
  reload уровня; пользователь может перезагрузить уровень.
- Port comparison: влияет ли мутация на loop/one-shot.
- Update audit B14, matrix, STATUS/PROJECT, D-128.

Не входит:

- Изменение кода порта (при ошибке — отдельная задача).
- P8-B2 (тело SENV-парсера), P8-B10 (group), новые live-интервенции сверх
  read-only `--audio-scan`.

## 4. Research gates

`docs/research/p8b14-mech-interval.md`:

1. **Static Client:** поиск записей `[record+0x2C]/[record+0x30]` (декомпилят
   `+ 0x2c) =`/`+ 0x30) =`, objdump) с базой `manager+4`/stride `0x3c`;
   определить, есть ли Client-код, обнуляющий `a` для `c&0x80`.
2. **Host:** Ghidra/objdump `GoldenLand.exe` для записей record `+0x2C/+0x30`
   после парсинга SENV; если статически не изолируется — отметить.
3. **Live timeline:** минимум 10 сэмплов (1 s) с одним `pid`; записать
   значения/время. Если `a` переходит `25→0`, зафиксировать момент
   относительно `+0x04`/первого play; если постоянно `0` — записать
   «host выставляет 0 для loop» или «мутация до загрузки», с evidence.
   При необходимости пользователь перезагружает уровень; tool не меняется.
4. **Port:** показать, что loop не читает interval; bulk использует.
5. Если переход не наблюдаем и static пуст — outcome C unverified, без
   догадок.

## 5. Outcomes

- **A. Runtime/Client-мутация или host-инициализация 0 для loop;**
  поведение порта (loop без interval) корректно → B14 закрыт, D-128,
  audit/matrix updated; код не меняется.
- **B. Порт ошибается (loop использует `a`, или one-shot mech):** завести
  отдельную P1/P2 задачу; в этом срезе код не менять.
- **C. Не выяснено:** оставить partial, записать необходимые данные
  (reload timing/host parser), без изменения кода.

## 6. Deliverables

- `docs/research/p8b14-mech-interval.md`.
- Правки audit P8-8/P8-14 references, matrix, STATUS/PROJECT.
- `docs/DECISIONS.md` **D-128**.
- План и checkboxes.

## 7. Критерии приёмки

- Static search + live timeline evidence (или документированная
  недоступность).
- Port comparison; outcome A/B/C; при B — отдельная задача.
- Audit/matrix/STATUS/PROJECT/D-128 обновлены.
- Production-код не изменён; docs UTF-8; manual gates не подтверждаются.

## 8. Риски

- `a` может быть изменён до первого сэмпла; reload нужен для окна.
- `--audio-scan` не показывает play-события; оценивать по `+0x04`/поведению.
- Host-писатель может быть недоступен статически; live остаётся основным.
- Мутация может быть безвредной для loop, но важной для one-shot; сравнить
  bulk как контроль.
