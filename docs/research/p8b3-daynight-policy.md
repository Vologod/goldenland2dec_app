# P8-B3 — static Client/host day/night ambience policy

Дата: 2026-12-11. Задача: P8-B3 (закрытие provisional P8-7). Статус: completed
2026-12-11 (D-131, Outcome B) — static extraction, live attempt, port
comparison done.

Scope: day/night **ambience** (music vs day/night loop), factor source,
threshold, crossfade, stream-vs-sample, host/Client ownership. Positional
`c&0x1/0x2` is P8-B9 and out of scope. No production code changed.

## Binaries / tooling

| File | SHA-256 | Notes |
|------|---------|-------|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | ImageBase `0x12000000` |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | strings / natives |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | ImageBase `0x400000` |

Tools: `llvm-objdump` (intel syntax, RVA/float dump via PE section map),
`llvm-readobj` (section map), decompiled `.local/decomp/client/decompiled.c`
and `.local/decomp/server/decompiled.c`.

RVA→file mapping used for `.data1` (VA `0x12122000`, `PointerToRawData
0x107000`): `file = 0x107000 + (VA - 0x12122000)`. For `.data` (VA
`0x120f8000`, `PointerToRawData 0xf8000`): `file = 0xf8000 + (VA - 0x120f8000)`.

## Field / function / VA / role / evidence

