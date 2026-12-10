# P8d DS3D Distance + Pan Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the provisional positional-audio attenuation/pan with the DirectSound3D model the original uses through `dare.dll`.

**Architecture:** Research extracts the DS3D formula from `dsound.dll` (Ghidra RTTI/vtable + Wine distance cross-check only). `Mixer` gains a 3D listener (z + fixed isometric orientation) and computes inverse-distance gain and the Microsoft `CMultiPan3dObject` tangent-law stereo pan; `Ambience` forwards source `z` and listener `z`; `glgame` passes camera `z=1.5`.

**Tech Stack:** C++20, CMake+Ninja, doctest, SDL2 (tools only), Ghidra 12.1.4 for Windows dsound.dll.

**Spec:** `docs/specs/2026-12-10-p8d-ds3d-distance-pan-design.md`

## Global Constraints

- C++20; CMake ≥3.20 + Ninja; SDL2 only in `platform`/`app`/`render`/`ui`/`tools`.
- `audio`/`assets` stay SDL-free; no new third-party dependencies.
- No game assets committed. Do not commit `dsound.dll` copies.
- Docs UTF-8 without BOM, no NUL bytes, no literal `\n` artifacts; use write/edit tools.
- No code comments unless necessary; `PascalCase` types, `snake_case` functions/variables/files.
- TDD: failing test first, then implementation, focused tests green.
- Research gate is binding: if the dsound formula cannot be extracted, STOP (BLOCKED) and record facts; do not guess.
- Full `ctest` requires `GL_GAME_DIR`; manual audible gate is the user's.
- Commits are authorized per task; no push unless explicitly requested.

---

### Task 1: Research — dsound DS3D distance/pan extraction

**Files:**
- Create: `docs/research/p8d-ds3d-distance-pan.md`
- Temp only: `%TEMP%\dsound_rev\{FindStrings,Xrefs,DecompileAt}.java`

**Interfaces:**
- Consumes: `C:\Windows\SysWOW64\dsound.dll`, `dare.dll`, Wine `dlls/dsound/sound3d.c`.
- Produces: extracted formula/constants/table used by Tasks 2–3 and D-123.

- [x] **Step 1: Record hashes/versions**

```powershell
Get-FileHash 'C:\Windows\SysWOW64\dsound.dll' -Algorithm SHA256
(Get-Item 'C:\Windows\SysWOW64\dsound.dll').VersionInfo | Format-List FileVersion,ProductVersion
Get-FileHash 'I:\Games\Златогорье-2\dare.dll' -Algorithm SHA256
```

Expected: dsound `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5`,
v10.0.22000.x; dare `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31`.

- [x] **Step 2: Create the Ghidra helper scripts in `$env:TEMP\dsound_rev`**

`FindStrings.java`:

```java
// Find ASCII strings and print their addresses.
//@category Search
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.Memory;

public class FindStrings extends GhidraScript {
    public void run() throws Exception {
        String needle = getScriptArgs()[0];
        Memory mem = currentProgram.getMemory();
        Address addr = mem.getMinAddress();
        byte[] bytes = needle.getBytes("US-ASCII");
        while (addr != null && (addr = mem.findBytes(addr, bytes, null, true, monitor)) != null) {
            println("FOUND " + addr);
            addr = addr.add(1);
        }
    }
}
```

`Xrefs.java`:

```java
// Print references to the given addresses and the containing function.
//@category Search
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class Xrefs extends GhidraScript {
    public void run() throws Exception {
        for (String arg : getScriptArgs()) {
            Address target = toAddr(arg);
            println("REFS " + target);
            for (Reference ref : getReferencesTo(target)) {
                Function fn = getFunctionContaining(ref.getFromAddress());
                println("  FROM " + ref.getFromAddress() +
                        (fn == null ? " (no function)" :
                         " in " + fn.getName() + " @ " + fn.getEntryPoint()));
            }
        }
    }
}
```

`DecompileAt.java`:

```java
// Decompile functions containing the given addresses into an output file.
//@category Export
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import java.io.FileWriter;

public class DecompileAt extends GhidraScript {
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) { println("usage: out.c addr..."); return; }
        FileWriter out = new FileWriter(args[0]);
        DecompInterface ifc = new DecompInterface();
        ifc.openProgram(currentProgram);
        for (int i = 1; i < args.length; i++) {
            Address address = toAddr(args[i]);
            Function fn = getFunctionContaining(address);
            if (fn == null) {
                out.write("/* no function containing " + args[i] + " */\n");
                continue;
            }
            DecompileResults res = ifc.decompileFunction(fn, 120, monitor);
            out.write("/* " + fn.getName() + " @ " + fn.getEntryPoint() + " */\n");
            out.write(res.getDecompiledFunction().getC());
            out.write("\n");
        }
        out.close();
    }
}
```

`DumpVtable.java`:

```java
// Print up to 64 vtable slots and the containing functions.
//@category Export
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;

public class DumpVtable extends GhidraScript {
    public void run() throws Exception {
        Address addr = toAddr(getScriptArgs()[0]);
        Memory mem = currentProgram.getMemory();
        for (int i = 0; i < 64; i++) {
            long ptr = mem.getInt(addr.add(i * 4)) & 0xffffffffL;
            Address fnAddr = toAddr(ptr);
            Function fn = getFunctionContaining(fnAddr);
            println("SLOT " + i + " " + addr.add(i * 4) + " -> " + fnAddr +
                    (fn == null ? "" : " " + fn.getName() + " @ " + fn.getEntryPoint()));
            if (ptr == 0) break;
        }
    }
}
```

- [x] **Step 3: Import dsound into Ghidra and locate the string xrefs**

```powershell
$env:JAVA_HOME="I:\goldenland2dec\.local\toolchains\jdk-21.0.12.1+1"
$proj="$env:TEMP\ghidra_dsound"
$gh="I:\goldenland2dec\.local\toolchains\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$sc="$env:TEMP\dsound_rev"
& $gh $proj dsound -import "C:\Windows\SysWOW64\dsound.dll" -overwrite
$found="$env:TEMP\dsound_rev\found.txt"
$refs="$env:TEMP\dsound_rev\refs.txt"
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript FindStrings.java "Constructing CSw3dObject" | Tee-Object $found
$vas = Select-String -Path $found -Pattern 'FOUND (\S+)' |
  ForEach-Object { $_.Matches[0].Groups[1].Value }
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript Xrefs.java @vas | Tee-Object $refs
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript FindStrings.java "Constructing CMultiPan3dObject" | Tee-Object $found
$vas = Select-String -Path $found -Pattern 'FOUND (\S+)' |
  ForEach-Object { $_.Matches[0].Groups[1].Value }
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript Xrefs.java @vas | Tee-Object $refs -Append
$entries = Select-String -Path $refs -Pattern '@ (0x[0-9a-fA-F]+)' |
  ForEach-Object { $_.Matches[0].Groups[1].Value } | Select-Object -Unique
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript DecompileAt.java "$env:TEMP\dsound_rev\ctors.c" @entries
```

Expected: `ctors.c` contains the `CSw3dObject`/`CMultiPan3dObject` constructors.

- [x] **Step 4: Identify the vtable/algorithm and decompile the calc function**

In `ctors.c`, find the vtable address written into the object (a `PTR_FUN_...`/`lea`).
Run `DumpVtable.java` on that vtable address, then `DecompileAt.java` on the printed
candidate methods:

```powershell
# Replace $vt with the vtable address shown in ctors.c
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript DumpVtable.java $vt
# Replace the addresses with the SLOT entries printed above
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc `
  -postScript DecompileAt.java "$env:TEMP\dsound_rev\sw3d.c" $fn1 $fn2 $fn3
