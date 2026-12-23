// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Jeno081209

#pragma once

/**
 * @file Feedback.hpp
 * @brief Haptics + sound feedback for the zoom gesture (JNI, no extra .so).
 *
 * Everything here goes through the launcher's JavaVM:
 *   - sound: android.media.SoundPool (loads <resources>/spyglass_zoom_in.wav)
 *   - haptics: android.os.Vibrator (+ VibrationEffect on API 26+)
 *
 * Both are optional at runtime: a build without the WAV, a device without a
 * vibrator, or a SecurityException must degrade to "silently do nothing" and
 * never take the game down. All entry points are safe from any thread.
 */

#include <jni.h>

#include <string>

namespace betterzoom::feedback {

struct Status {
    bool sound = false;   // SoundPool ready and the WAV loaded
    bool haptics = false; // Vibrator acquired and usable on this device
};

// Remembers the JVM and the mod's resource dir. Cheap, does not touch JNI.
void init(JavaVM *vm, const std::string &resourceDir);

// Releases the JVM-side objects. Called from disable()/unload().
void shutdown();

// Force the lazy JNI setup now (returns what is available). Called once at
// enable() time for the log line, and lazily again by the play/tick paths
// because the Activity may not exist yet when the mod is enabled.
Status prepare();

// Plays spyglass_zoom_in.wav. `volume` is clamped to 0..1.
void playZoomInSound(float volume);

// One haptic pulse. The caller decides WHEN a pulse is due (the mod fires one
// per step of relative magnification change, so density tracks the zoom
// level); this only guards against a stuck frame flooding the motor with more
// than ~60 pulses/second.
struct HapticPulse {
    int durationMs = 16;      // used when predefined < 0
    int amplitude = 110;      // used when predefined < 0
    // >= 0: play VibrationEffect.createPredefined(predefined) instead of a
    // duration-based effect. Those are the OEM's own tuned waveforms
    // (CLICK=0, TICK=2, THUD=3, POP=4, HEAVY_CLICK=5) and ignore duration and
    // amplitude - the point is the quality of the built-in segment.
    int predefined = -1;
};
void tickSlideHaptics(const HapticPulse &pulse);

} // namespace betterzoom::feedback

