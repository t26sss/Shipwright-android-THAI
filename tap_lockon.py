#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 tap_lockon.py
# แตะที่ศัตรู / NPC บนหน้าจอ เพื่อล็อกเป้าเหมือนกด Z (ไม่ต้องกด Z)
#  - แตะตัวที่ล็อกอยู่ซ้ำ = ปล่อยล็อก   - แตะตัวอื่น = สลับเป้า
#  - ดับเบิลแตะที่ว่างยังรีเซ็ตกล้องเหมือนเดิม (ถ้าแตะโดนเป้า จะล็อกแทนการรีเซ็ตกล้อง)
#  - เปิด/ปิดได้ที่เมนู: "แตะเพื่อล็อกเป้า" (ค่าเริ่มต้น = ปิด)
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
if 'TouchTapLockOn' in data['ta']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp
rep('ta', 'void Player_TouchHoldItem(PlayState* play, Player* player, s32 item);\n}',
 'void Player_TouchHoldItem(PlayState* play, Player* player, s32 item);\n'
 'u32 Attention_ActorIsInRange(Actor* actor, f32 arg1);\n}', 'extern')

rep('ta', '#define CVAR_TOUCH_ITEM_SELECT CVAR_ENHANCEMENT("TouchItemSelect")\n',
 '#define CVAR_TOUCH_ITEM_SELECT CVAR_ENHANCEMENT("TouchItemSelect")\n'
 '#define CVAR_TOUCH_TAP_LOCKON CVAR_ENHANCEMENT("TouchTapLockOn")\n', 'cvar')

rep('ta', 'static bool ItemSelectEnabled() {\n    return ChangesAllowed() && CVarGetInteger(CVAR_TOUCH_ITEM_SELECT, 0);\n}\n',
 'static bool ItemSelectEnabled() {\n    return ChangesAllowed() && CVarGetInteger(CVAR_TOUCH_ITEM_SELECT, 0);\n}\n\n'
 'static bool TapLockOnEnabled() {\n    return ChangesAllowed() && CVarGetInteger(CVAR_TOUCH_TAP_LOCKON, 0);\n}\n', 'enabled')