| field / function | VA | role | evidence |
|---|---|---|---|
| ambient object (`DAT_12110f14`) | — | owner of the day/night loop + music slots | decompiled `FUN_120be6c4` (ctor) / `FUN_120bdb84`, `FUN_120bc5a4`, `FUN_120be250` |
| `+0x24` | — | **day** loop handle (DARE sample) | `FUN_120bc5a4` `0x120bc5f2..0x120bc701`; loader `FUN_120bd8ec` |
| `+0x28` | — | day loop path string | set/freed by `FUN_120bd8ec`; setter forwarded to `FUN_120bff54` |
| `+0x2c` | — | **night** loop handle (DARE sample) | `FUN_120bc5a4` `0x120bc701..0x120bc795`; loader `FUN_120bd79c` |
| `+0x30` | — | night loop path string | set/freed by `FUN_120bd79c` |
| `+0x1c` | — | music handle (DARE stream) | set/freed by `FUN_120bda3c`; used in `FUN_120be348`/`FUN_120be250` |
| `+0x20` | — | music path string | set/freed by `FUN_120bda3c` |
| `FUN_120bc5a4` | `0x120bc5a4` | per-tick day/night ambience volume/crossfade update | objdump `0x120bc5a4..0x120bccfb`; decompiled line 122954 |
| `FUN_120bcd1c` | `0x120bcd1c` | listener/mode update; per-element day/night crossfade | objdump `0x120bcd1c..0x120bd02b`; decompiled line 123234 |
| `DAT_12110ef8` | `.data` `0x12110ef8` (runtime ptr) | pointer to day/night clock proxy object | set `DAT_12110ef8 = local_18` (decompiled 132218); ctor `FUN_120b017c` |
| `FUN_120b017c` | `0x120b017c` | ctor of clock proxy, vtable `0x121311d0`, size `0x48` | objdump `0x120b017c`; decompiled 114517; vtable dump `0x121311d0` |
| vtable `+0xc` → `FUN_120afcac` | `0x120afcac` | **factor getter** (returns `float10`), continuous `f` | objdump `0x120afcac..0x120afd23`; called `0x120bc5dc`, `0x120bce53` |
| clock `+0x20/+0x24/+0x28` | — | hour / minute / second fed to getter | getter reads `[ecx+0x20/0x24/0x28]`; `FUN_120afaec` writes them (decompiled 114480-114490) |
| `FUN_120bd8ec` | `0x120bd8ec` | load day loop: `FUN_120bff54(...,1,0)` → sample, loop flag | decompiled 123701-123772; objdump `0x120bd9e4` |
| `FUN_120bd79c` | `0x120bd79c` | load night loop: `FUN_120bff54(...,1,0)` → sample, loop flag | decompiled 123623-123694; objdump `0x120bd894` |
| `FUN_120bda3c` | `0x120bda3c` | load music: `FUN_120bfc00(...)` → stream | decompiled 123779-123850; objdump `0x120bdb32` |
| `FUN_120bff54` | `0x120bff54` | load sample into slot; calls `FUN_120c0e78` with type `0` | objdump; decompiled 125502 |
| `FUN_120c0e78` | `0x120c0e78` | DARE loader: arg1 `0`=`DARE_SampleLoad`, arg1 `2`=`DARE_StreamCreateFile` | objdump `0x120c0fb4..0x120c114a`; decompiled 126367 / 126386 |
| `FUN_120bf800` | `0x120bf800` | handle state (`-1`/`0` invalid/stopped; else valid) | decompiled 125116 |
| `FUN_120bf710` | `0x120bf710` | (re)start/prepare channel | decompiled 125042 |
| `FUN_120bf884` | `0x120bf884` | set channel volume immediately | decompiled 125158 |
| `FUN_120bf5a4` | `0x120bf5a4` | fade-in to current volume over `N` ms (step `vol*50/N`) | decompiled 124968-125038 |
| `FUN_120bf2bc` | `0x120bf2bc` | fade-out to `0` over `N` ms (step `vol*50/N`) | decompiled 124818-124891 |
| `DAT_12106b08` | `.data` `0x12106b08` | `gv_sound_effect_vol` (default 100); master = `[+0x8c]` | decompiled 1382; used `0x120bc677` etc. |
| `DAT_12106b00` | `.data` `0x12106b00` | `gv_sound_music_vol` (default 35) | decompiled 1384; used `FUN_120bd680`, `FUN_120be348` |
| `DAT_12106af8` | `.data` `0x12106af8` | `gv_sound_fading` (default 300) — SFX teardown, **not** day/night | decompiled 1386; used `FUN_120be250` (123901/123907/123910/123913) |
| `DAT_12106b9c` | `.data` `0x12106b9c` | `gv_day_night` config (default 1); runtime gate `[+0x8c]` | decompiled 1336, 46176 |
| constants `0x12131dc8/0x12131dcc` | file `0x116dc8` / `0x116dcc` | `0.0` / `1.0` ambient thresholds | float dump |
| constants `0x12131dd8/0x12131de0/0x12131de8` | file `0x116dd8/0x116de0/0x116de8` | `100.0` / `1.0` / `0.0` (per-element) | float dump |
| factor constants `0x12131138/0x12131140/0x12131148` | file `0x116138/0x116140/0x116148` | `-1/60`, `1.0`, `+1/60` | double dump |
| factor constants `0x12131150/0x12131154` | file `0x116150/0x116154` | `1.0` / `0.0` | float dump |

## Factor source and formula (`DAT_12110ef8` vtable `+0xc`)

`FUN_120bc5a4` loads the default factor `1.0` (`_DAT_12131dcc`) and, if
`DAT_12110ef8 != 0`, calls `(*(*DAT_12110ef8 + 0xc))()` (`0x120bc5c9..0x120bc5df`).
That vtable slot is `FUN_120afcac`, which computes a **continuous daylight
factor in `[0,1]`** from the clock fields:

- `hour = [ecx+0x20]`, `min = [ecx+0x24]`, `sec = [ecx+0x28]`.
- `hour < 7` or `hour >= 22` → `0.0` (`0x12131154`).
- `hour 8..20` → `1.0` (`0x12131150`).
- `hour == 7` → `(min + sec/60) / 60` (linear 0→1 across hour 7).
- `hour == 21` → `1 - (min + sec/60) / 60` (linear 1→0 across hour 21).

Dawn/dusk are therefore ramps over exactly one game hour; the rest of the
day/night is constant `1.0`/`0.0`. The value is continuous, not a step at
`0.5`.

