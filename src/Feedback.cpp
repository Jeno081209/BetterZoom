// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Jeno081209

#include "Feedback.hpp"

#include <atomic>
#include <chrono>
#include <mutex>

namespace betterzoom::feedback {
namespace {

long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
        .count();
}

// ===========================================================================
// Haptics + sound, both through JNI on the game's own Activity.
// ===========================================================================
JavaVM *g_vm = nullptr;
std::string g_resDir;
std::mutex g_mu;

jobject g_soundPool = nullptr;
jint g_soundId = 0;
jmethodID g_spPlay = nullptr;

jobject g_vibrator = nullptr;
jmethodID g_vibEffect = nullptr;  // Vibrator.vibrate(VibrationEffect)
jmethodID g_vibLegacy = nullptr;  // Vibrator.vibrate(long)
jclass g_veCls = nullptr;         // global ref: android.os.VibrationEffect
jmethodID g_createOneShot = nullptr; // VibrationEffect.createOneShot(long, int)
jmethodID g_createPredefined = nullptr; // VibrationEffect.createPredefined(int)

bool g_soundBroken = false;
bool g_vibBroken = false;
long long g_nextRetryMs = 0;

std::atomic<long long> g_lastPulseMs{0};

struct ScopedEnv {
    JNIEnv *env = nullptr;
    bool attached = false;

    ScopedEnv() {
        if (!g_vm) return;
        void *e = nullptr;
        const jint st = g_vm->GetEnv(&e, JNI_VERSION_1_6);
        if (st == JNI_OK) {
            env = static_cast<JNIEnv *>(e);
            return;
        }
        if (st == JNI_EDETACHED) {
            JNIEnv *ne = nullptr;
            if (g_vm->AttachCurrentThread(&ne, nullptr) == JNI_OK) {
                env = ne;
                attached = true;
            }
        }
    }
    ~ScopedEnv() {
        if (attached && g_vm) g_vm->DetachCurrentThread();
    }
    ScopedEnv(const ScopedEnv &) = delete;
    ScopedEnv &operator=(const ScopedEnv &) = delete;

