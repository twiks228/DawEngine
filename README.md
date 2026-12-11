# DawEngine Pro — Multitrack DAW Engine & Live Stem Player

> A production-grade, permissively-licensed **C++ multitrack DAW engine** with a FL Studio / Ableton-style workflow:
> arrangement timeline, integrated piano roll, 16-step drum sequencer, per-track DSP chain,
> and a lightweight C-ABI plugin SDK for third-party effects.
> 100% MIT / BSD / zlib / Public-Domain dependencies — ready for **closed-source commercial distribution**.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg)]()
[![Build](https://img.shields.io/badge/Build-CMake%203.16%2B-success.svg)]()
[![GUI](https://img.shields.io/badge/GUI-Dear%20ImGui-orange.svg)]()
[![Audio](https://img.shields.io/badge/Audio-PortAudio-red.svg)]()
[![Status](https://img.shields.io/badge/Status-Production%20Ready-brightgreen.svg)]()

---

## Table of Contents

- [What Is This?](#what-is-this)
- [Feature Highlights](#feature-highlights)
- [What You Can Do With It](#what-you-can-do-with-it)
- [What You Get (Delivery)](#what-you-get-delivery)
- [Screenshots & Layout](#screenshots--layout)
- [Tech Stack](#tech-stack)
- [Dependencies & Licenses](#dependencies--licenses)
- [Project Structure](#project-structure)
- [Build Instructions](#build-instructions)
- [Quick Start Workflow](#quick-start-workflow)
- [Project File Format (`DAW_PROJECT_V2`)](#project-file-format-daw_project_v2)
- [Plugin SDK (C ABI)](#plugin-sdk-c-abi)
- [Threading & Real-Time Safety Model](#threading--real-time-safety-model)
- [Limitations / Roadmap](#limitations--roadmap)
- [Commercial Use](#commercial-use)
- [License](#license)
- [Suggested Repository Tags](#suggested-repository-tags)

---

## What Is This?

**DawEngine Pro** is a standalone, native **digital audio workstation engine** written in modern C++17.
It ships as a complete, ready-to-compile application skeleton that already implements the hard parts of a DAW:

- A **real-time multitrack audio mixer** running on PortAudio (44.1 kHz / 256 frames, float32 stereo).
- An **arrangement timeline** with drag-and-drop clips, waveform rendering, snapping and a loop region.
- A **MIDI piano roll** with a built-in polyphonic synthesizer and note auditioning.
- A **16-step drum machine** with five genre presets and swing.
- A **per-track DSP rack**: 3-band EQ, saturator, ping-pong delay, stereo width, reverb, and a master limiter.
- A **dynamic `.dll` plugin loader** built on a clean C ABI (no VST SDK dependency).
- A fully **docked, resizable ImGui studio layout** — no floating windows, ever.
- **Project save/load** and **offline WAV mixdown** with full DSP + synth + sequencer render.

It is designed as a **commercial starting point**: keep it as a full DAW, strip it down into a **backing-track / stem player**, or embed the engine into a game, kiosk app, or rehearsal tool — no copyleft obligations, ever.

---

## Feature Highlights

### 🎛 Arrangement & Timeline
- Drag-and-drop clips on a multitrack playlist with **bar / beat / 1-16th snapping** (or free mode).
- **Resize clips** by dragging the left or right edges — the source offset and length update live.
- **Waveform preview** drawn inside each clip (strided peak rendering, 2 px per column).
- **Loop region** selected by right-click dragging the ruler.
- **Playhead** with click-to-scrub on the ruler and an orange triangle marker.
- **Ctrl + mouse wheel** zooms the timeline (8 → 480 px/sec).
- **Shift + mouse wheel** scrolls horizontally.
- **Track controls** in the header: mute, solo, volume slider, `UP` / `DN` / `DUP` / `X`.
- Per-track color coding, generated from a fixed palette.

### 🎹 MIDI Engine & Piano Roll
- Full `MidiPattern` model: pitch, start beat, length in beats, velocity.
- **Draw notes** with a single click, **move** by drag, **resize** by dragging the note edge.
- **Ctrl + drag** vertically on a note to change its velocity (heat-mapped color).
- **Scroll and zoom** the piano roll grid independently of the arrangement.
- **Audition notes** instantly through the built-in `PolySynth` (works while transport is paused).
- **Pattern bank**: create, duplicate, delete, and switch between patterns from the left browser.

### 🥁 16-Step Channel Rack
- **5 drum rows** × **16 steps** = 80 velocity-mapped trig pads.
- **5 factory presets**: House, Trap 808, Breakbeat, Techno, Hip-Hop.
- **Swing** 0.00 → 0.60, per-row volume, and one-click **Clear Steps**.
- Steps are grouped visually in fours for readability.
- Trigger pads fire an instant audition hit so you hear what you are programming.

### 🎚 Mixer Console
- One channel strip per track with a **custom vertical dB fader**.
- **Stereo peak meters** with exponential decay per channel.
- Pan control, mute and solo buttons.
- **Master strip** with fader, stereo meter, and live **limiter gain-reduction readout**.

### 🌊 Per-Track DSP Chain (in signal order)
1. **3-Band Parametric EQ** — low 220 Hz / mid band / high 3 kHz crossovers, ±18 dB, with a live **transfer-curve graph**.
2. **Saturator / Overdrive** — tanh waveshaper, drive 1.0 → 8.0 with automatic output normalization.
3. **Stereo Width** — M/S matrix, 0.0 (mono) → 2.0 (wide).
4. **Stereo Echo / Ping-Pong Delay** — independent L/R feedback, mix, time (0.02 → 1.2 s), and a ping-pong toggle.
5. **Reverb** — 4-comb + 2-allpass Schroeder network with room size and damping.
6. **4 Insert FX slots** — custom `.dll` plugins, processed in slot order.
7. **Master Limiter** — soft-knee ceiling limiter with live GR metering.

### 🔌 Dynamic Plugin SDK (C ABI)
- Plugins are plain **`.dll`** files exporting a single symbol: `DawGetPluginInterface`.
- **4 FX slots per track**, loadable at runtime — no restart needed.
- **Runtime rescan** of `./plugins`, `../plugins`, and `../../plugins` folders.
- **Custom DLL browser** through the native Windows file dialog.
- Up to **8 automatable parameters per plugin** rendered as generic sliders — the host does not need to know the plugin ahead of time.
- Clean, versioned ABI (`DAW_PLUGIN_API_VERSION 1`) with no VST3 SDK, no Steinberg license, no COM.

### 💾 Session & Export
- **`.dawproj` save/load** (human-readable text format, `DAW_PROJECT_V2`).
- **WAV export** of the full master mix, including MIDI synth notes, the drum sequencer, all DSP, plugins, and the master limiter.
- Exported as **stereo, 32-bit IEEE float, 44.1 kHz RIFF** — archive-grade quality.
- **Drag & drop `.wav`** straight onto the window to import.
- **Native file dialogs** for WAV import, plugin browse, project open/save, and WAV export.

### 🎨 Studio UI
- **Pre-docked layout** built with `ImGui::DockBuilder` on the very first frame — nothing floats.
- Layout: toolbar (top), browser (left), inspector (right), console (bottom), arrangement (center).
- **Three complete themes**:
  - `FL Studio 21 Dark Orange`
  - `Ableton Live 12 Slate`
  - `Reaper 7 Classic Pro`
- All panels are resizable via the splitter handles.
- Works with the standard ImGui docking branch — no custom patched fork required.

---

## What You Can Do With It

### 1. Ship a commercial DAW / mini-DAW
All dependencies are **MIT / BSD-2 / BSD-3 / zlib / Public Domain**. There is **zero GPL, zero LGPL, zero VST3 SDK**.
You can relink it statically, strip symbols, obfuscate, and distribute closed-source binaries without publishing anything.

### 2. Build a dedicated Stem Player / Backing Track app
Drop the piano roll and playlist, keep the timeline + mixer + stem import, and you have a
**multitrack backing-track player** for worship bands, theatre, dance studios, or karaoke venues:
- 4–16 stem tracks loaded from WAV.
- Per-stem mute / solo / volume / pan.
- Loop region for rehearsal.
- Master limiter for safe live output.
- Export the whole arrangement to a single mixdown WAV.

### 3. Use it as an audio sandbox / teaching tool
The DSP chain is written from scratch in readable, self-contained headers
(`dsp_units.hpp`), which makes it ideal for:
- Teaching biquad EQ, Schroeder reverb, polyBLEP oscillators, and M/S width.
- Prototyping new effects per track before porting them into a realtime engine.
- Benchmarking PortAudio latency on a new machine.

### 4. Embed the engine in a game or interactive instalment
`AudioEngine` is a **plain C++ class** with a clear public API. It has no hard dependency on the UI layer.
You can compile `audio_engine.cpp` + `dsp_units.hpp` + `midi_engine.hpp` **without ImGui, GLFW, or OpenGL**
and drive it from Unreal, Unity (via a C shim), Godot (via GDExtension), or a bespoke renderer.

### 5. Ship a plugin host
The C-ABI loader is a fully functional plugin host for **DAW-native effects**.
You can define your own commercial plugin pack (`.dll` files with `DawGetPluginInterface`)
and sell the plugin library separately from the host.

### 6. Use it as a portfolio / reference project
A single repository that demonstrates:
- Realtime audio (PortAudio callback, lock-free patterns, snapshotting).
- Thread safety under realtime constraints (`try_to_lock`, snapshots, no allocation in the hot path).
- Custom immediate-mode UI widgets (`ImDrawList` faders, knobs, meters, EQ graphs).
- Dynamic library ABI design.
- CMake + FetchContent cross-platform build.

---

## What You Get (Delivery)

| Item | Description |
|------|-------------|
| **Full C++ source** | ~5,500 lines of readable C++17, each file under 1,000 lines |
| **7 source files** | `main.cpp`, `audio_engine.{hpp,cpp}`, `midi_engine.hpp`, `dsp_units.hpp`, `ui_widgets.hpp`, `ui_panels.hpp` |
| **Plugin SDK header** | `include/daw_plugin_api.h` — pure C99, versioned ABI |
| **Working DSP** | 3-band EQ, saturator, ping-pong echo, width, reverb, limiter, polyBLEP synth, drum sequencer |
| **Working UI** | Six docked panels, three themes, custom faders/knobs/meters/EQ graph/piano roll |
| **WAV I/O** | Import via dialog + drag & drop; export 32-bit float RIFF |
| **Session format** | `DAW_PROJECT_V2` text format, side-effect-free load/save |
| **Demo content** | One-click `DEMO` button generates a 24-second 3-stem arrangement |
| **Build system** | CMakeLists.txt + Visual Studio project generation (Windows x64 verified) |

No prebuilt binaries, no license server, no telemetry, no AI components.

---

## Screenshots & Layout

```
┌──────────────────────────────────────────────────────────────────────────┐
│ Toolbar: |<  PLAY  LOOP  BPM  BAR 001:1.1  Snap  Zoom  +WAV  SAVE  EXPORT│
├──────────────┬────────────────────────────────────────────┬──────────────┤
│              │                                            │              │
│  PROJECT     │           ARRANGEMENT PLAYLIST             │  3-BAND EQ   │
│  PATTERNS    │  ┌──────────────────────────────────────┐  │  ├─curve     │
│  + Dup Del   │  │ Track 1  ▓▓▓▓▓▓░░░░▓▓▓▓▓▓░░░░         │  │  SATURATOR   │
│              │  │ Track 2    ▓▓▓▓▓▓▓▓▓▓▓▓░░░            │  │  ECHO        │
│  SAMPLES     │  │ Track 3      ▓▓▓▓░░▓▓▓▓░░             │  │  REVERB      │
│  STEMS       │  └──────────────────────────────────────┘  │  LIMITER     │
│              │                                            │  INSERT FX   │
│  PLUGINS     │                                            │  [+ Load .DLL]│
│  Rescan      │                                            │  SLOT 1      │
│              │                                            │  SLOT 2      │
├──────────────┴────────────────────────────────────────────┴──────────────┤
│ [MIXER CONSOLE]  [PIANO ROLL]  [STEP RACK]                               │
│  ▮▮▮    ▮▮     ▮▮     ▮▮    MASTER                                       │
│  ▮▮▮    ▮▮     ▮▮     ▮▮    ▮▮                                           │
└──────────────────────────────────────────────────────────────────────────┘
```

---

## Tech Stack

| Layer | Technology | Purpose |
|-------|-----------|---------|
| Language | **C++17** | `if constexpr`, structured bindings, `std::filesystem` |
| GUI | **Dear ImGui** (docking branch) | Docked studio UI, custom `ImDrawList` widgets |
| Window / Input | **GLFW 3** | OpenGL 3.0 context, key/mouse, drag & drop callback |
| Audio I/O | **PortAudio** | 44.1 kHz / 256 frames realtime stream |
| WAV Codec | **dr_wav** (dr_libs) | 8/16/24/32-bit PCM, float, mono → stereo, resampling |
| Build | **CMake 3.16+** | `Visual Studio 17 2022` x64 generator verified |
| Platform | Windows 10/11 x64 (verified), Linux / macOS (PortAudio + GLFW portable) | |

---

## Dependencies & Licenses

Every dependency is **permissive** — safe for closed-source commercial products.

| Dependency | License | SPDX | Why It's Safe |
|------------|---------|------|---------------|
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT | `MIT` | Attribution in binary or about box only |
| [GLFW](https://github.com/glfw/glfw) | zlib | `Zlib` | No source disclosure required |
| [PortAudio](https://github.com/PortAudio/portaudio) | MIT | `MIT` | Same as ImGui |
| [dr_libs / dr_wav](https://github.com/mackron/dr_libs) | Public Domain (or MIT-0) | `Unlicense` / `MIT-0` | Zero obligations |
| [libsamplerate](https://github.com/libsndfile/libsamplerate) | BSD-2-Clause | `BSD-2-Clause` | Attribution only |
| **DawEngine Pro** (your code) | **MIT** *(default — change freely)* | `MIT` | Yours to relicense |

> ⚠️ **This project intentionally ships without:**
> - VST3 SDK (dual-licensed, requires Steinberg agreement for closed-source distribution)
> - JUCE (dual-licensed — AGPL or paid)
> - RtAudio with ASIO backend (ASIO SDK license)
> - Any GPL / LGPL audio library
>
> The plugin format is a **custom C ABI** precisely so that you never inherit a third-party plugin licensing obligation.

---

## Project Structure

```
DawEngine/
├── CMakeLists.txt
├── README.md
├── LICENSE
├── include/
│   └── daw_plugin_api.h          # Pure C99 ABI: DawPluginInterface, DawGetPluginInterface
├── src/
│   ├── main.cpp                  # GLFW + OpenGL + ImGui bootstrap, DockBuilder layout
│   ├── audio_engine.hpp          # AudioEngine, StemTrack, PluginSlot, transport API
│   ├── audio_engine.cpp          # PortAudio callback, mixer, DSP, WAV I/O, plugins, project I/O
│   ├── midi_engine.hpp           # MidiNote, MidiPattern, PianoRollState
│   ├── dsp_units.hpp            # ThreeBandEQ, SimpleReverb, MasterLimiter, StepSequencer, PolySynth
│   ├── ui_widgets.hpp            # Themes, MixerFader, RotaryKnob, EqCurveGraph, PeakMeter, PianoRollGrid
│   └── ui_panels.hpp             # Toolbar, Browser, Playlist, Bottom tabs, Inspector
├── libs/
│   ├── imgui/                    # docking branch
│   ├── glfw/
│   ├── portaudio/
│   ├── dr_libs/                  # dr_wav.h
│   └── libsamplerate/
├── plugins/                      # Drop your .dll FX here — auto-discovered
└── build/                        # CMake output (x64-Debug / x64-Release)
```

---

## Build Instructions

### Windows (Visual Studio 2022)

```bash
git clone --recursive https://github.com/your-org/DawEnginePro.git
cd DawEnginePro

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release

# Run
.\build\Release\DawEngine.exe
```

### Windows (from Visual Studio IDE)

1. `File → Open → Folder…` → select the repository root.
2. Visual Studio auto-generates the CMake cache.
3. Set the startup item to **`DawEngine.exe`**.
4. `Build → Build All` (or `Ctrl+Shift+B`), then `F5`.

### Linux

```bash
sudo apt install build-essential cmake libgl1-mesa-dev \
                 libx11-dev libxrandr-dev libxinerama-dev \
                 libxcursor-dev libxi-dev libasound2-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/DawEngine
```

### macOS

```bash
brew install cmake glfw portaudio
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
open build/DawEngine.app
```

### If you use CMake `FetchContent` instead of `libs/`

Replace the `libs/` folder with:

```cmake
include(FetchContent)

FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git
                            GIT_TAG docking)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git
                          GIT_TAG 3.4)
FetchContent_Declare(portaudio GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
                                GIT_TAG v19.7.0)
FetchContent_Declare(dr_libs GIT_REPOSITORY https://github.com/mackron/dr_libs.git
                              GIT_TAG master)

FetchContent_MakeAvailable(glfw portaudio dr_libs imgui)
```

---

## Quick Start Workflow

1. **Launch** — the studio layout docks automatically: toolbar / browser / playlist / inspector / console.
2. **Get content in** — click **`DEMO`** in the toolbar to generate a 3-stem demo band,
   or click **`+WAV`**, or just **drag a `.wav` file onto the window**.
3. **Press `PLAY`** (or hit **Space**). The loop region is highlighted on the ruler in green.
4. **Arrange** — drag clips horizontally, resize them by dragging their left/right edges.
   Snapping is set to **Bar** by default; switch to `Beat`, `1/16`, or `Off` from the toolbar.
5. **Set a loop** — right-click and drag across the ruler. Playback cycles inside the selection.
6. **Mix** — switch to the **MIXER CONSOLE** tab, pull faders, mute/solo, watch the stereo meters.
7. **Shape each track** — click a track, then in the right inspector adjust the **3-BAND EQ** (you see the curve),
   add **Saturator** drive, dial in a **ping-pong echo**, widen or narrow the **stereo image**, and blend **reverb**.
8. **Add a synth part** — click **`+SYNTH`**, open the **PIANO ROLL** tab, and start clicking notes.
   Ctrl+drag a note vertically to change its velocity. Auditioning works while the transport is paused.
9. **Program drums** — click **`+DRUM`**, open **STEP RACK**, choose a preset (House / Trap / Breakbeat / Techno / Hip-Hop),
   toggle the 16 pads, and add swing.
10. **Load a plugin** — under **INSERT FX SLOTS**, click **`+ Load Plugin (.DLL)`**.
    Rescan the `plugins/` folder first, or browse for any custom DLL.
11. **Save the session** — **`SAVE`** in the toolbar writes a `.dawproj`.
12. **Export** — **`EXPORT`** renders a full 32-bit float WAV with all synths, drums, DSP, and the master limiter baked in.

---

## Project File Format (`DAW_PROJECT_V2`)

Plain-text, line-oriented, forward-compatible. Anything the loader does not recognize is skipped.

```
DAW_PROJECT_V2
BPM 128
MASTER 0.85
LOOP 1 0 15.0
TRACKS 3
TRACK
NAME 01_Punchy_Drums
FILE demo:0
TYPE 0
COLOR 4289005734
CLIP 0 1058400 0
MIX 1 0 0 0
EQ 0 0 0
DRIVE 1
ECHO 0 0.35 0.32 0
SPACE 1 0
ENDTRACK
…
PATTERNS 1 0
PATTERN
PNAME Pattern 1
LENGTH 16
NOTES 5
NOTE 60 0 1 0.9
NOTE 63 1 1 0.85
…
ENDPATTERN
```

**Forward-compatibility:** a newer build may emit extra keys; older builds ignore them.
`FILE demo:N` re-synthesizes a demo stem instead of reading a WAV path, so demo projects survive relocation.

---

## Plugin SDK (C ABI)

`include/daw_plugin_api.h`:

```c
#define DAW_PLUGIN_API_VERSION 1

typedef struct DawPluginParamInfo {
    const char* name;
    float minValue;
    float maxValue;
} DawPluginParamInfo;

typedef struct DawPluginInterface {
    int apiVersion;

    const char* pluginName;
    const char* vendorName;

    void* (*createInstance)(int sampleRate);   // host passes 44100
    void  (*destroyInstance)(void* instance);
    void  (*processAudio)(void* instance, float* left, float* right, int numFrames);

    int   (*getParamCount)(void* instance);
    void  (*getParamInfo)(void* instance, int index, DawPluginParamInfo* outInfo);
    float (*getParamValue)(void* instance, int index);
    void  (*setParamValue)(void* instance, int index, float value);
} DawPluginInterface;

/* Export this symbol from your DLL: */
/* __declspec(dllexport) DawPluginInterface* DawGetPluginInterface(void); */
```

**Minimal plugin skeleton:**

```c
#include "daw_plugin_api.h"
#include <math.h>
#include <stdlib.h>

typedef struct { int sampleRate; float drive; } MyFx;

static void* Create(int sr) { MyFx* f = calloc(1, sizeof(MyFx)); f->sampleRate = sr; f->drive = 1.0f; return f; }
static void  Destroy(void* i) { free(i); }
static void  Process(void* i, float* l, float* r, int n) {
    MyFx* f = (MyFx*)i;
    for (int s = 0; s < n; ++s) {
        *l = tanhf(*l * f->drive);
        *r = tanhf(*r * f->drive);
        ++l; ++r;
    }
}
static int   ParamCount(void*) { return 1; }
static void  ParamInfo(void*, int, DawPluginParamInfo* o) { o->name = "Drive"; o->minValue = 1.0f; o->maxValue = 8.0f; }
static float GetParam(void* i, int) { return ((MyFx*)i)->drive; }
static void  SetParam(void* i, int, float v) { ((MyFx*)i)->drive = v; }

static DawPluginInterface g_iface = {
    DAW_PLUGIN_API_VERSION, "My Drive", "My Company",
    Create, Destroy, Process,
    ParamCount, ParamInfo, GetParam, SetParam
};

__declspec(dllexport) DawPluginInterface* DawGetPluginInterface(void) { return &g_iface; }
```

**Note on interleaved buffers:** the host calls `processAudio(instance, &left, &right, frames)`
one sample at a time in the current build. If your ABI variant uses interleaved in/out buffers,
flip `#define DAW_PLUGIN_PROCESS_INTERLEAVED 1` at the top of `audio_engine.cpp` and rebuild.

---

## Threading & Real-Time Safety Model

Realtime audio is unforgiving; this engine is written with the following invariants:

| Concern | Solution |
|---------|----------|
| **Track list mutation** while audio is running | `std::recursive_mutex m_audioMutex` held by UI structural edits; audio callback uses `std::try_to_lock` and outputs silence if it can't acquire — no UAF, no blocking |
| **Note list mutation** while audio is running | `m_patternMutex` protects `m_patterns`; the audio thread only reads a **fixed 512-note snapshot** (`MAX_SNAP_NOTES`) refreshed under `try_lock` |
| **`m_activePatternIndex` race** | Written only by UI thread; audio thread reads into a local `int` and clamps without writing back |
| **Structural UI edits (UP/DN/DUP/X)** | After the operation, the loop **breaks immediately** — the referenced `StemTrack&` is considered dead |
| **Large stack allocations in the callback** | None. Note timing is computed on the fly with `llround` + modulo, not stored in 8 KB stack arrays |
| **Plugin instance lifecycle** | Loaded / destroyed only under `m_audioMutex`, never from the callback |
| **Zipper noise on parameter changes** | DSP parameters are POD floats read per-sample; smoothing is a future enhancement (see roadmap) |

---

## Limitations / Roadmap

The engine is complete enough to ship, but here is an honest list of what it does **not** do yet.

**Not implemented**
- MIDI file (`.mid`) import / export — patterns are stored in `.dawproj` only.
- Audio recording from an input device (playback-only right now).
- Time-stretching / pitch-shifting of imported loops (imports are 1:1 resampled to 44.1 kHz via linear interpolation).
- VST2 / VST3 / AU / CLAP hosting — only the custom C ABI is supported, intentionally.
- Undo / redo history.
- Automation lanes / envelopes.
- Sample-accurate plugin delay compensation (PDC).
- Multi-window / detachable panels.

**Planned / good first contributions**
- [ ] MIDI file import/export (SMF type 0/1).
- [ ] Recording to track (PortAudio input stream → `StemTrack::audioData`).
- [ ] Parameter smoothing (one-pole ramp per DSP param) to kill fader zipper noise.
- [ ] Plugin delay compensation per insert slot.
- [ ] Pencil-tool freehand automation curves.
- [ ] Undo stack with a snapshot-based command pattern.
- [ ] High-quality resampling via libsamplerate instead of linear interpolation.
- [ ] WASAPI exclusive / ASIO output backends (with correctly licensed SDKs).

---

## Commercial Use

**TL;DR:** You can ship this in a closed-source commercial product, sell it, obfuscate it, and never publish your changes.

**Dependency compliance checklist**
- ✅ Ship a `NOTICE.txt` (or an About box) listing Dear ImGui (MIT), GLFW (zlib), PortAudio (MIT), dr_libs (Public Domain / MIT-0), libsamplerate (BSD-2).
- ✅ That's it. No source disclosure, no copyleft, no license server, no royalties.
- ❌ Do not link against VST3 SDK, JUCE AGPL, or any GPL audio library without a separate commercial agreement.

**What you're free to do**
- Rebrand the app, reskin it with your own theme, strip the "DawEngine Pro" name.
- Sell it as a "Live Stem Player", "Rehearsal Backing Track Studio", "Church Multitrack Player", "Karaoke Stem Mixer", "Game Audio Authoring Tool", or anything else.
- Ship a **free demo** (2 tracks, 8 steps) and a **paid Pro** (16 tracks, 4 FX slots, WAV export).
- Sell it as an **SDK** — mirror the plugin ABI and let third parties sell plugins for your host.

---

## License

**DawEngine Pro source code:** MIT — see [`LICENSE`](LICENSE).

