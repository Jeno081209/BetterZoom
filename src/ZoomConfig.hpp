// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Jeno081209

#pragma once

/**
 * @file ZoomConfig.hpp
 * @brief Zoom settings + JSON persistence.
 */

#include <cstdint>
#include <string>

namespace betterzoom {

// Trivially-copyable snapshot consumed by the render-thread hooks.
// (No std::string inside so it can live in a std::atomic.)
struct ZoomSettings {
    bool useScroll = true;
    float sensitivity = 10.0f;      // FOV delta per 50 px of slide
    bool disableAnim = false;
    float animSpeed = 0.30f;        // exponential ease-out speed
    bool saveZoomLevel = true;
    bool alwaysAnimate = false;
    bool hideHand = true;
    bool lowSensitivity = true;
    float lowSensitivityStrength = 0.75f;
    bool cinematicMode = true;
    bool smoothing = true;
    float smoothness = 7.0f;
    bool cinematicBars = false;
    float cinematicBarHeight = 0.20f;
    uint32_t cinematicBarColor = 0xFF000000u; // AARRGGBB
    bool showZoomLevel = true;
    bool hideHud = false;           // hide the game HUD (hotbar, crosshair) while zoomed
    float defaultZoomLevel = 5.0f;  // zoom magnification when activating (1x-80x)

    // ---- extended range (manual unlock) ----
    // The normal ladder stops at 80x. Turning this on raises the cap to 10000x
    // and switches the drag to a multiplicative (log-space) curve: the whole
    // extended range spans only baseFov/10000 degrees, so the old additive FOV
    // step would jump from 80x to the cap within a couple of touch events.
    bool extendedZoom = false;
    // Activation level used while extendedZoom is on and the level is not being
    // remembered ("Save Zoom Level" off / scroll off). 80..10000.
    float extendedZoomLevel = 500.0f;

    // ---- feedback (sound on zoom-in, haptics while sliding) ----
    bool soundOn = true;            // play spyglass_zoom_in.wav when zoom starts
    float soundVolume = 0.80f;      // 0..1
    bool slideHaptics = true;       // vibrate while sliding the button
    // Snap the magnification onto a detent ladder derived from hapticStepPercent
    // (10% -> 1.10x, 1.21x, 1.33x ... 80x). One detent change = one haptic pulse,
    // so the ticks and the on-screen number always agree.
    // OFF by default (2026-10-30): the detents read as sticky on the test device.
    bool snapZoom = false;
    // How hard the detents pull, 0..100. 100 = park exactly on the stop (the
    // 2.5.3 feel), 0 = no snapping at all; in between the level is pulled
    // towards the stop instead of jumping onto it.
    int snapStrength = 45;
    // One pulse per this much RELATIVE magnification change (10 = every 1.1x).
    // Relative steps make the ticks denser the further you zoom in - the same
    // finger travel that is "one detent" at 2x is several near 40x, which is
    // how a real zoom ring feels.
    float hapticStepPercent = 10.0f; // 1..50 (%)
    // Pulse length. On the user's phone the OEM HAL buckets this into pre-baked
    // segments (measured, see docs/18): <=12 ms -> a 30 ms segment,
    // 13..49 ms -> a 45 ms segment, >=50 ms -> a different 45 ms segment.
    // Anything inside a bucket feels identical, so 16 ms is the sane default
    // (middle bucket, away from the boundary).
    int hapticDurationMs = 16;      // pulse length, 1..500 ms
    // 0 = use the duration above; 1..5 = play one of the OEM's predefined
    // effects instead (Tick / Click / Thud / Pop / HeavyClick). Those ignore
    // duration and amplitude - they are the waveforms the system itself uses.
    // 0..2 = our own effect (light/medium/heavy -> 10/25/55 ms, amplitude
    // applies); 3..7 = OEM preset (Tick/Click/Thud/Pop/HeavyClick, which ignore
    // duration and amplitude). One radio keeps the two families mutually
    // exclusive - the launcher's depends_on can only host children under a
    // boolean toggle, so a second control could never hide the other one.
    int hapticEffect = 3;   // default: Tick
    int hapticAmplitude = 110;      // 1..255 (VibrationEffect amplitude)
};

// Full config (strings + non-atomic members live on the UI thread).
struct ZoomConfig {
    // mode: 0 = Hold (按住), 1 = Toggle (点击切换)
    int zoomMode = 0;
    ZoomSettings s;
    bool showZoomButton = true;
    int buttonBgSize = 200;        // px (background layer)
    int buttonIconSize = 150;      // px (icon layer)
    int buttonX = 850;              // 0..1000 = 0%..100% of screen width
    int buttonY = 600;              // 0..1000 = 0%..100% of screen height
    float buttonIconOpacity = 0.50f; // icon alpha (0..1.0, independent)
    float buttonBgOpacity = 0.50f;   // background alpha (0..1.0, independent)
    std::string keybind;            // int keycode as string ("" = none)
};

// JSON <-> config (nlohmann). Returns false when parsing fails.
bool zoomConfigFromJson(ZoomConfig &cfg, const std::string &jsonText);
std::string zoomConfigToJson(const ZoomConfig &cfg);

} // namespace betterzoom
