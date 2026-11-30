#include "TouchMenu.h"
#include <atomic>
#include <chrono>
#include <cstdint>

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

static std::atomic<float> sHudX[3] = { -9999.0f, -9999.0f, -9999.0f };
static std::atomic<float> sHudY[3] = { -9999.0f, -9999.0f, -9999.0f };
static std::atomic<float> sHudAlpha[3] = { 0.0f, 0.0f, 0.0f };

extern "C" void TouchMenu_SetHudButton(int id, float centerX, float centerY, float alpha) {
    if (id < 0 || id > 2) {
        return;
    }
    sHudX[id].store(centerX);
    sHudY[id].store(centerY);
    sHudAlpha[id].store(alpha);
}

extern "C" bool TouchMenu_HudButtonAt(float px, float py, int* id) {
    const float kReach = 85.0f; // pixels; a HUD button is about 135 px wide
    float best = kReach * kReach;
    int found = -1;
    for (int i = 0; i < 3; i++) {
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

// nx, ny: tap position as a fraction of the screen (0..1). aspect: screen width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchMenuTap(JNIEnv*, jobject, jfloat nx,
                                                                                         jfloat ny, jfloat aspect) {
    sTapX.store((nx - 0.5f) * aspect);
    sTapY.store(ny);
    sHasTap.store(true);
}
#endif