```

`$vt` and `$fn*` are not fixed constants: they are the addresses printed by the
previous step. Record the observed values in the research doc.

Look for:
- float/double arithmetic with `log10`/`log`, division by min distance, constants
  such as `6.0`/`20.0`/`0.05`/`0.001`;
- angle math (`acos`, `sqrt`, dot/cross products) for pan;
- SetMinDistance/SetMaxDistance/SetRolloffFactor/SetDistanceFactor and the defaults
  stored at init (expect distance factor 1.0, rolloff 1.0, doppler 1.0).

- [x] **Step 5: Cross-check with Wine and write the research doc**

Fetch/read Wine `dlls/dsound/sound3d.c` (`DSOUND_Calc3DBuffer`) and compare with the
decompiled dsound function. Write `docs/research/p8d-ds3d-distance-pan.md` with:
file SHA/version/ImageBase, every RVA/VA used, the extracted formulas and constants,
the Wine comparison, and a numeric table:

| d / angle | expected gain | expected L | expected R | source |
|---|---|---|---|---|
| d = min, front | 1.0 | 0.5 | 0.5 | dsound (MS tangent) |
| d = 2*min, front | 0.5 | 0.25 | 0.25 | dsound (MS tangent) |
| d = max, front | min/max | min/max*0.5 | min/max*0.5 | dsound |
| d > max | 0 | 0 | 0 | dsound (mute) |
| d = min, east | 1.0 | 0 | 1.0 | dsound (MS tangent) |
| d = min, west | 1.0 | 1.0 | 0 | dsound (MS tangent) |
| d = min, north/south | 1.0 | 0.5 | 0.5 | dsound (MS tangent) |
| d = min, NE 45° | 1.0 | 0.2929 | 0.7071 | dsound (MS tangent) |
| d = min, SE 135° | 1.0 | 0.2929 | 0.7071 | dsound (MS tangent) |

MS `CMultiPan3dObject` uses the tangent law `t=tan((A/(A+B))·π/2)`,
`g_neg=w/(1+t)`, `g_pos=w·t/(1+t)` (sum `=w`, constant-amplitude) plus a
near-field two-pass blend when `r=sqrt(x_ms²+z_ms²)<2.5`. Wine differs
(equal-power `sqrt`); it is used only to cross-check the distance formula.
If MS and Wine differ, record both and which one the client configuration
selects (`Set3DFactors(-1,1,1)`, `ChannelSet3DAttributes(...,360,360,100)`).

- [x] **Step 6: Gate**

If the formula/constants cannot be extracted, STOP and report BLOCKED with what was
tried; do not write an unverified formula into the doc.

- [x] **Step 7: Verify docs encoding and commit**

```powershell
$p="docs/research/p8d-ds3d-distance-pan.md"
$b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
"nul=" + (($b | Where-Object {$_ -eq 0}).Count)
"bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
git add docs/research/p8d-ds3d-distance-pan.md
git commit -m "docs: extract DS3D distance and pan model"
```

---

### Task 2: Mixer 3D listener + inverse-distance gain

**Files:**
- Modify: `src/audio/include/gl/audio/mixer.hpp:19-27,40-72`
- Modify: `src/audio/src/mixer.cpp:52-55,99-116,261-282,334-382`
- Test: `tests/audio/test_mixer.cpp`
- Test: `tests/audio/test_ambience.cpp` (field6 expectation)

**Interfaces:**
- Consumes: research table from Task 1.
- Produces: `set_listener(x,y,z)`, `play_positional_stream(..., gain, world_z=0)`; Tasks 3/4 rely on these.

- [x] **Step 1: Write failing attenuation tests**

Append to `tests/audio/test_mixer.cpp`:

```cpp
TEST_CASE("mixer positional attenuation is inverse distance") {
    const float distances[] = {5.0f, 10.0f, 20.0f, 100.0f};
    const float expected[] = {1000.0f, 500.0f, 250.0f, 50.0f};
    for (int i = 0; i < 4; ++i) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, distances[i],
                                     5.0f, 100.0f);
        auto out = run(mixer, 1);
        const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                    static_cast<float>(out[1]) * out[1]);
        CHECK(mag == doctest::Approx(expected[i]).epsilon(0.02));
    }
}

