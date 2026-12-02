#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py, tap_lockon_fix.py, tap_lockon_v3.py แล้ว:
#   python3 tap_lockon_v4.py
#  1) สั่นเบาๆ เมื่อแตะแล้วล็อกติด (เปิด/ปิดได้ในเมนู "แตะล็อกเป้า: สั่นเมื่อล็อกติด")
#  2) ปุ่ม Z (ปุ่มเป้าหมายบนจอ) ตอนล็อกจากการแตะ = ปล่อยล็อก (เปิด/ปิดได้ในเมนู) ถ้าไม่ได้ล็อกด้วยการแตะ Z ทำงานปกติ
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
if 'TouchTapLockOnRadius' not in data['ta']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon.py, tap_lockon_fix.py, tap_lockon_v3.py  รันให้ครบก่อน')
if 'TouchTapLockOnHaptic' in data['ta']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp
rep('ta', '#define CVAR_TOUCH_TAP_LOCKON_RADIUS CVAR_ENHANCEMENT("TouchTapLockOnRadius")\n',
 '#define CVAR_TOUCH_TAP_LOCKON_RADIUS CVAR_ENHANCEMENT("TouchTapLockOnRadius")\n'
 '#define CVAR_TOUCH_TAP_LOCKON_HAPTIC CVAR_ENHANCEMENT("TouchTapLockOnHaptic")\n'
 '#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")\n', 'cvar')

rep('ta', 'extern "C" void TouchActions_RemapPlayerInput(Input* input) {\n',
 '''// Actor locked on by a screen tap (game thread only), and the "a tap just locked on" flag the Java side reads to buzz.
static Actor* sTapLockActor = nullptr;
static std::atomic<int> sTapLockResult{ 0 };

static bool TapLockZReleaseEnabled() {
    return TapLockOnEnabled() && CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_Z_RELEASE, 1);
}

// A Z press while locked on by a tap lets go of the lock (otherwise the game would switch target or start Parallel).
static bool TryZReleaseTapLock(Input* input) {
    if (!TapLockZReleaseEnabled() || gPlayState == nullptr || sTapLockActor == nullptr) {
        return false;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (player == nullptr || player->focusActor != sTapLockActor) {
        return false;
    }
    Player_ReleaseLockOn(player);
    sTapLockActor = nullptr;
    input->press.button &= ~BTN_Z;
    return true;
}

extern "C" void TouchActions_RemapPlayerInput(Input* input) {
''', 'early-block')

rep('ta', '    if (input->press.button & BTN_Z) {\n        StartZPressRecenter();\n    }\n',
 '    if ((input->press.button & BTN_Z) && !TryZReleaseTapLock(input)) {\n        StartZPressRecenter();\n    }\n', 'z-press')

rep('ta', '''        if (now - sLastLockTicks >= LOCK_RELEASE_MIN_MS) {
            Player_ReleaseLockOn(player);
        }
''', '''        if (now - sLastLockTicks >= LOCK_RELEASE_MIN_MS) {
            Player_ReleaseLockOn(player);
            sTapLockActor = nullptr;
        }
''', 'release')

rep('ta', '''    player->zTargetActiveTimer = 15;
    sLastLockTicks = now;
    return true;
''', '''    player->zTargetActiveTimer = 15;
    sLastLockTicks = now;
    sTapLockActor = best;
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
    return true;
''', 'lock')

rep('ta', 'static void ResolveTapLockOn() {\n    if (!sLockTapPending.exchange(false)) {',
 '''static void ResolveTapLockOn() {
    if (sTapLockActor != nullptr && (gPlayState == nullptr || GET_PLAYER(gPlayState)->focusActor != sTapLockActor)) {
        sTapLockActor = nullptr; // the lock ended or was replaced
    }
    if (!sLockTapPending.exchange(false)) {''', 'resolve')

rep('ta', '''    sLockTapPending.store(true);
}
''', '''    sLockTapPending.store(true);
}

// 1 once after a tap locked on to a target (the Java side buzzes), otherwise 0.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeConsumeLockResult(JNIEnv*, jobject) {
    return sTapLockResult.exchange(0);
}
''', 'jni')

# ------------------------------------------------------------------ MainActivity.java
rep('ma', '    public native void nativeTouchLockOn(float nx, float ny, float aspect);\n',
 '    public native void nativeTouchLockOn(float nx, float ny, float aspect);\n'
 '    public native int nativeConsumeLockResult();\n', 'java-native')

rep('ma', '''        nativeTouchLockOn((areaLoc[0] + x - overlayLoc[0]) / w, (areaLoc[1] + y - overlayLoc[1]) / h, w / h);
    }
''', '''        nativeTouchLockOn((areaLoc[0] + x - overlayLoc[0]) / w, (areaLoc[1] + y - overlayLoc[1]) / h, w / h);
        pollLockHaptic(8);
    }

    // Short buzz when a tap locked on to a target (the game decides; the menu has an on/off switch).
    private void pollLockHaptic(final int triesLeft) {
        if (overlayView == null) {
            return;
        }
        overlayView.postDelayed(() -> {
            if (nativeConsumeLockResult() == 1) {
                vibrateLockOn();
            } else if (triesLeft > 1) {
                pollLockHaptic(triesLeft - 1);
            }
        }, 40);
    }

    private void vibrateLockOn() {
        Vibrator sv = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (sv == null || !sv.hasVibrator()) {
            return;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            sv.vibrate(VibrationEffect.createOneShot(30, VibrationEffect.DEFAULT_AMPLITUDE));
        } else {
            sv.vibrate(30);
        }
    }
''', 'java-haptic')

# ------------------------------------------------------------------ menu + Thai
rep('sm', '    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)',
 '''    AddWidget(path, T("Tap Lock-On Vibration"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnHaptic"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(T("A short buzz when a tap locks on to a target.")));
    AddWidget(path, T("Z Button Releases Tap Lock"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnZRelease"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("Pressing Z while locked on by a tap lets go of the lock instead of switching target. Pressing Z "
              "without a tap lock works as usual.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)''', 'menu')

rep('tt', '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n',
 '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n'
 '{ "Tap Lock-On Vibration", "แตะล็อกเป้า: สั่นเมื่อล็อกติด" },\n'
 '{ "A short buzz when a tap locks on to a target.", "สั่นสั้นๆ เมื่อแตะแล้วล็อกเป้าติด" },\n'
 '{ "Z Button Releases Tap Lock", "ปุ่ม Z ปล่อยล็อกที่ล็อกด้วยการแตะ" },\n'
 '{ "Pressing Z while locked on by a tap lets go of the lock instead of switching target. Pressing Z without a tap lock works as usual.", '
 '"กด Z ตอนล็อกจากการแตะ จะปล่อยล็อกแทนการสลับเป้า ถ้าไม่ได้ล็อกด้วยการแตะ Z ทำงานปกติ" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: มีช่อง "แตะล็อกเป้า: สั่นเมื่อล็อกติด" และ "ปุ่ม Z ปล่อยล็อก..." ในเมนู')
