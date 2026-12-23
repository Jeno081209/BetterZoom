# Changelog

All notable changes to **BetterZoom** — a Flarial-style zoom mod for Minecraft
Bedrock (Android / arm64-v8a), shipped as a LeviLauncher/BreezeLauncher
`preload-native` mod (`.levipack`).

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the
project uses [Semantic Versioning](https://semver.org/). "Game build" means the
numbered Minecraft Bedrock build whose `libminecraftpe.so` the byte signatures
were re-verified against (26.40 … 26.60).

## Versioning note

During the 2026-10-29 work the feature work was staged as `2.6.0` (sound +
haptics) and `2.6.1` (step-driven haptics). Those package names were internal
test labels only — nothing was published under them. Everything is released as
**2.5.0**, which is the number the launcher shows and the number this changelog
tracks. The earlier 2.5.0 package (26.60 support, no feedback features) is kept
as `产出/其他项目/BetterZoom_v2.5.0_26.60-only_superseded.levipack`.

---

## [2.6.0] — 2026-12-04

### Added

- **Extended zoom range, unlocked by a manual switch.** "Extended Zoom (up to
  10000x)" raises the ceiling from 80x to 10000x; "Extended Start Level"
  (1x-10000x) sets where the unlocked range starts. Both are off/500x by
  default, so nothing changes for anyone who does not flip the switch.
  10000x on a 70 deg base FOV is 0.007 deg, so the FOV floor moved from a flat
  0.1 deg to `max(0.0005, base / maxLevel)` - never exactly zero, because the
  world projection divides by `tan(fov/2)`.
- With the extended switch on, the slide is **multiplicative**: 50 px at the
  default sensitivity is about 2.7x at any level. The old additive FOV step
  would have jumped from 80x to the cap in one or two events, because the whole
  extended range fits in a few thousandths of a degree.
- The indicator prints whole numbers at 1000x and above (x10000), and its chip
  is wider so the five-digit readout fits.
- Look sensitivity in the extended range eases from the shipped 80x blend
  towards the magnification itself (blended over one octave, 80x -> 160x), so
  10000x is slow instead of spinning at the 80x rate. Unchanged below 80x.

### Fixed

- **Pressing the zoom button no longer starts a long-press block break in
  touch-control mode** ("触摸穿透"). The 2.5.x strip did remove the button
  finger from the converted touch struct, but it left that finger's data in the
  freed slot. The game's consumer chain
  (`onTouchEventNative` -> `GameActivityMotionEvent_fromJava` -> its
  `onTouchEvent`) indexes `pointer[0]` for a DOWN without always honouring
  `pointerCount`, so it still saw the button finger's position and started its
  "hold to break" timer. The freed slot is now poisoned: toolType cleared and
  every coordinate moved far outside the screen, with the id kept so a consumer
  that uses the id as an array index stays in bounds.
- The strip flag now survives its own UP event (it is cleared at the start of
  the next event), so the game does not receive the button finger's UP either -
  a lone UP at the button position reads as a tap and can place/use a block.
- **The launcher touch callback never consumes.** An earlier 2.6.0 draft
  consumed the button DOWN, which broke Android gesture delivery: with the
  button pressed first, the second finger's POINTER_DOWN was undeliverable and
  camera look died (confirmed on device; "look first, then press zoom" still
  worked, which is the signature of a missing DOWN target).
- The slide/drag logic moved from the game-touch hook into the launcher touch
  callback. It works even when `GameActivityMotionEvent_fromJava` cannot be
  resolved, and it no longer reads the version-dependent slot layout for the
  gesture itself.

### Changed

- Zoom config gained `extendedZoom` (bool) and `extendedZoomLevel` (float);
  `defaultZoomLevel` may now hold up to 10000 because "Save Zoom Level" writes
  the current level back to it.
- Module off / unload clears the per-finger button state, so a consumed DOWN
  can never leave a stale button finger behind.

## [2.5.7] — 2026-10-30

### Changed

- **One haptic emitter per drag, and it respects the switch.** With detents on,
  the drag path emitted a pulse on every touch event (the level is blended, so it
  changes each time) in addition to the detent pulse, and that extra emitter did
  not check `slideHaptics` - hence "the vibration toggle does nothing" and a buzz
  at low detent strength. The two modes now share a single emitter, and both are
  gated by `slideHaptics`.
- **Detents keep the remembered level.** The drag anchor was taken from the
  camera FOV at activation, which is still the base FOV until the animation runs,
  so the first drag event read 1x and snapped the saved level away. The anchor is
  now the engaged target, and it is re-synchronised when the detent toggle is
  flipped.
- Tick spacing is unaffected by detent strength: pulses follow the detent index,
  so a soft (45%) or hard (100%) pull gives the same rhythm.

## [2.5.6] — 2026-10-30

### Changed