TEST_CASE("mixer positional gain includes listener z") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 4.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 0.0f, 1.0f, 100.0f);
    auto out = run(mixer, 1);
    const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                static_cast<float>(out[1]) * out[1]);
    CHECK(mag == doctest::Approx(250.0f).epsilon(0.02));
}

TEST_CASE("mixer positional gate includes the outer boundary") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 100.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                static_cast<float>(out[1]) * out[1]);
    CHECK(mag == doctest::Approx(50.0f).epsilon(0.02));
}
```

In `tests/audio/test_ambience.cpp`, change the field6 expectation:

```cpp
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(666.7f).epsilon(0.02));
```

- [x] **Step 2: Run to verify failures**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*positional*"
```

Expected: new tests fail (old linear attenuation / no z).

- [x] **Step 3: Extend the API and voice state**

In `src/audio/include/gl/audio/mixer.hpp`:

```cpp
    VoiceHandle play_positional_stream(std::shared_ptr<StreamSource> stream, float world_x,
                                       float world_y, float inner_radius, float outer_radius,
                                       float gain = 1.0f, float world_z = 0.0f);
    void set_listener(float world_x, float world_y);
    void set_listener(float world_x, float world_y, float world_z);
```

Add to `struct Command`:

```cpp
        float world_z = 0.0f;
```

Add to `struct Voice`:

```cpp
        float world_z = 0.0f;
```

Add next to `listener_x_`/`listener_y_`:

```cpp
    std::atomic<float> listener_z_{0.0f};
```

- [x] **Step 4: Implement the 3D listener and inverse gain**

In `src/audio/src/mixer.cpp` replace the current listener setter with:

```cpp
void Mixer::set_listener(float world_x, float world_y) {
    set_listener(world_x, world_y, 0.0f);
}

void Mixer::set_listener(float world_x, float world_y, float world_z) {
    listener_x_.store(world_x, std::memory_order_relaxed);
    listener_y_.store(world_y, std::memory_order_relaxed);
    listener_z_.store(world_z, std::memory_order_relaxed);
}
```

Add the trailing argument in `play_positional_stream`:

```cpp
Mixer::VoiceHandle Mixer::play_positional_stream(std::shared_ptr<StreamSource> stream,
                                                  float world_x, float world_y,
                                                  float inner_radius, float outer_radius,
                                                  float gain, float world_z) {
```

and after `command.outer_radius = outer_radius;`:

```cpp
    command.world_z = world_z;
```

In `start_voice_positional` after `voice->world_y = command.world_y;`:

```cpp
    voice->world_z = command.world_z;
```

In `mix`, after reading `listener_y`:

```cpp
    const float listener_z = listener_z_.load(std::memory_order_relaxed);
```

Replace the positional block's distance/attenuation computation with:

```cpp
                if (voice.positional) {
                    const float dx = voice.world_x - listener_x;
                    const float dy = voice.world_y - listener_y;
                    const float dz = voice.world_z - listener_z;
                    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    const float min_distance =
                        voice.inner_radius > 0.0f ? voice.inner_radius : 1.0f;
                    float att = 0.0f;
                    if (voice.outer_radius > 0.0f && distance <= voice.outer_radius) {
                        att = distance <= min_distance ? 1.0f : min_distance / distance;
                    }
                    if (voice.outer_radius > 0.0f) {
                        const float pan = std::clamp(dx / voice.outer_radius, -1.0f, 1.0f);
                        const float amp = att * voice.base_gain * voice.gain * voice.mute;
                        gain_left = amp * std::sqrt((1.0f - pan) * 0.5f);
                        gain_right = amp * std::sqrt((1.0f + pan) * 0.5f);
                    } else {
                        gain_left = 0.0f;
                        gain_right = 0.0f;
                    }
                }
```

