# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 Jeno081209

#!/usr/bin/env python3
"""Offline checks for the 2.6.0 magnification math.

Replicates the shipped formulas (clampZoomFov / setZoomLevel / snapLevel /
extended look-sensitivity blend) and asserts the properties the release claims:
80x stays byte-for-byte the old ceiling, 10000x is reachable and never divides
by an exactly-zero FOV, and the sensitivity blend is continuous at 80x.
"""
import math

NORMAL_MAX = 80.0
EXT_MAX = 10000.0
MIN_FOV = 0.0005


def clamp_fov(fov, base, extended):
    lower = max(MIN_FOV, base / (EXT_MAX if extended else NORMAL_MAX))
    upper = max(1.0, base)
    return max(lower, min(upper, fov))


def level_of(fov, base, extended):
    c = clamp_fov(fov, base, extended)
    return max(1.0, min(base / c, EXT_MAX if extended else NORMAL_MAX))


def multiplier(zoom_ratio, strength, extended):
    m = 1.0 - (1.0 - zoom_ratio) * strength
    m = max(0.01, min(1.0, m))
    r80 = 1.0 / NORMAL_MAX
    if extended and zoom_ratio < r80:
        t = min(1.0, max(0.0, math.log(r80 / zoom_ratio) / math.log(2.0)))
        m = m * (1.0 - t) + zoom_ratio * t
    return m


def main() -> int:
    fails = []
    base = 70.0

    # 1) normal mode still stops at 80x
    for fov in (1.0, 0.5, 0.1, 0.01, 0.0):
        lv = level_of(fov, base, extended=False)
        if lv > NORMAL_MAX + 1e-4:
            fails.append(f"normal mode exceeded 80x: fov={fov} -> {lv}")
    if abs(level_of(base / 80.0, base, False) - 80.0) > 1e-3:
        fails.append("80x round-trip failed")

    # 2) extended mode reaches 10000x and never yields fov 0
    lv = level_of(base / EXT_MAX, base, extended=True)
    if abs(lv - EXT_MAX) > 1.0:
        fails.append(f"10000x round-trip failed: {lv}")
    if clamp_fov(0.0, base, True) <= 0.0:
        fails.append("extended floor produced fov 0 (division by tan(0))")
    if clamp_fov(0.0, base, True) != max(MIN_FOV, base / EXT_MAX):
        fails.append("extended floor is not base/10000")

    # 3) every integer stop of the extended ladder is monotonic and in range
    prev = 0.0
    for lvl in (1, 2, 5, 10, 80, 81, 100, 500, 1000, 5000, 10000):
        f = clamp_fov(base / lvl, base, True)
        back = level_of(f, base, True)
        if abs(back - lvl) > max(0.5, lvl * 1e-4):
            fails.append(f"ladder {lvl}x does not round-trip ({back})")
        if f >= prev and prev != 0.0:
            fails.append(f"fov not decreasing at {lvl}x")
        prev = f

    # 4) sensitivity: continuous at 80x, strictly smaller beyond it, and the
    #    normal-mode curve is untouched
    m80 = multiplier(1 / 80.0, 0.75, True)
    m81 = multiplier(1 / 81.0, 0.75, True)
    if abs(m80 - (1 - (1 - 1 / 80.0) * 0.75)) > 1e-6:
        fails.append("extended mode changed the 80x sensitivity")
    if m81 > m80:
        fails.append("sensitivity rose past 80x")
    # 81x intentionally stays close to the shipped 80x feel; the blend only
    # reaches the magnification itself one octave up (160x).
    if m81 > m80:
        fails.append(f"sensitivity rose at 81x: {m81} > {m80}")
    if abs(multiplier(1 / 160.0, 0.75, True) - 1 / 160.0) > 1e-9:
        fails.append("160x anchor is not the angular-constant value")
    if abs(multiplier(0.5, 0.75, True) - multiplier(0.5, 0.75, False)) > 1e-9:
        fails.append("extended blend leaked into the normal range")
    if not (m80 > m81 > multiplier(1 / 160.0, 0.75, True) >= 1 / 160.0 - 1e-9):
        fails.append("sensitivity blend is not monotone to the 160x anchor")

    for f in fails:
        print("FAIL", f)
    print("sensitivity: 80x=%.6f 81x=%.6f 160x=%.6f 1000x=%.6f 10000x=%.6f" % (
        m80, m81, multiplier(1 / 160.0, 0.75, True),
        multiplier(1 / 1000.0, 0.75, True),
        multiplier(1 / 10000.0, 0.75, True)))
    print("fov floor @70deg: normal=%.4f deg (80x), extended=%.5f deg (10000x)" % (
        clamp_fov(0.0, base, False), clamp_fov(0.0, base, True)))
    print("result:", "PASS" if not fails else f"{len(fails)} FAILED")
    return 0 if not fails else 1


if __name__ == "__main__":
    raise SystemExit(main())