`FUN_120afaec` (decompiled 114462) advances those fields by a delta
(`+0x2c` ms, `+0x28` s, `+0x24` min, `+0x20` h, all modded). Its single caller
is the world-map/travel loop at `0x120b7dcc` (decompiled 119800), which adds
30 minutes per travel step (`local_38[5] = 0x1e`). So the Client maintains the
clock proxy; the authoritative clock is on the host/server (below).

## Threshold / crossfade / volumes (`FUN_120bc5a4`)

`f` = factor above; `master = *(int*)(DAT_12106b08 + 0x8c)` (`gv_sound_effect_vol`).
Volumes are chopped to int (FPU control `0x0c00` = round-toward-zero), i.e.
`(int)`.

| condition | effect | evidence |
|---|---|---|
| `f == 1.0` and night handle valid/playing | fade night to 0 over `1000` ms (`FUN_120bf2bc`) | `0x120bc5f9..0x120bc606`, `0x120bcbec..0x120bcc13` |
| `f == 0.0` and day handle valid/playing | fade day to 0 over `1000` ms (`FUN_120bf2bc`) | `0x120bc613..0x120bc620`, `0x120bcc18..0x120bcc46` |
| day not playing and `f > 0.0` | start day (`FUN_120bf710`), set `master*f`, fade-in `1000` ms (`FUN_120bf5a4`) | `0x120bc651..0x120bc6c2` |
| day playing | set `master*f` | `0x120bc6c4..0x120bc6fc` |
| night not playing and `f < 1.0` | start night, set `master*(1.0-f)`, fade-in `1000` ms | `0x120bc71c..0x120bc795` |
| night playing | set `master*(1.0-f)` | `0x120bc797..0x120bc7d7` |

Mapping:

| `f` | day volume | night volume |
|---|---|---|
| `0` (night) | `0` (day stopped) | `master` (full) |
| `0<f<1` (dawn/dusk) | `master*f` | `master*(1-f)` (both audible crossfade) |
| `1` (day) | `master` (full) | `0` (night stopped) |

There is **no `0.5` threshold**: the streams are enabled for the whole
`f>0` (day) / `f<1` (night) range and only stopped at the exact endpoints
`0.0`/`1.0`. The transition is a continuous linear crossfade, not a switch.

Start/stop ramps use **1000 ms** (`0x3e8`), not `gv_sound_fading` (`300`).
`gv_sound_fading` is applied when the ambience object tears down SFX handles
(`FUN_120be250`, decompiled 123901-123913), a different path.

### Listener/per-element path (`FUN_120bcd1c`)

Same clock factor, applied to ambient elements (`stride 0x3c`) that carry
`flags & 0x80` and `flags & 3`:

- `flags & 0x1` → multiplier `1.0 - f` (night);
- `flags & 0x2` → multiplier `f` (day; wins if both bits set);
- base volume `[elem+0x20]`: if `<= 0.0` use `100`, else
  `round(100.0 * base)` (`0x12131dd8=100.0`, `0x12131de8=0.0`);
- if multiplier `< 1.0`, `volume = volume * multiplier`;
- elements with `!(flags&0x80)` or `!(flags&3)` use
  `round(master * base)` instead (no crossfade).

Evidence: `0x120bcece..0x120bcf7b`, `0x120bcfa1..0x120bcfdf`; decompiled
123315-123341.

## Stream vs sample (DARE)

- Music slot `+0x1c/+0x20`: `FUN_120bda3c` → `FUN_120bfc00` →
  `FUN_120c0e78` with loader type **`2`** when the parameter is zero, else
  type **`1`** (`0x120bfe36..`; `0x120bfe41` sets `edx=2`); both map to
  `DARE_StreamCreateFile_20` (dispatch `0x120c10b8..0x120c114a`;
  decompiled 126386). Music is a DARE **stream** (type 1/2).
- Day/night slots `+0x24/+0x28` and `+0x2c/+0x30`: `FUN_120bd8ec` /
  `FUN_120bd79c` → `FUN_120bff54` → `FUN_120c0e78` with loader type **`0`**
  (`0x120c0145..0x120c015b`: last push is `0`) → `DARE_SampleLoad_24`
  (`0x120c0fb4..0x120c0fc8`; decompiled 126367). Day/night loops are DARE
  **samples**, loop flag requested (`FUN_120bff54(...,1,0)`).

