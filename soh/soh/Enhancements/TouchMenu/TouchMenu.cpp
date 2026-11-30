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
