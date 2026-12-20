#!/usr/bin/env python3
# Fix: tapping an enemy / NPC / object on screen sometimes does not lock on (Z works every time).
# Run from the repo root (~/soh-931):  python3 fix_tap_lockon.py
import sys

CPP = "soh/soh/Enhancements/TouchActions/TouchActions.cpp"
JAVA = "Android/app/src/main/java/com/dishii/soh/MainActivity.java"


def patch(path, pairs):
    with open(path, encoding="utf-8") as f:
        s = f.read()
    for old, new in pairs:
        if s.count(old) != 1:
            sys.exit(f"ERROR: pattern found {s.count(old)}x (need 1) in {path}:\n{old[:120]}")
        s = s.replace(old, new)
    with open(path, "w", encoding="utf-8") as f:
        f.write(s)
    print("patched", path)


# 1) Native: a tap older than 300 ms was thrown away. On a slow frame (HD texture mod) the game thread
#    often has not reached the next player update in time, so the tap vanished.
# 2) Native: a tap only counted if it landed within the radius of ONE point (the actor's focus point,
#    roughly its head). Tapping the body or feet missed. Now several points from feet to focus are tested.
cpp_old_const = "static constexpr uint32_t LOCK_TAP_MAX_MS = 300;          // older taps are ignored"
cpp_new_const = "static constexpr uint32_t LOCK_TAP_MAX_MS = 700;          // older taps are ignored (THAI: was 300)"

cpp_old_block = """            Vec3f pos;
            f32 w;
            Actor_ProjectPos(play, &actor->focus.pos, &pos, &w);
            if (pos.z <= 0.0f) {
                continue; // behind the camera
            }
            const float ndcX = pos.x * w;
            const float ndcY = pos.y * w;
            const float screenX = (ndcX * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left edge, 1 = right edge
            const float screenY = (1.0f - ndcY) * 0.5f;                            // 0 = top, 1 = bottom
            if (screenX < -0.1f || screenX > 1.1f || screenY < -0.1f || screenY > 1.1f) {
                continue; // off screen
            }
            const float dx = (screenX - nx) * aspect;
            const float dy = screenY - ny;
            const float dist = sqrtf(dx * dx + dy * dy);
            if (dist > radius) {
                continue;
            }
"""
cpp_new_block = """            // THAI: test 4 points from the feet (world.pos) up to the focus point, so tapping the body of an
            // actor counts, not only its head. The closest point decides.
            float dist = 1000.0f;
            for (int i = 0; i < 4; i++) {
                const float t = i / 3.0f;
                Vec3f at;
                at.x = actor->world.pos.x + (actor->focus.pos.x - actor->world.pos.x) * t;
                at.y = actor->world.pos.y + (actor->focus.pos.y - actor->world.pos.y) * t;
                at.z = actor->world.pos.z + (actor->focus.pos.z - actor->world.pos.z) * t;
                Vec3f pos;
                f32 w;
                Actor_ProjectPos(play, &at, &pos, &w);
                if (pos.z <= 0.0f) {
                    continue; // behind the camera
                }
                const float screenX = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left, 1 = right
                const float screenY = (1.0f - pos.y * w) * 0.5f;                            // 0 = top, 1 = bottom
                if (screenX < -0.1f || screenX > 1.1f || screenY < -0.1f || screenY > 1.1f) {
                    continue; // off screen
                }
                const float dx = (screenX - nx) * aspect;
                const float dy = screenY - ny;
                dist = fminf(dist, sqrtf(dx * dx + dy * dy));
            }
            if (dist > radius) {
                continue;
            }
"""

patch(CPP, [(cpp_old_const, cpp_new_const), (cpp_old_block, cpp_new_block)])

# 3) Java: a tap had to be released within 250 ms. A slightly slower press was not counted as a tap.
patch(JAVA, [
    ("boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !nativeIsGamePaused();",
     "boolean isTap = !tapMoved && (now - tapDownTime) < 400 && !nativeIsGamePaused();"),
    ("boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 250 && !ocarinaDpadActive",
     "boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 400 && !ocarinaDpadActive"),
])

print("done")