- **Animation haptics are scoped to a zoom transition.** The 2.5.2 ticker read the
  FOV every frame, so the game's own FOV changes - sprinting, swimming, eating -
  were indistinguishable from zooming and produced phantom ticks. Ticks now need
  (a) a zoom state change less than 700 ms ago and (b) no finger on the button
  (the drag path owns the haptics then), and they are accumulated from
  `current / target`, which is invariant to the game's FOV scaling.
- **Detent strength is adjustable, and the default is a soft pull.** New slider
  "Detent Strength (%)": 100 parks exactly on the stop (the 2.5.3 feel), 0 is
  continuous, and the default 45 pulls the level part-way towards the stop in log
  space, so the wheel is felt without fighting the finger. Haptics follow the
  detent index rather than the displayed level, so a soft snap does not turn into
  one pulse per touch event.

## [2.5.5] — 2026-10-30

### Changed

- **Zoom detents are off by default.** On the test device the sticky feel read as
  fighting the finger more than helping; the toggle is still there under
  "Zoom Detents" for anyone who wants a ratcheted wheel.

## [2.5.4] — 2026-10-30

### Changed

- **Detents now accumulate finger travel before snapping.** 2.5.3 quantised the
  result of every single touch event, so a slow drag that delivered many
  sub-detent deltas moved the camera nowhere - it felt stuck, worst at low
  magnification where one step is the largest in FOV terms. The drag now adds up
  in a continuous FOV accumulator and only the *result* is snapped, so slow and
  fast drags cross a detent in the same amount of travel.
- Detent strength is unchanged (still round-to-nearest, so half a step of travel
  changes the stop); raising `hapticStepPercent` still coarsens the wheel and
  thinning the pulses with it.

## [2.5.3] — 2026-10-30

### Added

- **Zoom detents (snapping).** The magnification now only takes values on the
  ladder `(1 + step)^k` — with the default 10% step that is 1.00×, 1.10×,
  1.21×, 1.33× … 80× (46 stops). A nudge inside a detent does nothing; crossing
  one moves exactly one step, plays exactly one haptic pulse, and the on-screen
  indicator shows the snapped value, so what you feel and what you read agree.
- Toggle `Zoom Detents` in the mod menu, on by default. It shares
  `hapticStepPercent` with the haptics, so changing the step re-grades both the
  detents and the pulses together.
- Turning it off restores the previous continuous behaviour.

### Notes

- The engage/release animation still eases continuously towards the snapped
  target, so the run-up buzz added in 2.5.2 is unchanged.
- Detents are a zoom-ring feel, not a precision mode: 46 stops over 1×–80× means
  roughly one stop per 10% - raise the step if you want a coarser wheel.

## [2.5.2] — 2026-10-30

### Added

- **Haptics now fire during the zoom animation too**, not only while dragging.
  The render hook tracks the animated FOV and fires the same ratchet: one pulse
  per step of relative magnification change, so pressing zoom gives a burst
  that "runs up" as the camera zooms in, and releasing gives the matching
  run-down. Same feel settings as the drag path (one shared pulse builder).

### Notes

- Both paths share `hapticStepPercent`, so they can't drift apart; raising the
  step thins out the animation ticks as well as the drag ticks.
- Render-thread cost is one log + compare per frame, and a pulse only when a
  step is crossed (the 15 ms / 25 ms flood guard still applies).

## [2.5.1] — 2026-10-30

### Added

- **One "Vibration Feel" selector** replaces the separate duration and effect
  controls:
  - `Light` / `Medium` / `Heavy` — our own effect, 10 / 25 / 55 ms, amplitude applies;
  - `Tick` / `Click` / `Thud` / `Pop` / `Heavy Click` — the system's own preset
    waveforms (`VibrationEffect.createPredefined`), which ignore duration and
    amplitude.
  Keeping both families in a single radio is what makes them mutually exclusive:
  the launcher only renders `depends_on` children under a boolean toggle, and it
  appends those children to the end of the list regardless of where the parent
  sits.
- Amplitude slider sits directly under the selector and is labelled as applying
  to Light / Medium / Heavy only.

### Changed

- **Strength is a 3-position switch, not a millisecond slider.** Measured on the
  test device: the ROM rewrites any requested duration into one of three
  pre-baked segments (`<=12 ms` → 30 ms segment, `13-49 ms` → 45 ms, `>=50 ms` →
  a different 45 ms one), so the old slider was offering precision that never
  reached the motor. See `docs/18` for the dump-backed evidence.
- Defaults: preset `Tick`; custom strength `Medium` (25 ms); amplitude 110.
- Removed the temporary diagnostics (duration sweep, waveform mode, sweep log
  file) now that the mapping is known.

### Notes

