#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py, tap_lockon_fix.py, tap_lockon_v3.py, tap_lockon_v4.py (และ v5) แล้ว:
#   python3 tap_lockon_v6.py
# ปัดนิ้วเร็วๆ ที่ครึ่งขวาของจอ ตอนล็อกเป้าอยู่ = สลับไปเป้าถัดไปในทิศที่ปัด
# (เปิด/ปิดได้ในเมนู "ปัดสลับเป้า")
import sys
FILES = {
 'ta': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
 'ma': 'Android/app/src/main/java/com/dishii/soh/MainActivity.java',
 'sm': 'soh/soh/SohGui/SohMenuSettings.cpp',
 'tt': 'soh/soh/SohGui/ThaiTable.inc',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'TouchTapLockOnHaptic' not in data['ta'] or 'LOCK_HOSTILE_BIAS' not in data['ta']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon_v3.py และ tap_lockon_v4.py  รันตัวก่อนหน้าให้ครบก่อน')
if 'TouchSwipeSwitch' in data['ta']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp
rep('ta', '#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")\n',
 '#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")\n'
 '#define CVAR_TOUCH_SWIPE_SWITCH CVAR_ENHANCEMENT("TouchSwipeSwitch")\n', 'cvar')

NEW_BLOCK = r'''// ---------------------------------------------------------------------------------------------
// Flick on the screen while locked on: switch to the next target in the direction of the flick.
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sSwitchPending{ false };
static std::atomic<float> sSwitchDirX{ 0.0f };
static std::atomic<float> sSwitchDirY{ 0.0f };
static std::atomic<float> sSwitchAspect{ 16.0f / 9.0f };
static std::atomic<uint32_t> sSwitchTime{ 0 };

// Where an actor is on the screen: x as a fraction of the width, y as a fraction of the height (0 = top).
static bool ActorScreenPos(PlayState* play, Actor* actor, float* sx, float* sy) {
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
    Vec3f pos;
    f32 w;
    Actor_ProjectPos(play, &actor->focus.pos, &pos, &w);
    if (pos.z <= 0.0f) {
        return false; // behind the camera
    }
    *sx = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth;
    *sy = (1.0f - pos.y * w) * 0.5f;
    return true;
}

// Same state the game sets for a Z press with Switch targeting (see Player_UpdateZTargeting).
static void LockOnActor(Player* player, Actor* actor) {
    player->focusActor = actor;
    player->stateFlags1 |= PLAYER_STATE1_Z_TARGETING;
    player->stateFlags2 |= PLAYER_STATE2_LOCK_ON_WITH_SWITCH;
    player->stateFlags2 &= ~(PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER | PLAYER_STATE2_NAVI_ALERT);
    player->zTargetActiveTimer = 15;
    sLastLockTicks = SDL_GetTicks();
    sTapLockActor = actor;
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
}

static bool TrySwitchTarget(PlayState* play, float dirX, float dirY, float aspect) {
    Player* player = GET_PLAYER(play);
    if (player == nullptr || player->focusActor == nullptr || play->pauseCtx.state != 0 ||
        play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE)) ||
        (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT)) {
        return false;
    }
    const float len = sqrtf(dirX * dirX + dirY * dirY);
    float curX, curY;
    Actor* cur = player->focusActor;
    if (len < 1.0f || !ActorScreenPos(play, cur, &curX, &curY)) {
        return false;
    }
    dirX /= len;
    dirY /= len;

    Actor* best = nullptr;
    float bestScore = 1000.0f;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* actor = play->actorCtx.actorLists[cat].head; actor != nullptr; actor = actor->next) {
            if (actor->update == nullptr || actor == &player->actor || actor == cur) {
                continue;
            }
            if (!(actor->flags & ACTOR_FLAG_ATTENTION_ENABLED) || (actor->flags & ACTOR_FLAG_LOCK_ON_DISABLED)) {
                continue;
            }
            if (!Attention_ActorIsInRange(actor, actor->xyzDistToPlayerSq)) {
                continue;
            }
            float sx, sy;
            if (!ActorScreenPos(play, actor, &sx, &sy) || sx < -0.1f || sx > 1.1f || sy < -0.1f || sy > 1.1f) {
                continue;
            }
            const float vx = (sx - curX) * aspect; // in screen heights, so the angle matches the finger's
            const float vy = sy - curY;
            const float dist = sqrtf(vx * vx + vy * vy);
            if (dist < 0.02f) {
                continue; // practically the same spot
            }
            const float cosA = (vx * dirX + vy * dirY) / dist;
            if (cosA < 0.5f) {
                continue; // more than 60 degrees away from the flick
            }
            float score = dist * (2.0f - cosA); // near and in line with the flick wins
            if (actor->flags & ACTOR_FLAG_HOSTILE) {
                score *= LOCK_HOSTILE_BIAS;
            }
            if (score < bestScore) {
                best = actor;
                bestScore = score;
            }
        }
    }
    if (best == nullptr) {
        return false;
    }
    LockOnActor(player, best);
    return true;
}

static void ResolveSwipeSwitch() {
    if (!sSwitchPending.exchange(false)) {
        return;
    }
    if (!TapLockOnEnabled() || !CVarGetInteger(CVAR_TOUCH_SWIPE_SWITCH, 1) || gPlayState == nullptr ||
        uint32_t(SDL_GetTicks() - sSwitchTime.load()) > LOCK_TAP_MAX_MS) {
        return;
    }
    TrySwitchTarget(gPlayState, sSwitchDirX.load(), sSwitchDirY.load(), sSwitchAspect.load());
}

'''
rep('ta', 'static void OnPlayerUpdateTouchActions() {\n    ResolveTapLockOn();\n',
 NEW_BLOCK + 'static void OnPlayerUpdateTouchActions() {\n    ResolveTapLockOn();\n    ResolveSwipeSwitch();\n', 'block')

rep('ta', '    return sTapLockResult.exchange(0);\n}\n',
 '''    return sTapLockResult.exchange(0);
}

// A quick flick; (dx, dy) is how far the finger moved in pixels (y down), aspect = screen width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchSwitchTarget(JNIEnv*, jobject, jfloat dx,
                                                                                           jfloat dy, jfloat aspect) {
    if (!TapLockOnEnabled() || !CVarGetInteger(CVAR_TOUCH_SWIPE_SWITCH, 1)) {
        return;
    }
    sSwitchDirX.store(dx);
    sSwitchDirY.store(dy);
    sSwitchAspect.store(aspect > 0.1f ? aspect : 16.0f / 9.0f);
    sSwitchTime.store(SDL_GetTicks());
    sSwitchPending.store(true);
}
''', 'jni')

# ------------------------------------------------------------------ MainActivity.java
rep('ma', '    public native int nativeConsumeLockResult();\n',
 '    public native int nativeConsumeLockResult();\n'
 '    public native void nativeTouchSwitchTarget(float dx, float dy, float aspect);\n', 'java-native')

rep('ma', '    // Short buzz when a tap locked on to a target (the game decides; the menu has an on/off switch).\n',
 '''    // A quick flick on the right side while locked on switches to the next target in that direction.
    private void sendSwipeSwitchTarget(float dx, float dy) {
        final long now = System.currentTimeMillis();
        if (!tapMoved || (now - tapDownTime) > 260 || mIsAiming || nativeIsGamePaused()) {
            return;
        }
        if (Math.hypot(dx, dy) < dpToPixels(48)) {
            return;
        }
        if (overlayView == null || overlayView.getHeight() <= 0) {
            return;
        }
        nativeTouchSwitchTarget(dx, dy, (float) overlayView.getWidth() / overlayView.getHeight());
        pollLockHaptic(8);
    }

    // Short buzz when a tap locked on to a target (the game decides; the menu has an on/off switch).
''', 'java-method')

rep('ma', '                            sendTapLockOn(v, event.getX(upIndex), event.getY(upIndex));\n',
 '                            sendSwipeSwitchTarget(event.getX(upIndex) - rightStickStartX,\n'
 '                                    event.getY(upIndex) - rightStickStartY);\n'
 '                            sendTapLockOn(v, event.getX(upIndex), event.getY(upIndex));\n', 'java-up')

# ------------------------------------------------------------------ menu + Thai
rep('sm', '    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)',
 '''    AddWidget(path, T("Swipe to Switch Target"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchSwipeSwitch"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("While locked on, a quick flick on the right side of the screen switches to the next target in the "
              "direction of the flick. Needs Tap to Lock On.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)''', 'menu')

rep('tt', '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n',
 '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n'
 '{ "Swipe to Switch Target", "ปัดสลับเป้า" },\n'
 '{ "While locked on, a quick flick on the right side of the screen switches to the next target in the direction of the flick. Needs Tap to Lock On.", '
 '"ตอนล็อกเป้าอยู่ ปัดนิ้วเร็วๆ ที่ครึ่งขวาของจอ เพื่อสลับไปเป้าถัดไปในทิศที่ปัด ต้องเปิด \\"แตะเพื่อล็อกเป้า\\" ด้วย" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: เปิด/ปิด "ปัดสลับเป้า" ได้ในเมนู')