NEW_BLOCK = r'''// ---------------------------------------------------------------------------------------------
// Tap a target on the screen to lock on to it (the same as pointing Navi at it and pressing Z).
// The Java UI sends the tap as fractions of the screen; the game thread picks the targetable actor whose
// on-screen position is closest to the finger. Tapping the locked actor again lets go (not right after locking,
// so a double-tap does not undo the lock).
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sLockTapPending{ false };
static std::atomic<bool> sRecenterDeferred{ false }; // a double-tap re-centre waits for the lock-on result
static std::atomic<uint32_t> sLockTapTime{ 0 };
static std::atomic<float> sLockTapX{ 0.5f };
static std::atomic<float> sLockTapY{ 0.5f };
static std::atomic<float> sLockTapAspect{ 16.0f / 9.0f };
static uint32_t sLastLockTicks = 0;
static constexpr uint32_t LOCK_TAP_MAX_MS = 300;          // older taps are ignored
static constexpr uint32_t LOCK_RELEASE_MIN_MS = 400;      // tapping the locked actor again lets go after this long
static constexpr float LOCK_TAP_RADIUS = 0.14f;           // how far from the finger a target may be (screen heights)

static void StartTouchRecenter() {
    sRecenterFrames.store(RECENTER_FRAMES);
    sNoBarsFrames.store(RECENTER_FRAMES + 4);
    sMoveHoldFrames.store(MOVE_HOLD_FRAMES);
}

static bool TryLockOnAt(PlayState* play, float nx, float ny, float aspect) {
    Player* player = GET_PLAYER(play);
    if (player == nullptr || play->pauseCtx.state != 0 || play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE)) ||
        (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT)) {
        return false;
    }

    const float tapX = nx * 2.0f - 1.0f;
    const float tapY = 1.0f - ny * 2.0f;
    Actor* best = nullptr;
    float bestDist = LOCK_TAP_RADIUS;

    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* actor = play->actorCtx.actorLists[cat].head; actor != nullptr; actor = actor->next) {
            if (actor->update == nullptr || actor == &player->actor) {
                continue;
            }
            if (!(actor->flags & ACTOR_FLAG_ATTENTION_ENABLED) || (actor->flags & ACTOR_FLAG_LOCK_ON_DISABLED)) {
                continue;
            }
            if (!Attention_ActorIsInRange(actor, actor->xyzDistToPlayerSq)) {
                continue;
            }
            Vec3f pos;
            f32 w;
            Actor_ProjectPos(play, &actor->focus.pos, &pos, &w);
            if (pos.z <= 0.0f) {
                continue; // behind the camera
            }
            const float ndcX = pos.x * w;
            const float ndcY = pos.y * w;
            if (fabsf(ndcX) > 1.2f || fabsf(ndcY) > 1.2f) {
                continue; // off screen
            }
            const float dx = (ndcX - tapX) * aspect * 0.5f;
            const float dy = (ndcY - tapY) * 0.5f;
            const float dist = sqrtf(dx * dx + dy * dy);
            if (dist < bestDist) {
                best = actor;
                bestDist = dist;
            }
        }
    }

    if (best == nullptr) {
        return false;
    }

    const uint32_t now = SDL_GetTicks();
    if (best == player->focusActor) {
        if (now - sLastLockTicks >= LOCK_RELEASE_MIN_MS) {
            Player_ReleaseLockOn(player);
        }
        return true;
    }

    // Same state the game sets for a Z press with Switch targeting (see Player_UpdateZTargeting).
    player->focusActor = best;
    player->stateFlags1 |= PLAYER_STATE1_Z_TARGETING;
    player->stateFlags2 |= PLAYER_STATE2_LOCK_ON_WITH_SWITCH;
    player->stateFlags2 &= ~(PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER | PLAYER_STATE2_NAVI_ALERT);
    player->zTargetActiveTimer = 15;
    sLastLockTicks = now;
    return true;
}

static void ResolveTapLockOn() {
    if (!sLockTapPending.exchange(false)) {
        return;
    }
    const bool deferredRecenter = sRecenterDeferred.exchange(false);
    bool hit = false;
    if (TapLockOnEnabled() && gPlayState != nullptr &&
        uint32_t(SDL_GetTicks() - sLockTapTime.load()) <= LOCK_TAP_MAX_MS) {
        hit = TryLockOnAt(gPlayState, sLockTapX.load(), sLockTapY.load(), sLockTapAspect.load());
    }
    if (!hit && deferredRecenter && TouchRecenterEnabled()) {
        StartTouchRecenter();
    }
}

'''
rep('ta', 'static void OnPlayerUpdateTouchActions() {\n    const int recenter = sRecenterFrames.load();',
 NEW_BLOCK + 'static void OnPlayerUpdateTouchActions() {\n    ResolveTapLockOn();\n    const int recenter = sRecenterFrames.load();', 'block')

rep('ta', 'SeparateRollEnabled() || SprintEnabled() || TouchRecenterEnabled() || ItemSelectEnabled(),',
 'SeparateRollEnabled() || SprintEnabled() || TouchRecenterEnabled() || ItemSelectEnabled() ||\n                  TapLockOnEnabled(),', 'cond')

rep('ta', '{ CVAR_SEPARATE_ROLL, CVAR_TOUCH_SPRINT, CVAR_Z_RECENTERS_CAMERA, CVAR_TOUCH_ITEM_SELECT });',
 '{ CVAR_SEPARATE_ROLL, CVAR_TOUCH_SPRINT, CVAR_Z_RECENTERS_CAMERA, CVAR_TOUCH_ITEM_SELECT,\n                                       CVAR_TOUCH_TAP_LOCKON });', 'init')

