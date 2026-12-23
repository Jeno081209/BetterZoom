# BetterZoom — source snapshot v2.6.0

Native preload mod for Minecraft Bedrock (Android, arm64-v8a), loaded by
LeviLaunchroid / BreezeLauncher through its preloader (`pl::` SDK).

Snapshot date: 2026-12-04. Verified game builds: 26.40.5 / 26.44.3 / 26.45.1 /
26.50 / 26.51.1 / 26.52 / 26.60 (signature matrix re-run on 26.62 and 26.66).

## What's inside

| Path | Notes |
| --- | --- |
| `src/` | C++ sources. `ZoomMod.cpp` (hooks, touch, overlay), `Feedback.cpp` (haptics + sound), `ZoomConfig.cpp`, `Signatures.hpp` (byte signatures) |
| `include/pl/` | preloader SDK headers (`pl::mod`, `pl::memory`, `pl::input`, `pl::modmenu`) |
| `lib/libpreloader-1.5.16.so` | link-time stub only; the real preloader is provided by the launcher at runtime |
| `third_party/` | nlohmann-json + fmt (header only) |
| `config/` | default `config.json`, `config.schema.json`, button images |
| `resources/` | `minecraft.ttf` (indicator font) + `spyglass_zoom_in.wav` (zoom sound) |
| `scripts/package_levipack.py` | builds the `.levipack` (zip with `manifest.json` + `libbetterzoom.so`) |
| `verify/` | offline checks that need no device: `verify_consume.py` (touch consume/strip decision table) and `verify_zoom_math.py` (80x/10000x clamps, FOV floor, extended sensitivity blend) |
| `build.sh` | one-command build: clang → link → self-check (export surface / NEEDED / no undefined `_ZN2lm…`) |

`build/` and any `*.levipack` are intentionally absent — they are products.

## Build

Requires an NDK r28c sysroot (API 28) and clang ≥ 16 (libc++ from r28c needs it),
plus `libpreloader-1.5.16.so` and `third_party/fmt` (both included).

```bash
# toolchain: either a system clang ≥ 16 with a proper sysroot ...
export NDK_SYSROOT=/path/to/ndk-sysroot
# ... or the workspace-local one used during development:
source /path/to/workspace/.tools/tc/env.sh

bash build.sh                    # build + self-check
python3 scripts/package_levipack.py --root . --out BetterZoom_v2.6.0.levipack
```

The self-check refuses to finish if the mod exports anything but
`PLGetModRegistration`, if `libpreloader.so` is missing from `NEEDED`, or if any
own symbol (`_ZN2lm…`) is left undefined — all three have silently broken mods
before.

## Packaging by hand

```bash
python3 scripts/package_levipack.py --root . --out BetterZoom.levipack
```

The zip's top-level directory must be the runtime mod id (`betterzoom/`), and
`manifest.json:entry` must match the built `.so` name; the script enforces both.

## Runtime notes

- Haptics use `Vibrator` + `VibrationEffect`; the preset waveforms
  (`createPredefined`) were calibrated against **OnePlus ACE 5 Pro / Android 16**.
  Other devices or ROMs may ignore them; rotor (ERM) motors will not reproduce
  the linear-motor feel.
- The zoom sound is a fixed sample (`SoundPool`), loaded once at enable.
- Signatures are byte-verified against the game libraries listed above; if the
  game updates, re-run the verification matrix before shipping
  (`project/src/Signatures.hpp` documents the derivation workflow).

## License / upstream

The mod code here is the author's. `pl/` headers and the preloader stub come from
LiteLDev's LeviLaunchroid (Apache-2.0); nlohmann-json (MIT) and fmt (MIT) are
vendored under `third_party/`.