    bool ok() const { return env != nullptr; }
};

// Same reflection the rest of the mod uses (ActivityThread.mActivities), so we
// piggy-back on the game's own Activity/Context instead of needing one passed
// in through the preloader SDK.
jobject findActivity(JNIEnv *env) {
    jobject global = nullptr;
    jclass atCls = env->FindClass("android/app/ActivityThread");
    if (!atCls) return nullptr;
    jmethodID currentThread = env->GetStaticMethodID(
        atCls, "currentActivityThread", "()Landroid/app/ActivityThread;");
    if (!currentThread) return nullptr;
    jobject at = env->CallStaticObjectMethod(atCls, currentThread);
    if (!at) return nullptr;
    jfieldID mActivities =
        env->GetFieldID(atCls, "mActivities", "Landroid/util/ArrayMap;");
    if (!mActivities) return nullptr;
    jobject map = env->GetObjectField(at, mActivities);
    if (!map) return nullptr;
    jclass mapCls = env->GetObjectClass(map);
    jmethodID size = env->GetMethodID(mapCls, "size", "()I");
    jmethodID valueAt =
        env->GetMethodID(mapCls, "valueAt", "(I)Ljava/lang/Object;");
    if (size && valueAt) {
        const jint n = env->CallIntMethod(map, size);
        for (jint i = n - 1; i >= 0 && !global; --i) {
            jobject record = env->CallObjectMethod(map, valueAt, i);
            if (!record) continue;
            jclass recCls = env->GetObjectClass(record);
            jfieldID actF =
                env->GetFieldID(recCls, "activity", "Landroid/app/Activity;");
            if (actF) {
                jobject act = env->GetObjectField(record, actF);
                if (act) global = env->NewGlobalRef(act);
            }
        }
    }
    return global;
}

// Builds the SoundPool + Vibrator. Must be called with g_mu held.
// Wrapped in a local frame: this runs on an attached native thread (no Java
// frame to drop local refs when we return), and the retry path can be hit
// repeatedly while the Activity is still coming up.
void buildLocked(JNIEnv *env) {
    static int attempts = 0;
    if (env->PushLocalFrame(16) != 0) return;

    jobject activity = findActivity(env);
    if (!activity) {
        // The Activity usually appears a moment after enable(); retry shortly.
        g_nextRetryMs = nowMs() + 2000;
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
        // Give up eventually instead of poking JNI forever (e.g. a launcher
        // build that keeps the Activity in another process).
        if (++attempts >= 30) {
            g_soundBroken = true;
            g_vibBroken = true;
        }
        return;
    }
    attempts = 0;

    jclass actCls = env->GetObjectClass(activity);
    jmethodID getService = env->GetMethodID(
        actCls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
    if (!getService) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
        return;
    }

    // ---- sound: SoundPool(2, STREAM_MUSIC=3, 0) ----
    if (!g_soundPool && !g_soundBroken && !g_resDir.empty()) {
        jclass spCls = env->FindClass("android/media/SoundPool");
        if (spCls) {
            jmethodID ctor = env->GetMethodID(spCls, "<init>", "(III)V");
            jmethodID load =
                env->GetMethodID(spCls, "load", "(Ljava/lang/String;I)I");
            jmethodID play = env->GetMethodID(spCls, "play", "(IFFIIF)I");
            if (ctor && load && play) {
                jobject pool =
                    env->NewObject(spCls, ctor, (jint)2, (jint)3, (jint)0);
                if (pool) {
                    const std::string path = g_resDir + "/spyglass_zoom_in.wav";
                    jstring jpath = env->NewStringUTF(path.c_str());
                    jint id = 0;
                    if (jpath) {
                        id = env->CallIntMethod(pool, load, jpath, (jint)1);
                        env->DeleteLocalRef(jpath);
                    }
                    if (env->ExceptionCheck()) {
                        env->ExceptionClear();
                        id = 0;
                    }
                    if (id > 0) {
                        g_soundPool = env->NewGlobalRef(pool);
                        g_spPlay = play;
                        g_soundId = id;
                    }
                    env->DeleteLocalRef(pool);
                }
            }
        }
        if (!g_soundPool) g_soundBroken = true;
    }

    // ---- haptics ----
    if (!g_vibrator && !g_vibBroken) {
        jstring svc = env->NewStringUTF("vibrator");
        jobject vib =
            svc ? env->CallObjectMethod(activity, getService, svc) : nullptr;
        if (svc) env->DeleteLocalRef(svc);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            vib = nullptr;
        }
        if (vib) {
            jclass vibCls = env->GetObjectClass(vib);
            jmethodID hasVib = env->GetMethodID(vibCls, "hasVibrator", "()Z");
            const bool has =
                hasVib ? env->CallBooleanMethod(vib, hasVib) : false;
            if (env->ExceptionCheck()) env->ExceptionClear();
            if (!has) {
                g_vibBroken = true;
            } else {
                jmethodID legacy = env->GetMethodID(vibCls, "vibrate", "(J)V");
                jmethodID effect = env->GetMethodID(
                    vibCls, "vibrate", "(Landroid/os/VibrationEffect;)V");
                jclass veCls = env->FindClass("android/os/VibrationEffect");
                jmethodID oneShot = nullptr;
                if (veCls) {
                    oneShot = env->GetStaticMethodID(
                        veCls, "createOneShot",
                        "(JI)Landroid/os/VibrationEffect;");
                    g_createPredefined = env->GetStaticMethodID(
                        veCls, "createPredefined", "(I)Landroid/os/VibrationEffect;");
                }
                // Prefer VibrationEffect (amplitude control); fall back to the
                // legacy long-only call on ancient builds.
                if (effect && oneShot) {
                    g_vibrator = env->NewGlobalRef(vib);
                    g_vibEffect = effect;
                    g_createOneShot = oneShot;
                    if (veCls)
                        g_veCls = static_cast<jclass>(env->NewGlobalRef(veCls));
                } else if (legacy) {
                    g_vibrator = env->NewGlobalRef(vib);
                    g_vibLegacy = legacy;
                } else {
                    g_vibBroken = true;
                }
            }
            env->DeleteLocalRef(vib);
        } else {
            g_vibBroken = true;
        }
    }

    env->DeleteGlobalRef(activity);
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->PopLocalFrame(nullptr);
}

} // namespace

void init(JavaVM *vm, const std::string &resourceDir) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_vm = vm;
    g_resDir = resourceDir;
    g_nextRetryMs = 0;
}