- **Tested on OnePlus ACE 5 Pro, Android 16 (ColorOS HAL).** The preset
  waveforms are what that ROM maps `createPredefined()` to; other devices or
  ROMs may ignore them entirely, and rotor (ERM) motors will not feel like a
  linear motor regardless of the setting.
- The preset waveforms cannot be scaled: `createPredefined()` takes no amplitude
  and the OEM segment's strength is fixed. Use Light / Medium / Heavy when
  amplitude matters.
- Renders/geometry of the zoom itself are unchanged from 2.5.0; signatures still
  verify on 26.40.5 / 26.44.3 / 26.45.1 / 26.50 / 26.51.1 / 26.52 / 26.60.

## [2.5.0] — 2026-10-29

### Added

- **Minecraft 26.60 support** (game build `1.26.60.04`, library
  `342,231,392` bytes, sha256 `4e7f97ec…e3a7c4`). 26.52 was verified in the
  same pass, so both are now covered by evidence rather than by the glob only.
- **Zoom sound.** Plays `resources/spyglass_zoom_in.wav` (mono, 44.1 kHz,
  16-bit, 629 ms) when the zoom engages, through `android.media.SoundPool`.
  Toggle `zoomSound`, volume `zoomSoundVolume`.
- **Slide haptics.** Pulses the vibrator while the level is being dragged, via
  `Vibrator` + `VibrationEffect.createOneShot(duration, amplitude)` on API 26+,
  with a legacy `vibrate(long)` fallback.
- New source module `src/Feedback.hpp` / `src/Feedback.cpp`: pure JNI, **no new
  shared-library dependency** - the artefact still links only the original five
  `NEEDED` entries and exports only `PLGetModRegistration`.
- The `.levipack` ships the audio file, and packaging fails loudly if it is
  missing instead of producing a silent build.

### Changed

- **One 8-way "Vibration Feel" selector** replaces the separate duration and
  effect controls: `Light/Medium/Heavy` (custom, 10/25/55 ms, amplitude applies)
  and `Tick/Click/Thud/Pop/Heavy Click` (OEM presets, duration and amplitude
  ignored). Keeping both families in one radio is what makes them mutually
  exclusive - the launcher's `depends_on` only renders children under a boolean
  toggle, and appends them at the end of the list regardless. Measurement on the
  test device showed the OEM HAL collapses any duration into one of three
  pre-baked segments (<=12 ms / 13-49 ms / >=50 ms), so a duration slider was
  pretending to be continuous. `Tick` is the default; `Duration` remains as the
  first option for anyone who wants the old behaviour. Predefined effects ignore
  duration and amplitude by design.
- Haptics are **driven by magnification change, not by a timer.** The mod
  accumulates the *relative* zoom change `|ln(level_after / level_before)|` and
  fires one pulse per `hapticStepPercent` step (default `10` ≈ one pulse per
  1.1×). Because the step is relative, the same finger travel that is "one
  detent" at 2× crosses several near 40× — the ticks get denser as you zoom in,
  like the detents of a real zoom ring. At the 1× / 80× clamp the level stops
  changing and the ratchet stops with it.