- [x] **Step 5: Run focused tests**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*positional*"
build\bin\gl_audio_tests.exe --test-case="*ambience*"
```

Expected: attenuation/z/boundary tests pass; ambience field6 passes 666.7; existing
pan/inside/outside tests still pass.

- [x] **Step 6: Run the whole audio suite**

```powershell
build\bin\gl_audio_tests.exe
```

Expected: 0 failed.

- [x] **Step 7: Commit**

```bash
git add src/audio/include/gl/audio/mixer.hpp src/audio/src/mixer.cpp \
  tests/audio/test_mixer.cpp tests/audio/test_ambience.cpp
git commit -m "feat: use DS3D inverse-distance attenuation in positional mixer"
```

---

### Task 3: Mixer orientation-based stereo pan

**Files:**
- Modify: `src/audio/src/mixer.cpp` (positional pan block, constants)
- Test: `tests/audio/test_mixer.cpp`

**Interfaces:**
- Consumes: 3D listener source/distance from Task 2; Task 1 pan formula.
- Produces: DS3D-equivalent L/R gains used by the positional ambience.

- [x] **Step 1: Write failing pan tests**

Append to `tests/audio/test_mixer.cpp`:

```cpp
TEST_CASE("mixer positional pan uses the isometric listener orientation") {
    struct PanCase {
        float x, y;
        float left, right;
    };
    const PanCase cases[] = {
        {5.0f, 0.0f, 0.0f, 1000.0f},     // east -> right
        {-5.0f, 0.0f, 1000.0f, 0.0f},    // west -> left
        {0.0f, -5.0f, 500.0f, 500.0f},   // front -> center (MS tan)
        {0.0f, 5.0f, 500.0f, 500.0f},    // south -> center (MS tan)
    };
    for (const PanCase& c : cases) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), c.x, c.y, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(c.left).epsilon(0.01));
        CHECK(out[1] == doctest::Approx(c.right).epsilon(0.01));
    }
}

TEST_CASE("mixer positional pan uses the Microsoft tangent law diagonally") {
    {
        Mixer mixer;                                   // NE +45 deg
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 5.0f, -5.0f, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(207.1f).epsilon(0.02));  // 0.2929 * att
        CHECK(out[1] == doctest::Approx(500.0f).epsilon(0.02));  // 0.7071 * att
    }
    {
        Mixer mixer;                                   // NW -45 deg
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), -5.0f, -5.0f, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(500.0f).epsilon(0.02));
        CHECK(out[1] == doctest::Approx(207.1f).epsilon(0.02));
    }
}

TEST_CASE("mixer positional pan blends to the opposite side in the near field") {
    Mixer mixer;                                       // east, r=1 < 2.5 -> w=0.7
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 1.0f, 0.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == doctest::Approx(300.0f).epsilon(0.02));  // 1-w
    CHECK(out[1] == doctest::Approx(700.0f).epsilon(0.02));  // w
}
```

Change the existing fade test source to a centered direction:

```cpp
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, -50.0f, 5.0f,
                                 100.0f);
```

- [x] **Step 2: Run to verify failures**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*positional pan*"
```

Expected: pan cases fail (old `dx/outer` pan).

- [x] **Step 3: Implement the Microsoft `CMultiPan3dObject` tangent pan**

In `src/audio/src/mixer.cpp`, add to the anonymous namespace:

```cpp
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = kPi * 0.5f;
constexpr float kNearThreshold = 2.5f;  // CMultiPan near-field radius
constexpr float kNearScale = 5.0f;      // w = r/5 + 0.5

inline float wrap_pi(float a) {                 // wrap to (-pi, pi]
    while (a > kPi) a -= 2.0f * kPi;
    while (a <= -kPi) a += 2.0f * kPi;
    return a;
}

// Stereo speakers at -90 (left) / +90 (right); MS tangent law, weight w.
void pan_tangent(float azimuth, float w, float& gain_left, float& gain_right) {
    const float angle[2] = {-kHalfPi, kHalfPi};
    const float d[2] = {wrap_pi(azimuth - angle[0]), wrap_pi(azimuth - angle[1])};
    int neg = -1, pos = -1;
    float a = 1e9f, b = 1e9f;
    for (int i = 0; i < 2; ++i) {
        if (d[i] <= 0.0f && -d[i] < a) { a = -d[i]; neg = i; }
        if (d[i] >= 0.0f && d[i] < b) { b = d[i]; pos = i; }
    }
    if (a < 1e-5f) {
        if (neg == 0) gain_left += w; else if (neg == 1) gain_right += w;
    } else if (b < 1e-5f) {
        if (pos == 0) gain_left += w; else if (pos == 1) gain_right += w;
    } else {
        const float t = std::tan((a / (a + b)) * kHalfPi);
        const float gn = w / (1.0f + t);
        const float gp = w * t / (1.0f + t);
        if (neg == 0) gain_left += gn; else if (neg == 1) gain_right += gn;
        if (pos == 0) gain_left += gp; else if (pos == 1) gain_right += gp;
    }
}
```

Replace the pan computation inside the positional block (keep the distance/attenuation
from Task 2) with:

```cpp
                    if (voice.outer_radius > 0.0f) {
                        const float x_ms = dx;          // right component
                        const float z_ms = -dy;         // forward component
                        const float r = std::sqrt(x_ms * x_ms + z_ms * z_ms);
                        const float amp = att * voice.base_gain * voice.gain * voice.mute;
                        float pan_l = 0.0f, pan_r = 0.0f;
                        if (std::fabs(x_ms) < 1e-5f && std::fabs(z_ms) < 1e-5f) {
                            pan_l = 0.5f;
                            pan_r = 0.5f;
                        } else {
                            float w = 1.0f;
                            const bool near = std::fabs(x_ms) < kNearThreshold &&
                                              std::fabs(z_ms) < kNearThreshold &&
                                              r < kNearThreshold;
                            if (near) w = r / kNearScale + 0.5f;
                            const float azimuth = std::atan2(x_ms, z_ms);
                            pan_tangent(azimuth, w, pan_l, pan_r);
                            if (near) pan_tangent(azimuth + kPi, 1.0f - w, pan_l, pan_r);
                        }
                        gain_left = amp * pan_l;
                        gain_right = amp * pan_r;
                    } else {
                        gain_left = 0.0f;
                        gain_right = 0.0f;
                    }
```

Remove the old `pan`/`sqrt((1-pan)*0.5)` lines.

- [x] **Step 4: Run focused tests**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*positional*"
```

Expected: all positional/pan/attenuation cases pass.

- [x] **Step 5: Run the whole audio suite**

```powershell
build\bin\gl_audio_tests.exe
```

Expected: 0 failed.

- [x] **Step 6: Commit**

```bash
git add src/audio/src/mixer.cpp tests/audio/test_mixer.cpp
git commit -m "feat: pan DS3D positional voices by listener orientation"
```

---

### Task 4: Ambience/glgame listener z and source z

**Files:**
- Modify: `src/audio/include/gl/audio/ambience.hpp`
- Modify: `src/audio/src/ambience.cpp`
- Modify: `tools/glgame/main.cpp:1062-1064`
- Test: `tests/audio/test_ambience.cpp`

**Interfaces:**
- Consumes: `Mixer::set_listener(x,y,z)`, `play_positional_stream(..., world_z)`.
- Produces: end-to-end `z` plumbing used by full ctest.

- [x] **Step 1: Write the failing ambience z test**

Append to `tests/audio/test_ambience.cpp`:

```cpp
TEST_CASE("ambience includes listener and source z in attenuation") {
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
        ambience.apply(
            {make_sound("sounds/locations/mech.wav", 0, 0, 1.0f, 1.0f, 100, 0x80)});
        ambience.update(0.0f, 0.0f, 4.0f, true, 1000);
        ambience.update(0.0f, 0.0f, 4.0f, true, 2000);
        auto out = run(mixer, 1);
        CHECK(amplitude(out) == doctest::Approx(250.0f).epsilon(0.02));
    }
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
        LvlEnvSound sound = make_sound("sounds/locations/mech.wav", 0, 0, 1.0f, 1.0f, 100, 0x80);
        sound.z = 4.0f;
        ambience.apply({sound});
        ambience.update(0.0f, 0.0f, 0.0f, true, 1000);
        ambience.update(0.0f, 0.0f, 0.0f, true, 2000);
        auto out = run(mixer, 1);
        CHECK(amplitude(out) == doctest::Approx(250.0f).epsilon(0.02));
    }
}
```

- [x] **Step 2: Run to verify failure**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*listener and source z*"
```