rep('ta', '''extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeRecenterCamera(JNIEnv*, jobject) {
    if (TouchRecenterEnabled()) {
        sRecenterFrames.store(RECENTER_FRAMES);
        sNoBarsFrames.store(RECENTER_FRAMES + 4);
        sMoveHoldFrames.store(MOVE_HOLD_FRAMES);
    }
}
''', '''extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeRecenterCamera(JNIEnv*, jobject) {
    if (TouchRecenterEnabled()) {
        if (sLockTapPending.load()) {
            // This tap may be locking on to a target: the game thread decides, and re-centres only if it was not.
            sRecenterDeferred.store(true);
            return;
        }
        StartTouchRecenter();
    }
}

// A quick tap at (nx, ny), as fractions of the screen; aspect = width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchLockOn(JNIEnv*, jobject, jfloat nx,
                                                                                     jfloat ny, jfloat aspect) {
    if (!TapLockOnEnabled()) {
        return;
    }
    sLockTapX.store(nx);
    sLockTapY.store(ny);
    sLockTapAspect.store(aspect > 0.1f ? aspect : 16.0f / 9.0f);
    sLockTapTime.store(SDL_GetTicks());
    sLockTapPending.store(true);
}
''', 'jni')

# ------------------------------------------------------------------ MainActivity.java
rep('ma', '    public native void nativeMinimapTap();\n',
 '    public native void nativeMinimapTap();\n'
 '    // Quick tap on the game screen: lock on to the target under the finger (see TouchActions.cpp).\n'
 '    public native void nativeTouchLockOn(float nx, float ny, float aspect);\n', 'java-native')

rep('ma', '    // Two quick taps on the right side of the screen turn the camera to the way the player is facing.\n',
 '''    // A quick tap on the screen asks the game to lock on to the target under the finger.
    private void sendTapLockOn(View area, float x, float y) {
        final long now = System.currentTimeMillis();
        boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !mIsAiming && !nativeIsGamePaused();
        if (!isTap || overlayView == null || overlayView.getWidth() <= 0 || overlayView.getHeight() <= 0) {
            return;
        }
        int[] areaLoc = new int[2];
        int[] overlayLoc = new int[2];
        area.getLocationOnScreen(areaLoc);
        overlayView.getLocationOnScreen(overlayLoc);
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        nativeTouchLockOn((areaLoc[0] + x - overlayLoc[0]) / w, (areaLoc[1] + y - overlayLoc[1]) / h, w / h);
    }

    // Two quick taps on the right side of the screen turn the camera to the way the player is facing.
''', 'java-method')

rep('ma', '                            registerRightTap(event.getX(upIndex), event.getY(upIndex));\n',
 '                            sendTapLockOn(v, event.getX(upIndex), event.getY(upIndex));\n'
 '                            registerRightTap(event.getX(upIndex), event.getY(upIndex));\n', 'java-up')

# ------------------------------------------------------------------ menu + Thai
rep('sm', '    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)',
 '''    AddWidget(path, T("Tap to Lock On"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOn"))
        .Options(CheckboxOptions().Tooltip(
            T("Tap an enemy or NPC on the screen to lock on to it (like pressing Z). Tap it again to let go, or tap "
              "another one to switch. Double-tap an empty spot to re-center the camera. Disabled during race "
              "lockout.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)''', 'menu')

rep('tt', '{ "Z (No Target) Recenters Camera (Vanilla)", "Z (ไม่ล็อกเป้า) รีเซ็ตกล้องกลับกลาง (ปกติ)" },\n',
 '{ "Z (No Target) Recenters Camera (Vanilla)", "Z (ไม่ล็อกเป้า) รีเซ็ตกล้องกลับกลาง (ปกติ)" },\n'
 '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n'
 '{ "Tap an enemy or NPC on the screen to lock on to it (like pressing Z). Tap it again to let go, or tap another one to switch. Double-tap an empty spot to re-center the camera. Disabled during race lockout.", '
 '"แตะศัตรูหรือ NPC บนหน้าจอเพื่อล็อกเป้า (เหมือนกด Z) แตะซ้ำเพื่อปล่อยล็อก หรือแตะตัวอื่นเพื่อสลับเป้า ดับเบิลแตะที่ว่างเพื่อหมุนกล้องกลับกลาง ปิดใช้งานระหว่างล็อกการแข่ง" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: เปิดใช้ที่เมนู "แตะเพื่อล็อกเป้า" แล้ว build ด้วย GitHub Actions')
