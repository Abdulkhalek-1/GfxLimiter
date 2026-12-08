# GfxLimiter: GTA V Legacy runtime graphics limiter

[![build](https://github.com/Abdulkhalek-1/GfxLimiter/actions/workflows/build.yml/badge.svg)](https://github.com/Abdulkhalek-1/GfxLimiter/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/Abdulkhalek-1/GfxLimiter)](https://github.com/Abdulkhalek-1/GfxLimiter/releases/latest)
[![license](https://img.shields.io/github/license/Abdulkhalek-1/GfxLimiter)](LICENSE)

**Author:** [abdulkhalek](https://github.com/Abdulkhalek-1) · **License:** MIT · [Changelog](CHANGELOG.md) · **[Download the latest release](https://github.com/Abdulkhalek-1/GfxLimiter/releases/latest)**

A ScriptHookV `.asi` plugin for **GTA V Legacy (single-player only)**. It pushes graphics and world-detail parameters **below the game's normal minimum** (including negative values where the parameter takes a plain number) and applies them **while the game runs**, from an in-game Dear ImGui menu.

> GTA V **Enhanced** is not supported. The plugin detects `GTA5_Enhanced.exe` and refuses to touch the game. Do not use in GTA Online; ScriptHookV itself closes the game when you go online, and this plugin also stops applying anything if a network session is detected.

## Screenshots

| Distance & LOD | World Objects |
|---|---|
| ![Distance & LOD: runtime rows and settings.xml rows](docs/screenshots/distance-lod.webp) | ![World Objects: hide movable objects, trees, poles and more](docs/screenshots/world-objects.webp) |

![Options & about: toggle key, UI scale, game detection](docs/screenshots/options-about.webp)

## What can really change at runtime

GTA V has no documented interface for changing the *menu* graphics options (texture/shader/shadow/reflection quality, MSAA, resolution and so on) at runtime. They live in an internal settings structure whose layout is undocumented and changes between builds. This plugin does **not** use guessed memory offsets. It uses two mechanisms, and the UI labels every row with the one it uses:

| Mechanism | Takes effect | Label in UI |
|---|---|---|
| **Game natives** called from the ScriptHookV script thread. Some are "this frame" natives (called every frame), some set persistent state (re-asserted every second, restored when switched off). | Immediately | *Runtime - applies immediately* |
| **settings.xml** (`Documents\Rockstar Games\GTA V\settings.xml`). Only the `value="..."` attribute of keys already in your file is edited; every other byte is preserved. A backup is made on the first write. | **Next game start only**. Never reported as live. | *settings.xml - NOT live* |

Every native hash, name, parameter list and minimum game build was checked against the community native database ([alloc8or/gta5-nativedb-data](https://github.com/alloc8or/gta5-nativedb-data)) and the ScriptHookV SDK's `natives.h`. Where a native's parameter is undocumented, the tooltip says so.

### Runtime parameters

Orange rows in the UI are *experimental*: the native is real, but its parameter semantics or engine default are not fully documented.

| Category | Parameter | Native(s) | Mode | Default limits | Notes |
|---|---|---|---|---|---|
| Distance & LOD | LOD / distance scale | `OVERRIDE_LODSCALE_THIS_FRAME` | per-frame | 0 … 200 | Native DB: normal 1.0, max ~200. Live engine value read back via `GET_LODSCALE`. **In-game testing showed negative values act like their positive counterpart**, so 0 is the floor |
| Distance & LOD | Disable distant cars | `SET_DISTANT_CARS_ENABLED` | persistent | bool | restored with `true` |
| Distance & LOD | Disable distant vehicle lights | `DISABLE_VEHICLE_DISTANTLIGHTS` | persistent | bool | restored with `false` |
| Textures & Streaming | Reduce ped / vehicle model budget | `SET_REDUCE_PED_MODEL_BUDGET`, `SET_REDUCE_VEHICLE_MODEL_BUDGET` | persistent | bool | |
| Shadows | Shadow distance (cascade bounds) *(exp.)* | `CASCADE_SHADOWS_SET_CASCADE_BOUNDS_SCALE` | persistent | -2 … 10 | reset via `CASCADE_SHADOWS_INIT_SESSION` |
| Shadows | Split Z exp weight *(exp.)* | `CASCADE_SHADOWS_SET_SPLIT_Z_EXP_WEIGHT` | persistent | -2 … 10 | reset via `INIT_SESSION` |
| Shadows | Shadow filter | `CASCADE_SHADOWS_SET_SHADOW_SAMPLE_TYPE` | persistent | `CSM_ST_POINT` … | `CSM_ST_POINT` is below the lowest menu soft-shadow option |
| Shadows | Screen-size check *(exp.)* | `CASCADE_SHADOWS_SET_SCREEN_SIZE_CHECK_ENABLED` | persistent | bool | |
| Shadows | Shadowed lights without shadows | `RENDER_SHADOWED_LIGHTS_WITH_NO_SHADOWS` | persistent | bool | |
| Lighting | Turn off artificial lights *(exp.)* | `SET_ARTIFICIAL_LIGHTS_STATE` | persistent | bool | EMP-style blackout |
| Lighting | Remove cloud layers *(exp.)* | `UNLOAD_ALL_CLOUD_HATS` | persistent | bool | removes the clouds; re-done every second because weather changes reload them. No restore native: clouds return with the next weather change. Weather itself is unchanged. (`SET_CLOUDS_ALPHA` was tried and had no visible effect in-game) |
| Water | Deep ocean wave scaler | `SET_DEEP_OCEAN_SCALER` | persistent | -2 … 10 | read back via `GET_DEEP_OCEAN_SCALER`, restored with `RESET_DEEP_OCEAN_SCALER` |
| Post Processing | Motion blur strength (runtime) / scaling *(exp.)* | `SET_GAMEPLAY_CAM_MAX_MOTION_BLUR_STRENGTH_THIS_UPDATE`, `…_SCALING_THIS_UPDATE` | per-frame | -1 … 5 | |
| Post Processing | Film noise override *(exp.)* | `SET_NOISEOVERIDE` + `SET_NOISINESSOVERIDE` | persistent | -1 … 5 | |
| Post Processing | Suppress AnimPostFX *(exp.)* | `ANIMPOSTFX_STOP_ALL` | per-frame | bool | also stops scripted screen effects |
| Particles & Detail | Disable decals | `SET_DISABLE_DECAL_RENDERING_THIS_FRAME` | per-frame | bool | |
| Particles & Detail | Disable procedural objects | `DISABLE_/ENABLE_PROCOBJ_CREATION` | persistent | bool | |
| Particles & Detail | Grass cull sphere radius *(exp.)* | `PROCGRASS_ENABLE_CULLSPHERE` (slot 0, follows player) | per-frame | 0 … 2000 | a negative radius is meaningless, so not offered |
| Particles & Detail | Bullet-impact / footstep / collision / slipstream particle LOD range *(exp.)* | `SET_PARTICLE_FX_*_LODRANGE_SCALE` | persistent | -1 … 10 | default assumed 1.0; slipstream needs build 1011+ |
| Particles & Detail | Disable in-water particles | `DISABLE_IN_WATER_PTFX` | persistent | bool | needs build 2060+ |
| Particles & Detail | Remove particles within radius *(exp.)* | `REMOVE_PARTICLE_FX_IN_RANGE` | per-frame | 0 … 5000 | destructive, visual only |
| World Objects | **Hide ALL movable objects** | ScriptHookV `worldGetAllObjects` + `SET_ENTITY_VISIBLE` | persistent (object pool swept every 0.5 s) | bool | every object in the pool regardless of model, so map-mod props are included; skips mission objects and objects held by peds (weapons, phones); collision stays |
| World Objects | **Also remove collision (= remove objects)** | `SET_ENTITY_COLLISION` + `FREEZE_ENTITY_POSITION` | persistent (swept) | bool | every object hidden by the World Objects controls also loses collision and is frozen in place, so it is effectively removed; reversible (objects are not deleted, because deleted map objects respawn when the area reloads) |
| World Objects | **Movable object render distance (m)** | `SET_ENTITY_LOD_DIST` / `GET_ENTITY_LOD_DIST` | persistent (swept) | 0 … 2000 | objects (incl. map-mod props) drawn only within N m; 0 = never; original per-object distance restored when off |
| World Objects | **Hide custom models** | `CREATE_MODEL_HIDE` + `SET_ENTITY_VISIBLE` | persistent | bool | models listed in `settings.json` → `options.custom_hidden_models` (names or `0x` hashes); the only way to reach *static* map-mod models, which are not in the object pool |
| World Objects | Hide trees & palms / bushes, cacti & crops / street lights, poles & pylons / traffic lights & rails / electrical boxes | `CREATE_MODEL_HIDE` + `REMOVE_MODEL_HIDE` over the whole map, plus `SET_ENTITY_VISIBLE` on matching spawned non-mission objects (object-pool sweep every 0.5 s) | persistent (not re-asserted) | bool | Model names from [DurtyFree/gta-v-data-dumps](https://github.com/DurtyFree/gta-v-data-dumps) `ObjectList.ini`; map entities the engine doesn't treat as objects may stay visible |
| Population & Density | Ped, scenario ped, vehicle, random vehicle, parked vehicle density | `SET_*_DENSITY_MULTIPLIER_THIS_FRAME` | per-frame | -1 … 10 | game uses 0–1; values < 0 passed through |
| Population & Density | Ambient ped / vehicle spawn range *(exp.)* | `SET_AMBIENT_*_RANGE_MULTIPLIER_THIS_FRAME` | per-frame | -1 … 10 | |

**Negative values:** for float parameters the value goes to the engine unmodified. Where a getter native exists, the **"(engine: x)"** read-back in the Status column shows what the engine actually uses, so you can see clamping directly. For the other parameters, whether the engine clamps negatives is **unverified**. Boolean and choice parameters have no negative form. Radii start at 0.

### settings.xml keys (next launch)

Rows that have a live counterpart show **"Live: '…' above"**. Use the runtime row for an in-game change:
`MotionBlurStrength` → *Motion blur strength (runtime)*, `Shadow_Distance` → *Shadow distance (cascade bounds)*,
`ShadowQuality` / `Shadow_SoftShadows` → *Shadow filter*, `LodScale` / `MaxLodScale` → *LOD / distance scale*,
`CityDensity` → *Ped density*, `GrassQuality` → *Grass cull sphere*, `ParticleQuality` → particle LOD ranges.
There is no native that changes the shadow-map **resolution** (ShadowQuality) or texture/shader quality of the running game.

The plugin reads **every** key in the `<graphics>` block of *your* `settings.xml`, so keys that exist only in some game versions still appear (unknown keys go under Advanced). Known Legacy keys (TextureQuality, ShaderQuality, ShadowQuality, Shadow_SoftShadows, Shadow_Distance, Shadow_SplitZStart/End, ReflectionQuality, ReflectionMSAA, WaterQuality, ParticleQuality, GrassQuality, Tessellation, SSAO, MSAA, FXAA/TXAA, PostFX, DoF, MotionBlurStrength, LodScale, MaxLodScale, Ped/VehicleLodBias, CityDensity, variety multipliers, …) get labels and their community-documented menu ranges.

* **Integer quality levels** default to their menu range (for example TextureQuality 0–2). A value below 0 would index outside the engine's quality tables, so the lowest valid value is the default floor. You can widen the limit per key ("Limits" button) at your own risk.
* **Float keys** default to -1 … 10 (community low-end configs use, for example, `LodScale -0.1`).
* If you change graphics in the game's own menu after writing, the game rewrites `settings.xml`.

## Install

1. Install the latest **ScriptHookV** and its ASI loader (`dinput8.dll`) from <https://www.dev-c.com/gtav/scripthookv/>. The plugin was built against the interface of SDK 1.0.617.1a; current runtime v3889.0 supports Legacy build 1.0.3889.0.
2. Download `GfxLimiter-<version>-GTAV-Legacy.zip` from [Releases](https://github.com/Abdulkhalek-1/GfxLimiter/releases/latest) and copy the contents of its `GTAV\` folder (`GfxLimiter.asi` and the `GfxLimiter\` folder) into the folder that contains `GTA5.exe`.
3. Start the game in story mode and press **F7** (configurable) to open the menu.

Files the plugin creates: `GfxLimiter\gfxlimiter.log` (rotates at 1 MB), `GfxLimiter\imgui.ini` (window layout), `settings.xml.gfxlimiter-backup` next to your settings.xml on the first write.

## Using the menu

* **Mod enabled**: master switch. Off = no natives are called, and persistent overrides are restored.
* **Auto-apply**: runtime edits take effect while you drag. When it is off, use **Apply** / **Revert**.
* Per row: **On** checkbox (override vs engine default), slider plus exact numeric input (press Enter), **Reset**, **Limits** (hard min/max; out-of-range input is *rejected with a message, never silently clamped*).
* Status column: `Live` (native called with your value), `Not applied` (staged, Apply pending), `Default`, `Blocked` (mod off, loading screen, online), `Unsupported` (native missing on your build).
* **Reset category**, **profiles** (Load / Save / Save as / Rename / Delete, stored in `GfxLimiter\profiles\*.json`; names may use letters, digits, spaces, `_` and `-`), **Save config** (`GfxLimiter\settings.json`, loaded at startup).
* **Next profile key** (Options & about, unbound by default): loads the next profile in alphabetical order, wrapping around, and applies it at once, with the menu open or closed. A game notification shows the profile name. settings.xml values from the profile are only staged, as with **Load**.
* settings.xml section: **Write settings.xml**, **Reload from disk**, **Discard unsaved**, **Restore backup**.
* Mouse: while the menu is open the plugin switches the game into its own cursor mode (`SET_MOUSE_CURSOR_THIS_FRAME`, as the in-game browser does) and drives the menu from the game's cursor controls (237–242), falling back to the Windows cursor position. The menu draws the arrow. Keyboard: arrows/Tab/Space/Enter navigate.

Shipped profiles: `potato` (everything below minimum), `ultra_low` (moderate runtime reductions; menu-minimum settings.xml), `custom` (template).

### Configuration file

`GfxLimiter\settings.json` (comments allowed; unknown fields are preserved on save):

```json
{
  "version": 1,
  "options": { "toggle_key": 118, "next_profile_key": 0, "ui_scale": 1.0, "settings_xml_path": "", "last_profile": "",
               "log_debug": false, "mod_enabled": true, "auto_apply": true,
               "custom_hidden_models": ["prop_bench_01a", "0x1A2B3C4D"] },
  "state": {
    "settings": { "lod_scale": { "override": true, "value": 0.3 } },
    "limits":   { "lod_scale": { "min": -2, "max": 200 } },
    "settings_xml": { "TextureQuality": 0 },
    "settings_xml_limits": { "LodScale": { "min": -1, "max": 10 } }
  }
}
```

`toggle_key` and `next_profile_key` are Windows virtual-key codes (118 = F7; 0 = unbound). Profiles use the same `settings` / `limits` / `settings_xml` schema.

## Build

No ScriptHookV SDK download is needed. Its license forbids redistributing it, so the import library is generated at build time from the list of ScriptHookV's exported symbol names (`cmake/ScriptHookV.*.def`, taken from the SDK's `ScriptHookV.lib`). Dependencies are fetched by CMake with pinned versions and SHA-256 hashes:

* Dear ImGui **v1.93.0** (DX11 + Win32 backends), MIT
* nlohmann/json **v3.12.0**, MIT

**Windows / MSVC (Visual Studio 2022 or Build Tools, x64):**

```bat
build.bat
```

or `cmake -S . -B build-msvc -A x64 && cmake --build build-msvc --config Release`.

**MinGW-w64 cross-compile (Linux):**

```sh
cmake -S . -B build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw
cmake --install build-mingw --prefix release/GTAV
```

`scripts/package.sh` does the MinGW build and produces the release zip (`release/GfxLimiter-<version>-GTAV-Legacy.zip`). CI (`.github/workflows/build.yml`) runs the offline tests, the MinGW package and an MSVC build on every push.

**Offline tests (any host):**

```sh
cmake -S . -B build-host -G Ninja && cmake --build build-host && ctest --test-dir build-host --output-on-failure
```

For an offline build, set `FETCHCONTENT_SOURCE_DIR_IMGUI` / `FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON` to extracted copies.

## Architecture

```
src/main.cpp                   DllMain -> mod lifecycle
src/shv/shv.*                  ScriptHookV binding (MSVC: decorated imports; MinGW: aliased imports)
src/shv/natives.hpp            the natives used, with verified hashes
src/mod/mod.*                  context, init on script thread, main loop, file actions
src/mod/game_info.*            exe name + VERSIONINFO -> edition/build checks
src/graphics/graphics_setting.* metadata types, validation (no silent clamping)
src/graphics/settings_catalog.* parameter definitions + settings.xml key metadata
src/graphics/graphics_manager.* thread-safe staged/active state, limits, settings.xml staging
src/graphics/runtime_controller.* the only code that calls natives (script thread)
src/graphics/settings_xml.*    format-preserving settings.xml editor
src/ui/ui_manager.*            ImGui context, Present callback, WndProc subclass
src/ui/menu.*                  the menu (talks only to GraphicsManager/Config/Profiles)
src/config, src/profiles       JSON persistence; src/utils logger + paths
tests/                         offline tests for the platform-independent core
```

Threads: the UI edits the **staged** state on the render thread. Apply copies it to the **active** state, which the runtime controller reads on the script thread and applies with natives. Status flows back through the same mutex-guarded model. When the menu is closed the Present callback returns immediately (no ImGui frame, no draw calls).

## Safety

* No memory patching, no pattern scanning, no hard-coded offsets. All game interaction goes through ScriptHookV natives.
* Each native is gated by the game build it first appeared in. The edition is checked (Enhanced is refused, unknown executables get a warning). Nothing is applied during loading screens or network sessions.
* Persistent overrides are re-asserted at most once per second and restored with their reset native when switched off or when the mod is disabled.
* JSON input is size-limited and parsed without exceptions. Invalid entries are skipped with a logged warning. File writes are atomic (temp file + rename).
* **Limitation:** on ScriptHookV script reload (Ctrl+R) or unload, natives cannot be called from `DllMain`. Per-frame overrides stop by themselves, but persistent ones stay in effect until the game restarts (or the mod is reloaded and switched off).

## Verification status

In-game testing is done by the author on GTA V Legacy. Verified automatically in the build environment (Linux):

* The core (validation, staging/apply/revert, limits, settings.xml editing byte-for-byte, config/profile round-trips preserving unknown fields, shipped profiles, model hashing and groups) passes **378 offline checks** (`tests/test_main.cpp`), also under ASan/UBSan.
* The plugin cross-compiles with MinGW-w64 GCC 16 with **zero warnings** (`-Wall -Wextra`). The resulting PE32+ x64 DLL imports exactly the 12 ScriptHookV symbols under their MSVC-decorated names, plus system DLLs (UCRT, D3D compiler 47, user32, version, shell32, ole32, dwmapi). It exports no symbols.

**Not verified automatically (needs the game):**

* Loading in GTA V, the UI rendering and input, and every runtime parameter's visible effect. In particular: whether the game's cursor handling lets the ImGui cursor move freely (keyboard navigation is the fallback), how each experimental native behaves with your values, and engine handling of negative values (use the read-back column where available).
* The settings.xml key ranges are community-documented, not engine-verified.

If something misbehaves, enable *Debug logging* in Options and check `GfxLimiter\gfxlimiter.log`.

## Reporting problems

Open an [issue](https://github.com/Abdulkhalek-1/GfxLimiter/issues/new/choose) with your game build and `GfxLimiter\gfxlimiter.log` (enable *Debug logging* first).

## License and credits

GfxLimiter © 2026 abdulkhalek, released under the [MIT License](LICENSE). Dear ImGui and nlohmann/json are MIT-licensed; their notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). ScriptHookV is © Alexander Blade and is not distributed with this mod. Object model lists are derived from DurtyFree's GTA V data dumps.