Expected: compile error / failure (no 5-arg update, z ignored).

- [x] **Step 3: Add z to the emitter and update overload**

In `src/audio/include/gl/audio/ambience.hpp`:

```cpp
        float x = 0.0f, y = 0.0f, inner = 0.0f, outer = 0.0f, gain = 1.0f;
        float z = 0.0f;
```

and add the overload:

```cpp
    void update(float listener_x, float listener_y, bool day, std::uint64_t now_ms);
    void update(float listener_x, float listener_y, float listener_z, bool day,
                std::uint64_t now_ms);
```

- [x] **Step 4: Implement z plumbing**

In `src/audio/src/ambience.cpp` in `apply`, after `emitter.y = sound.y;`:

```cpp
        emitter.z = sound.z;
```

Replace the update definition with:

```cpp
void Ambience::update(float listener_x, float listener_y, bool day, std::uint64_t now_ms) {
    update(listener_x, listener_y, 0.0f, day, now_ms);
}

void Ambience::update(float listener_x, float listener_y, float listener_z, bool day,
                      std::uint64_t now_ms) {
    mixer_.set_listener(listener_x, listener_y, listener_z);
```

(keep the rest of the existing body unchanged), and pass the source z in the play call:

```cpp
        emitter.handle = mixer_.play_positional_stream(
            std::move(stream), emitter.x, emitter.y, emitter.inner, emitter.outer,
            emitter.gain * effect_volume_, emitter.z);
```

In `tools/glgame/main.cpp` change the ambience update call to:

```cpp
                ambience_->update(center.x, center.y, 1.5f,
                                  gl::game::day_night_factor(calendar_.now()) >= 0.5, now);
```

- [x] **Step 5: Run focused tests and build**

```powershell
cmake --build build --target gl_audio_tests
build\bin\gl_audio_tests.exe --test-case="*ambience*"
build\bin\gl_audio_tests.exe
cmake --build build
build\bin\glgame.exe --help
```

Expected: ambience z-test passes, all audio tests 0 failed, build OK, help flags unchanged.

- [x] **Step 6: Commit**

```bash
git add src/audio/include/gl/audio/ambience.hpp src/audio/src/ambience.cpp \
  tools/glgame/main.cpp tests/audio/test_ambience.cpp
git commit -m "feat: feed 3D listener and source z into positional ambience"
```

---

### Task 5: Decision, docs, full verification

