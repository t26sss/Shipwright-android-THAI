#include "TouchMenu.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cmath>

static std::atomic<bool> sHasTap{ false };
static std::atomic<float> sTapX{ 0.0f };
static std::atomic<float> sTapY{ 0.0f };
static std::atomic<int64_t> sActiveUntilMs{ 0 };
static std::atomic<int64_t> sPauseActiveUntilMs{ 0 };

static int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

extern "C" void TouchMenu_MarkActive(void) {
    sActiveUntilMs.store(NowMs() + 400);
}

extern "C" void TouchMenu_MarkPauseActive(void) {
    sPauseActiveUntilMs.store(NowMs() + 400);
}

static constexpr int kHudCount = 7;
static std::atomic<float> sHudX[kHudCount] = {};
static std::atomic<float> sHudY[kHudCount] = {};
static std::atomic<float> sHudAlpha[kHudCount] = {};
static std::atomic<bool> sHudSeen[kHudCount] = {};

extern "C" void TouchMenu_SetHudButton(int id, float centerX, float centerY, float alpha) {
    if (id < 0 || id >= kHudCount) {
        return;
    }
    sHudX[id].store(centerX);
    sHudY[id].store(centerY);
    sHudAlpha[id].store(alpha);
    sHudSeen[id].store(true);
}

static std::atomic<float> sNaviX{ 0.0f };
static std::atomic<float> sNaviY{ 0.0f };
static std::atomic<int64_t> sNaviSeenMs{ 0 };

extern "C" void TouchMenu_SetNaviPrompt(float centerX, float centerY) {
    sNaviX.store(centerX);
    sNaviY.store(centerY);
    sNaviSeenMs.store(NowMs());
}

extern "C" bool TouchMenu_HudButtonAt(float px, float py, int* id) {
    const float kReach = 85.0f; // pixels; a HUD button is about 135 px wide
    float best = kReach * kReach;
    int found = -1;
    for (int i = 0; i < kHudCount; i++) {
        if (sHudAlpha[i].load() < 60.0f) {
            continue; // not shown (or faded out)
        }
        // 4:3 units -> reference pixels: 4.5 px per unit, the centre of the screen is x = 160
        float cx = 1170.0f + (sHudX[i].load() - 160.0f) * 4.5f;
        float cy = sHudY[i].load() * 4.5f;
        float dx = px - cx;
        float dy = py - cy;
        float d = dx * dx + dy * dy;
        if (d <= best) {
            best = d;
            found = i;
        }
    }
    if (found < 0) {
        return false;
    }
    *id = found;
    return true;
}

// Centre of a HUD button in the 2340x1080 reference pixels.
extern "C" bool TouchMenu_HudButtonPos(int id, float* px, float* py) {
    if (id < 0 || id >= kHudCount) {
        return false;
    }
    *px = 1170.0f + (sHudX[id].load() - 160.0f) * 4.5f;
    *py = sHudY[id].load() * 4.5f;
    return true;
}

extern "C" bool TouchMenu_ConsumeTap(float* hx, float* hy) {
    if (!sHasTap.exchange(false)) {
        return false;
    }
    *hx = sTapX.load();
    *hy = sTapY.load();
    return true;
}

#ifdef __ANDROID__
#include <jni.h>

// True while a game menu that understands taps is on screen.
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsMenuTouchMode(JNIEnv*, jobject) {
    return NowMs() < sActiveUntilMs.load() ? JNI_TRUE : JNI_FALSE;
}

// True while the pause menu wants taps (they are forwarded without taking over the touch controls).
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsPauseTapMode(JNIEnv*, jobject) {
    return NowMs() < sPauseActiveUntilMs.load() ? JNI_TRUE : JNI_FALSE;
}

// Where the HUD draws its item icons, so the touch tap targets can sit on top of them. 16 floats: for each slot
// (C-left, C-down, C-right, D-pad up/down/left/right, B) the x offset from the screen centre and y from the top,
// both in screen heights; NaN when the HUD has not drawn that icon yet or has it hidden.
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_dishii_soh_MainActivity_nativeGetItemSpots(JNIEnv* env, jobject) {
    float v[16];
    for (int i = 0; i < 16; i++) {
        v[i] = std::nanf("");
    }
    // {id of the HUD button, offset in 4:3 units}; the D-pad icons sit 16 units from the D-pad centre
    const int ids[8] = { 3, 4, 5, 6, 6, 6, 6, 1 };
    const float offX[8] = { 0, 0, 0, 0, 0, -16.0f, 16.0f, 0 };
    const float offY[8] = { 0, 0, 0, -16.0f, 16.0f, 0, 0, 0 };
    for (int i = 0; i < 8; i++) {
        int id = ids[i];
        if (!sHudSeen[id].load()) {
            continue;
        }
        float x = sHudX[id].load() + offX[i];
        float y = sHudY[id].load() + offY[i];
        float hx = (x - 160.0f) / 240.0f;
        float hy = y / 240.0f;
        if (hx < -3.0f || hx > 3.0f || hy < -1.0f || hy > 2.0f) {
            continue; // hidden (the HUD parks hidden buttons far off screen)
        }
        v[i * 2] = hx;
        v[i * 2 + 1] = hy;
    }
    jfloatArray arr = env->NewFloatArray(16);
    env->SetFloatArrayRegion(arr, 0, 16, v);
    return arr;
}

// Where the Navi C-Up prompt is: {x offset from the screen centre, y from the top}, both in screen heights; NaN when
// the prompt is not showing (or is hidden off screen).
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_dishii_soh_MainActivity_nativeGetNaviPromptSpot(JNIEnv* env,
                                                                                                   jobject) {
    float v[2] = { std::nanf(""), std::nanf("") };
    if (NowMs() - sNaviSeenMs.load() < 300) {
        float hx = (sNaviX.load() - 160.0f) / 240.0f;
        float hy = sNaviY.load() / 240.0f;
        if (hx >= -3.0f && hx <= 3.0f && hy >= -1.0f && hy <= 2.0f) {
            v[0] = hx;
            v[1] = hy;
        }
    }
    jfloatArray arr = env->NewFloatArray(2);
    env->SetFloatArrayRegion(arr, 0, 2, v);
    return arr;
}

// nx, ny: tap position as a fraction of the screen (0..1). aspect: screen width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchMenuTap(JNIEnv*, jobject, jfloat nx,
                                                                                         jfloat ny, jfloat aspect) {
    sTapX.store((nx - 0.5f) * aspect);
    sTapY.store(ny);
    sHasTap.store(true);
}
#endif
