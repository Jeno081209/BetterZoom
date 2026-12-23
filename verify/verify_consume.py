# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 Jeno081209

#!/usr/bin/env python3
"""Offline replica of BetterZoom 2.6.0's button-finger isolation.

Two layers, both modelled here:

1. `ZoomMod::onTouch` (launcher callback) — must NEVER consume, because Android
   only starts a gesture for a view tree that received the DOWN; a consumed DOWN
   makes the second finger's POINTER_DOWN undeliverable (the camera dies).
2. `stripButtonFingerFromGameEvent` (game touch-struct hook) — removes the
   button finger from the pointer list AND poisons the freed slot, because the
   game's consumer may index pointer[0] without checking pointerCount.

The script runs the gesture sequences the fix is about and asserts:
  * no event is consumed at the launcher layer;
  * the button pointer never survives in the struct's live range;
  * a consumer that ignores count and reads slot[0] gets an off-screen pointer
    (never the button finger's real position);
  * the camera finger always survives.

It is a model, not the shipped binary.
"""
from __future__ import annotations

from dataclasses import dataclass, field

ACTION_DOWN, ACTION_UP, ACTION_MOVE, ACTION_CANCEL = 0, 1, 2, 3
ACTION_POINTER_DOWN, ACTION_POINTER_UP = 5, 6

BUTTON = (900.0, 850.0)
HALF = 108.0
TOGGLE_MODE = 1
FAR = -1.0e6


@dataclass
class Pointer:
    active: bool = False
    is_button: bool = False


@dataclass
class Mod:
    mode: int = 0
    pointers: dict = field(default_factory=lambda: {i: Pointer() for i in range(16)})
    strip: set = field(default_factory=set)
    zoom_on: bool = False
    consumed_any: bool = False
    pending_clear: bool = False

    def on_touch(self, action: int, pid: int, x: float, y: float) -> bool:
        # the C++ clears the deferred strip flags at the top of every event
        if self.pending_clear:
            self.pending_clear = False
            for i, q in self.pointers.items():
                if not q.active:
                    self.strip.discard(i)
        p = self.pointers[pid]
        if action in (ACTION_DOWN, ACTION_POINTER_DOWN):
            p.active, p.is_button = True, False
            if abs(x - BUTTON[0]) <= HALF and abs(y - BUTTON[1]) <= HALF:
                p.is_button = True
                self.strip.add(pid)
                if self.mode == 0:
                    self.zoom_on = True
            return False                     # never consume
        if action in (ACTION_UP, ACTION_POINTER_UP, ACTION_CANCEL):
            if not p.active:
                return False
            p.active = False
            if p.is_button:
                self.zoom_on = False if self.mode == 0 else not self.zoom_on
                p.is_button = False
                # strip flag survives its own UP event
                self.pending_clear = True
            return False                     # never consume
        return False

    # stripButtonFingerFromGameEvent: returns the struct the game will read
    def struct(self, live):
        live = list(live)
        slots = [{"id": i, "x": BUTTON[0], "y": BUTTON[1]} if i in self.strip
                 else {"id": i, "x": 400.0, "y": 1200.0} for i in live]
        kept = []
        for s in slots:
            if s["id"] in self.strip:
                continue
            kept.append(s)
        # the tail slot is poisoned in the C++ (position only, id preserved)
        if len(kept) < len(slots):
            tail = dict(slots[-1])
            tail.update({"x": FAR, "y": FAR, "poisoned": True})
            slots = kept + [tail]
        else:
            slots = kept
        return {"count": len(kept), "slots": slots}


def run(name, mod: Mod, events, expect_camera=None):
    problems = []
    seen = []
    for action, pid, x, y in events:
        # state as the event arrives (the lifted pointer is still down)
        live = sorted(i for i, q in mod.pointers.items() if q.active)
        if action in (ACTION_DOWN, ACTION_POINTER_DOWN):
            live = sorted(set(live) | {pid})
        consumed = mod.on_touch(action, pid, x, y)
        if consumed:
            mod.consumed_any = True
            problems.append(f"event {action} consumed at launcher")
        # the game hook runs after the launcher callback of the same event, so
        # it sees the strip set as it is now (the UP case keeps its flag)
        st = mod.struct(live)
        seen.append((action, [s["id"] for s in st["slots"]], st["count"]))
        # invariant 1: the button pointer is not in the live range
        for s in st["slots"][: st["count"]]:
            if s["id"] in mod.strip:
                problems.append(f"button pointer {s['id']} survived (count range)")
        # invariant 2: a count-ignoring read of slot 0 is never the button
        if st["slots"]:
            s0 = st["slots"][0]
            if s0["id"] in mod.strip and (s0["x"], s0["y"]) != (FAR, FAR):
                problems.append("slot0 still holds the button position")
        # invariant 3: the camera finger survives (while it is still down)
        if expect_camera is not None and expect_camera in live:
            ids = [s["id"] for s in st["slots"][: st["count"]]]
            if expect_camera not in ids:
                problems.append(f"camera pointer {expect_camera} lost: {ids}")
    return name, problems, seen


def main() -> int:
    btn, world = BUTTON, (400.0, 1200.0)
    cases = []

    m = Mod()
    cases.append(run("A hold: button only", m, [
        (ACTION_DOWN, 0, *btn),
        (ACTION_MOVE, 0, btn[0], btn[1] - 20),
        (ACTION_MOVE, 0, btn[0], btn[1] - 40),
        (ACTION_UP, 0, *btn),
    ], expect_camera=None))

    m = Mod()
    cases.append(run("B world finger untouched", m, [
        (ACTION_DOWN, 0, *world),
        (ACTION_MOVE, 0, world[0] + 10, world[1]),
        (ACTION_UP, 0, *world),
    ], expect_camera=0))

    m = Mod()
    cases.append(run("C button first, then look", m, [
        (ACTION_DOWN, 0, *btn),
        (ACTION_POINTER_DOWN, 1, *world),
        (ACTION_MOVE, 1, world[0] + 30, world[1]),
        (ACTION_MOVE, 0, btn[0], btn[1] - 10),
        (ACTION_POINTER_UP, 1, *world),
        (ACTION_UP, 0, *btn),
    ], expect_camera=1))

    m = Mod()
    cases.append(run("D look first, then button", m, [
        (ACTION_DOWN, 1, *world),
        (ACTION_POINTER_DOWN, 0, *btn),
        (ACTION_MOVE, 1, world[0] + 30, world[1]),
        (ACTION_MOVE, 0, btn[0], btn[1] - 10),
        (ACTION_POINTER_UP, 0, *btn),
        (ACTION_UP, 1, *world),
    ], expect_camera=1))

    m = Mod(mode=TOGGLE_MODE)
    name, problems, seen = run("E toggle tap", m, [
        (ACTION_DOWN, 0, *btn),
        (ACTION_UP, 0, *btn),
    ])
    if not m.zoom_on:
        problems.append("tap did not toggle")
    cases.append((name, problems, seen))

    print(f"{'case':30s} {'ok':3s} what the game struct sees (action:[ids] count)")
    bad = 0
    for name, problems, seen in cases:
        bad += 1 if problems else 0
        desc = ", ".join(f"{a}:[{ids}]/{c}" for a, ids, c in seen)
        print(f"{name:30s} {'OK' if not problems else 'FAIL':3s} {desc}")
        for p in problems:
            print("     -", p)
    print("\nresult:", "PASS" if bad == 0 else f"{bad} FAILED")
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