So the original ambience is `day_ambient`/`night_ambient` **samples**, while
music is a stream. This contradicts the prior assumption that ambience is a
stream (`docs/specs/...-design.md` §2); see Open/unverified.

## Host vs Client ownership

- **Host/server owns the clock.** `Server.dll` registers script natives
  `RS_GetDayOrNight` (`0x6000000`), `RS_GetCurrentTimeOfDayI` (`0x6000001`),
  `RS_GetDaysFromBeginningI` (`0x6000002`), `RS_AddTime` (`0x6000003`)
  (decompiled server 45503-45520). `gv_day_night` exists on both sides
  (server 2736, Client 1336).
- **Client owns the factor and the day/night selection/crossfade.** The
  Client clock proxy (`DAT_12110ef8`, `FUN_120afcac`) computes `f` locally and
  `FUN_120bc5a4`/`FUN_120bcd1c` set day/night sample volumes from `f`/`1-f`.
  The Client chooses which loop is audible; the host does not switch
  names per frame.
- **Unverified:** how the Client clock proxy is synced from the host, and the
  exact resource that supplies `+0x28`/`+0x30` (day/night path strings). The
  Client exposes soundmap strings
  `engineres\globalmap\soundmap\map_snd_music`,
  `map_snd_effects`, `map_snd_effects_volume`,
  `scripts\globalmap\soundmap\gmsound.dsc`, but the parse path to `+0x28`/
  `+0x30` was not traced in this task. So "host supplies SENV names" is
  **not confirmed**.

## Live capture attempt (Task 2)