- Default pulse length **25 ms** (medium bucket), amplitude **110**.
- **Hardware note (user's phone, 2026-10-29):** X-axis linear motor *with*
  amplitude control. The amplitude slider does work, but the perceived change is
  subtle; duration is what dominates - 12 ms reads light, 13 ms is noticeably
  stronger, and past that differences flatten out. 12 ms is kept as the default
  because the user prefers the lighter tick; both knobs are exposed.

### Fixed

- **Config changes were not applied and were lost on restart** in the builds
  between 00:47 and 01:12: refactoring the menu registration dropped the
  `onToggle` / `onConfigChanged` / `onKeybind` callbacks, so nothing reached the
  mod and nothing was saved. Restored.

- No haptic buzz while pinned at the 1× / 80× limits.
- A 15 ms floor between pulses: above ~60 pulses/s the motor smears the ticks
  into one continuous buzz, which defeats the effect.
- The step accumulator is dropped after a fast flick, so a hard swipe gives one
  honest tick instead of a burst read as a single long vibration.
- Every JNI failure (Activity not up yet, no vibrator, `SecurityException`)
  degrades to a silent no-op; a `SecurityException` is cached so a failing call
  is not retried on every press. Activity discovery retries every 2 s and gives
  up after 30 attempts.

### No signature changes were required for 26.60

All four target functions kept byte-identical bodies and only relocated:

| Target | 26.51.1 | 26.52 | 26.60 |
| --- | --- | --- | --- |
| `getFov` | `0xb2a5908` | `0xb2a59e4` | `0xb7c8b9c` |
| `applyTurnDelta` | `0xaac9704` | `0xaac9774` | `0xaf5fd50` |
| `hideItemInHand` | `0xac09c2c` | `0xac09d08` | `0xb09200c` |
| hide-HUD stub | `0xac09bbc` (opt 45) | `0xac09c98` | `0xb091f9c` |

Option ids did not drift again (hide-HUD still `45`, hide-item-in-hand still
`46`) and the `−0x70` anchor relation between the two stubs still holds.

### Verified on device

- Haptics fire in game (Breeze's APK holds `android.permission.VIBRATE`).

### Known limitations

- The zoom sound is a fixed sample: first press after launch can be silent
  because `SoundPool.load` is asynchronous.
- Amplitude steps (1–255) only resolve on devices with amplitude-capable
  haptics; on this device the slider barely changes anything — use duration.
- The NetEase build (`lib/netease-x19/`) is **not** supported: `applyTurnDelta`
  is `MISSING` there and both hide-HUD candidates fail the anchor check.
- `26.6*` declares the whole 26.6x line, but only 26.60 has been verified.

---

## [2.4.1] — 2026-09-19

### Changed

- `kGetFovPattern`: the first 6 instructions (24 bytes) are now wildcarded.
  Other mods (e.g. BedrockTools' own zoom) inline-hook `getFov` and overwrite
  its prologue; a pattern pinned to the original bytes then scans as `MISSING`
  and this mod silently loses zoom plus the cinematic bars.
- `getFov` hook is installed with `HookPriority::Highest`, so the chain head is
  our value rather than another mod's.
- `manifest.minecraft_versions` rewritten to the agreed layout (per-patch
  `26.50.*` and whole-line `26.5*`, each with the `1.`-prefixed variant).

> The record above is what this workspace still documents. Releases before
> 2.4.1 are not reconstructible here — no packages or notes survived — so they
> are deliberately not listed rather than guessed.

---

## Supported game builds

| Game build | Status | Notes |
| --- | --- | --- |
| 26.60 (`1.26.60.04`) | verified, Safe | added in this release |
| 26.52 (`1.26.52.03`) | verified, Safe | verified in this release |
| 26.51.1 (`1.26.51.01`) | verified, Safe | |
| 26.50 (`1.26.50.04`) | verified, Safe | |
| 26.45.1 | verified, Safe | |
| 26.44.3 | verified, Safe | |
| 26.40.5 | verified, Safe | |
| 26.61+ | declared, **unverified** | covered by the `26.6*` glob only |
| NetEase builds | **not supported** | different library layout |

"Safe" means every required signature matched exactly once and the hide-HUD
candidate passed its structural anchor check. It proves the hooks land on the
right functions; it does **not** prove the feature behaves correctly on screen —
that still needs a device run.

---

## Artifacts

| Version | File | Size | SHA-256 |
| --- | --- | --- | --- |
| 2.5.7 (current) | `产出/BetterZoom_v2.5.7.levipack` | `88b1741c81fedb888ac95f77935bb2c859052805287d008ce7e0299470c5ad71` |
| 2.5.6 | `产出/BetterZoom_v2.5.6.levipack` | `00889168982f83606c5c4b49b5596c31d70ab0aab220339af1f4dabe7f53969b` |
| 2.5.5 | `产出/BetterZoom_v2.5.5.levipack` | `0f7f6f28a104243929133d7243ca4ea8ef50ed3ab2acf1cdd66d1b273143f1fe` |
| 2.5.4 | `产出/BetterZoom_v2.5.4.levipack` | `d4c4d9b826d50391612a410fc27fe410b66e66cc8a14fec2c7708e56ec68fbe0` |
| 2.5.3 | `产出/BetterZoom_v2.5.3.levipack` | `80f1cc2da4be00c3c43adf36debadaaa7146042b3743d5a33a9066b184f251f6` |
| 2.5.2 | `产出/BetterZoom_v2.5.2.levipack` | `08f48c79894cf8ec3a56b7f43e28bb6867546274d54516098800865ee4243ef9` |
| 2.5.1 | `产出/BetterZoom_v2.5.1.levipack` | 280,790 B | `c776866994c5c341b76dc79bf58b0b6721371b2d778f0b3f02c10d0ac2f5f6b7` |
| 2.5.0 | `产出/BetterZoom_v2.5.0.levipack` | 280,527 B | `d4c5a364335d7e38de6b86046b8095473f614b83583946683f6d0e98ce28b39c` |
| 2.5.0 (26.60 only, superseded) | `产出/其他项目/BetterZoom_v2.5.0_26.60-only_superseded.levipack` | 251,865 B | `15e722187802fe681520bc50ad8a0ae80bc3155ec379bf07131f398257740ece` |
| 2.4.1 | `产出/其他项目/BetterZoom_v2.4.1.levipack` | 251,823 B | `e79c1b7106e08b3ca000e9292c2e59cff1e920d6866bb3a0991086d33d720d6a` |

Install by deleting the previously imported BetterZoom in the launcher first,
then importing the newest package from `产出/`.
