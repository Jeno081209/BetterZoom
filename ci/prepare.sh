#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
[ -n "$NDK" ] && [ -d "$NDK" ] || { echo "error: ANDROID_NDK_HOME not set" >&2; exit 1; }
TOOLCHAIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64"
SYSROOT="$TOOLCHAIN/sysroot"
COMPAT="$ROOT/.ci-ndk-sysroot"
rm -rf "$COMPAT"; mkdir -p "$COMPAT"
ln -s "$SYSROOT/usr" "$COMPAT/usr"
RT="$(find "$NDK" -type f -path '*aarch64*' -name 'libclang_rt.builtins*.a' | head -1 || true)"
UNW="$(find "$NDK" -type f -path '*aarch64*' -name 'libunwind.a' | head -1 || true)"
[ -n "$RT" ] && [ -n "$UNW" ] || { echo "error: NDK aarch64 libs not found" >&2; exit 1; }
ln -s "$RT" "$COMPAT/libclang_rt.builtins-aarch64-android.a"
ln -s "$UNW" "$COMPAT/libunwind.a"
cat > "$ROOT/ci/ndk-env.sh" <<ENV
export CC="$TOOLCHAIN/bin/clang"
export CXX="$TOOLCHAIN/bin/clang++"
export STRIP="$TOOLCHAIN/bin/llvm-strip"
export NDK_SYSROOT="$COMPAT"
export ANDROID_API=26
ENV