Game running (`GoldenLand.exe` PID 22780), level loaded. Read-only snapshot:

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid 22780 --out "$env:TEMP\p8b3-live.txt" --timeout 30
```

Output (`gl-audio-live-1`): `manager=0x3e6e660 records=4 camera_mode=2`,
`effect_volume=100`, four positional `sound=` rows. Timestamps
`timer_now=39858997`, `timer_prev=39858962`.

**Limitation:** `--audio-scan` reads the manager record array (`+0x04`/`+0x08`,
stride `0x3c`, positional elements) and `DAT_12106b08+0x8c` (effect volume). It
does **not** read the day/night factor (`DAT_12110ef8` clock proxy / vtable
`+0xc`), the clock fields, the day/night loop handles (`+0x24`/`+0x2c`), the
music handle (`+0x1c`), or their gains. It also does not trigger a time change.
The tool exposes no `--day-night` mode, and adding one is a code change outside
this task's scope. No sleep/wait/time-change input was driven during the run, so
no before/after factor or handle/volume delta was captured. The live row for
day/night factor/streams is therefore **unverified**; the static path remains
authoritative. This is a tooling limitation, not a reproduced transition.

## Port comparison (Task 2)

Port sources inspected (read-only): `src/audio/src/soundscape.cpp`,
`tools/glgame/main.cpp`, `tests/audio/test_soundscape.cpp`,
`src/game/src/calendar.cpp`, `src/audio/include/gl/audio/soundscape.hpp`,
`src/audio/include/gl/audio/mixer.hpp`.

| item | original (static) | port | verdict |
|---|---|---|---|
| factor | continuous `f` (`FUN_120afcac`), ramps 07/21 | `day_night_factor` same `f` (`calendar.cpp:124`) | matches |
| selection | continuous: day=`master*f`, night=`master*(1-f)` every tick | boolean `>=0.5` in `main.cpp:1019,1094,1106` → `Soundscape::apply(...,bool)` / `set_day_night(bool)` | **deviates** |
| threshold | none; only endpoints `0.0`/`1.0` stop a loop | hard `>=0.5` snap (day vs night) | **deviates** |
| crossfade | gains recomputed from `f` every tick; both loops audible for all `0<f<1` | one-shot switch: old ambient `set_gain(0, fade_ms_)`, new `set_gain(ambient_vol_, fade_ms_)` (`soundscape.cpp:83-85`) | **deviates** |
| fade ms | `1000` ms start/stop (`0x3e8`) | `gv_sound_fading` default `300` (`main.cpp:1002,1008`; `soundscape.hpp:62`) | **deviates** |
| stream vs sample | day/night loops DARE `SampleLoad`; music `StreamCreateFile` | both opened via `StreamFactory`/`play_stream` (`soundscape.cpp:58,68,70`) | **deviates** |
| concurrent voices | separate day + night loops, each with own gain | single `ambient_handle_` at a time (`soundscape.cpp:70-86`) | **deviates** |

`Mixer::set_gain(handle, gain, fade_ms)` (`mixer.cpp:186,226-237`) ramps
linearly from the current gain to the target over `fade_ms`; `300` is a real
300 ms crossfade, not the original `1000` ms endpoint ramp. The factor formula
itself matches the original (the extra `hour == 12` branch in `calendar.cpp:128`
is redundant: `8..20` already returns `1.0`; `hour==7`/`21` ramps match).

Tests confirm the port model: `test_soundscape.cpp:98-120` opens a second night
ambient **stream** and checks the old day stream is stopped after the fade; there
is no continuous-factor or two-loop volume test.

## Decompiled cross-reference

| item | decompiled lines |
|---|---|
| `FUN_120bc5a4` | 122954-123226 (factor 122983-122986; endpoints 122989-123002; day 123009-123022; night 123024-123038) |
| `FUN_120bcd1c` | 123234-123349 (factor 123289-123292; crossfade 123315-123341) |
| `FUN_120afaec` (advance clock) | 114462-114511 |
| `FUN_120b017c` (clock proxy ctor) | 114517-114542 |
| `FUN_120bd8ec` / `FUN_120bd79c` / `FUN_120bda3c` | 123701 / 123623 / 123779 |
| `FUN_120be250` (teardown, `gv_sound_fading`) | 123887-123921 |
| config `gv_day_night` / effect/music/fading vols | 1336 / 1382 / 1384 / 1386 |

## Open / unverified

1. Exact source resource and naming of `+0x28`/`+0x30` (day/night path
   strings) — unverified. Client-side soundmap paths listed above are only
   string evidence, not a traced parse.
2. How the Client clock proxy (`DAT_12110ef8`) is synced from the host — not
   traced; only the local advance via `FUN_120afaec` (world-map travel) is
   confirmed.
3. Loop argument semantics beyond "1 = loop requested" in `FUN_120bff54`.
4. Live in-game factor/handle capture (Task 2): attempted but **unverified** —
   `gl_live_capture --audio-scan` does not expose the day/night factor, clock, or
   day/night/music handles/gains, and no time change was driven. Static path is
   authoritative; no live factor/stream delta exists.

## Consequences for the port (for Task 2/3, not fixed here)

The port's provisional model (`day_night_factor >= 0.5` snap; fade
`gv_sound_fading` = 300; ambience as streams) does **not** match the static
evidence:

- threshold: original endpoints are `0.0`/`1.0` with a continuous `f`/`1-f`
  crossfade over the whole range, not `0.5`;
- fade: original day/night start/stop uses `1000` ms; `300`
  (`gv_sound_fading`) is SFX teardown;
- stream vs sample: original day/night ambience is a DARE **sample**
  (`SampleLoad`), music is a stream.

**Outcome B — port deviates.** Evidence: static (above) plus port lines in
"Port comparison (Task 2)". The live row is unverified, but the deviation is
established from code, not from the live run.

Suggested separate task (not done here): change `Soundscape` to take the
continuous factor, keep both ambient loops as samples (or accept the port's
stream abstraction explicitly via `DECISIONS.md`), compute
`day=master*f`/`night=master*(1-f)` each tick, and use `1000` ms endpoint
start/stop instead of the `>=0.5` snap plus `gv_sound_fading` (300).