**Files:**
- Modify: `docs/DECISIONS.md` (append D-123)
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/plans/2026-12-10-p8d-ds3d-distance-pan.md` (checkboxes)

**Interfaces:**
- Consumes: Tasks 1–4.
- Produces: recorded decision/evidence and final green suite.

- [x] **Step 1: Append D-123**

After D-122 in `docs/DECISIONS.md`:

```markdown
| D-123 | 2026-12-10 | P8d DS3D positional distance/pan: `dare.dll` delegates 3D to DirectSound3D (`IDirectSound3DBuffer` min/max distance, listener `CommitDeferredSettings`, `Set3DFactors(-1,1,1)` → rolloff 1, doppler 1, distance factor default 1). Port models the stereo `CSw3dObject`/`CMultiPan3dObject` behavior (MS-extracted): 3D listener (camera cells, z=1.5, front (0,-1,0), top (0,0,1)); gate `d<=max`; `gain=min/d` for `d>min` (rolloff 1, −6 dB per doubling); MS tangent-law stereo pan (`t=tan((A/(A+B))*(pi/2))`, `g_neg=w/(1+t)`, `g_pos=w*t/(1+t)`, constant-amplitude `L+R=w`; near-field two-pass at `r=sqrt(x_ms^2+z_ms^2)<2.5`, `w=r/5+0.5`; world `x_ms=dx`, `z_ms=-dy`; stereo [-90,+90] assumed). Source z from `LvlEnvSound`, listener z from `glgame`; base gain stays `vol_b*effect_volume`. Non-goals: EAX/reverb, occlusion/obstruction, cones, doppler, surround speaker configs, camera mode 2. | Extracted from `dsound.dll` (SHA `6B6220AF…9671B5`, v10.0.22000) and cross-checked against Wine `dlls/dsound/sound3d.c` (distance matches; Wine pan differs and is unused); fixes the P8c user-oracle (mech too loud, wrong pan) without guessing DS3D math. Research `docs/research/p8d-ds3d-distance-pan.md`; spec `docs/specs/2026-12-10-p8d-ds3d-distance-pan-design.md`. |
```

- [x] **Step 2: Run full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: 23/23 passed, 0 failed; record the real count/time. Close `glgame.exe` if
linking fails.

- [x] **Step 3: Update STATUS/PROJECT**

Replace the `Current task (2026-12-10) — P8d` block in `docs/STATUS.md` with a
completed P8d section: what changed, research RVA/table, focused/full test outputs,
manual audible gate open (user), next step. Append the P8d result to the P8 row in
`docs/PROJECT.md`.

- [x] **Step 4: Tick plan checkboxes and verify encoding**

```powershell
$files=@('docs/research/p8d-ds3d-distance-pan.md',
         'docs/specs/2026-12-10-p8d-ds3d-distance-pan-design.md',
         'docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md',
         'docs/plans/2026-12-10-p8d-ds3d-distance-pan.md')
foreach ($p in $files) {
  $b=[System.IO.File]::ReadAllBytes((Resolve-Path $p))
  "$p nul=" + (($b | Where-Object {$_ -eq 0}).Count) +
  " bom=" + (($b.Length -ge 3) -and ($b[0] -eq 0xEF) -and ($b[1] -eq 0xBB) -and ($b[2] -eq 0xBF))
}
(Select-String -Path docs/plans/2026-12-10-p8d-ds3d-distance-pan.md -Pattern '^- \[ \]').Count
```

Expected: `nul=0`, `bom=False`, unticked count `0`.

- [x] **Step 5: Commit**

```bash
git add docs/DECISIONS.md docs/STATUS.md docs/PROJECT.md \
  docs/specs/2026-12-10-p8d-ds3d-distance-pan-design.md \
  docs/plans/2026-12-10-p8d-ds3d-distance-pan.md
git commit -m "docs: record P8d DS3D distance and pan implementation"
```

---

## Self-Review

- Spec §1–2 (goal/scope) → Tasks 1–4.
- Spec §3 evidence → Task 1 records; Task 1 extracts the MS pan directly and
  uses Wine only as a distance cross-check.
- Spec §4 research gates → Task 1 (STOP rule in Step 6).
- Spec §5 model → Tasks 2 (distance/gate) and 3 (pan).
- Spec §6 architecture/API → Tasks 2–4 (`set_listener(x,y,z)`,
  `play_positional_stream(..., world_z=0)`, Ambience overload, glgame).
- Spec §7 tests → Tasks 2–4; §8 acceptance → Task 5; §9 risks → Task 1 doc.
- Types/signatures are identical across tasks: `set_listener(float,float,float)`,
  `play_positional_stream(..., float gain = 1.0f, float world_z = 0.0f)`,
  `Ambience::update(float,float,float,bool,std::uint64_t)`.
- Task 1 rev.2 corrected the pan to the Microsoft tangent law (gate escalation);
  Tasks 2–3 code and expected test values use it; D-123 records the final formula.