void shutdown() {
    std::lock_guard<std::mutex> lock(g_mu);
    ScopedEnv e;
    if (e.ok()) {
        if (g_soundPool) {
            jclass spCls = e.env->FindClass("android/media/SoundPool");
            if (spCls) {
                jmethodID release = e.env->GetMethodID(spCls, "release", "()V");
                if (release) e.env->CallVoidMethod(g_soundPool, release);
            }
            e.env->DeleteGlobalRef(g_soundPool);
            if (e.env->ExceptionCheck()) e.env->ExceptionClear();
        }
        if (g_vibrator) {
            if (g_vibLegacy)
                e.env->CallVoidMethod(g_vibrator, g_vibLegacy, (jlong)0);
            e.env->DeleteGlobalRef(g_vibrator);
            if (e.env->ExceptionCheck()) e.env->ExceptionClear();
        }
        if (g_veCls) e.env->DeleteGlobalRef(g_veCls);
    }
    g_soundPool = nullptr;
    g_soundId = 0;
    g_spPlay = nullptr;
    g_vibrator = nullptr;
    g_vibEffect = nullptr;
    g_vibLegacy = nullptr;
    g_veCls = nullptr;
    g_createOneShot = nullptr;
    g_createPredefined = nullptr;
    // Keep the "broken" flags: they describe this device/build, not this run.
}

Status prepare() {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_vm) return Status{};
    const bool needSound = !g_soundPool && !g_soundBroken;
    const bool needVib = !g_vibrator && !g_vibBroken;
    if ((needSound || needVib) && nowMs() >= g_nextRetryMs) {
        ScopedEnv e;
        if (e.ok()) {
            buildLocked(e.env);
            if (e.env->ExceptionCheck()) e.env->ExceptionClear();
        }
    }
    return Status{.sound = g_soundPool != nullptr,
                  .haptics = g_vibrator != nullptr};
}

void playZoomInSound(float volume) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_vm || g_soundBroken) return;
    if (!g_soundPool) {
        if (nowMs() < g_nextRetryMs) return;
        ScopedEnv e;
        if (!e.ok()) return;
        buildLocked(e.env);
        if (!g_soundPool) return;
    }
    ScopedEnv e;
    if (!e.ok()) return;
    float v = volume;
    if (!(v > 0.0f)) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    e.env->CallIntMethod(g_soundPool, g_spPlay, g_soundId, v, v, (jint)1,
                         (jint)0, 1.0f);
    if (e.env->ExceptionCheck()) {
        e.env->ExceptionClear();
        g_soundBroken = true; // never retry a failing call every press
    }
}

void tickSlideHaptics(const HapticPulse &pulse) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_vm || g_vibBroken) return;

    // Density is decided by the caller (one pulse per magnification step), so
    // this is only a flood guard: past ~60 pulses/s the motor smears a set of
    // crisp ticks into one continuous buzz, the opposite of a ratchet feel.
    // Predefined effects are 20-45 ms long waveforms; firing before they
    // finish makes the HAL supersede them and the tick gets clipped, which is
    // exactly the "weak, uneven" feel we are trying to avoid here.
    const long long kMinGapMs = pulse.predefined >= 0 ? 25 : 15;
    int duration = pulse.durationMs;
    if (duration < 1) duration = 1;
    if (duration > 500) duration = 500;
    int amp = pulse.amplitude;
    if (amp < 1) amp = 1;
    if (amp > 255) amp = 255;

    const long long t = nowMs();
    if (t - g_lastPulseMs.load(std::memory_order_relaxed) < kMinGapMs) return;

    if (!g_vibrator) {
        if (t < g_nextRetryMs) return;
        ScopedEnv e;
        if (!e.ok()) return;
        buildLocked(e.env);
        if (!g_vibrator) return;
    }
    ScopedEnv e;
    if (!e.ok()) return;
    g_lastPulseMs.store(t, std::memory_order_relaxed);

    jobject effect = nullptr;
    if (pulse.predefined >= 0 && g_createPredefined && g_veCls) {
        effect = e.env->CallStaticObjectMethod(g_veCls, g_createPredefined,
                                               (jint)pulse.predefined);
    } else if (g_createOneShot && g_veCls) {
        effect = e.env->CallStaticObjectMethod(
            g_veCls, g_createOneShot, (jlong)duration, (jint)amp);
    }

    if (effect) {
        e.env->CallVoidMethod(g_vibrator, g_vibEffect, effect);
        e.env->DeleteLocalRef(effect);
    } else if (g_vibLegacy) {
        e.env->CallVoidMethod(g_vibrator, g_vibLegacy, (jlong)duration);
    }
    if (e.env->ExceptionCheck()) {
        e.env->ExceptionClear();
        g_vibBroken = true;
    }
}

} // namespace betterzoom::feedback
