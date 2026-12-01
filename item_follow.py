#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน item_touch.py แล้ว: python3 item_follow.py
# จุดแตะไอคอนไอเทม (B, C-ซ้าย/ล่าง/ขวา, D-pad) ย้ายตามตำแหน่ง HUD ในเกมอัตโนมัติ
import sys
TM = 'soh/soh/Enhancements/TouchMenu/TouchMenu.cpp'
J = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
data = {}; crlf = {}
for k, p in (('tm', TM), ('j', J)):
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'nativeGetItemSpots' in data['tm']: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
if 'kHudCount' not in data['tm']: sys.exit('!! ต้องรัน item_touch.py ก่อน')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

rep('tm', 'static std::atomic<float> sHudAlpha[kHudCount] = {};',
    'static std::atomic<float> sHudAlpha[kHudCount] = {};\nstatic std::atomic<bool> sHudSeen[kHudCount] = {};', 'seen')
rep('tm', '    sHudAlpha[id].store(alpha);\n}', '    sHudAlpha[id].store(alpha);\n    sHudSeen[id].store(true);\n}', 'seen2')
rep('tm', '''// nx, ny: tap position as a fraction of the screen (0..1). aspect: screen width / height.''',
'''// Where the HUD draws its item icons, so the touch tap targets can sit on top of them. 16 floats: for each slot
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

// nx, ny: tap position as a fraction of the screen (0..1). aspect: screen width / height.''', 'jni')
rep('tm', '#include <cstdint>\n', '#include <cstdint>\n#include <cmath>\n', 'inc')

rep('j', '    public native void nativeTouchMenuTap(float nx, float ny, float aspect);',
    '    public native void nativeTouchMenuTap(float nx, float ny, float aspect);\n    public native float[] nativeGetItemSpots();', 'decl')
rep('j', '                syncItemSlotsWithSetting();\n                updateMinimapTapArea();\n                staminaHandler.postDelayed(this, 200);',
    '                syncItemSlotsWithSetting();\n                followHudItemSpots();\n                updateMinimapTapArea();\n                staminaHandler.postDelayed(this, 200);', 'tick')
rep('j', '    private void positionItemSlotsWhenLaidOut() {',
'''    // Moves the item tap targets onto the icons where the game's HUD currently draws them (HUD position settings).
    private void followHudItemSpots() {
        if (overlayView == null || touchEditMode || overlayView.getHeight() <= 0) return;
        float[] s;
        try {
            s = nativeGetItemSpots();
        } catch (Throwable t) {
            return;
        }
        if (s == null || s.length < 16) return;
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        for (int i = 0; i < itemSlots.length; i++) {
            Button b = itemSlots[i];
            float hx = s[i * 2];
            float hy = s[i * 2 + 1];
            if (b == null || Float.isNaN(hx) || Float.isNaN(hy)) continue;
            android.view.ViewGroup.LayoutParams raw = b.getLayoutParams();
            if (!(raw instanceof androidx.constraintlayout.widget.ConstraintLayout.LayoutParams)) continue;
            androidx.constraintlayout.widget.ConstraintLayout.LayoutParams lp =
                    (androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) raw;
            int size = (i < 3 || i == 7) ? dpToPixels(56) : dpToPixels(48);
            float cx = w / 2f + hx * h;
            float cy = hy * h;
            int right = Math.max(0, Math.round(w - cx - size / 2f));
            int top = Math.max(0, Math.round(cy - size / 2f));
            if (lp.rightMargin != right || lp.topMargin != top || b.getTranslationX() != 0f
                    || b.getTranslationY() != 0f) {
                lp.rightMargin = right;
                lp.topMargin = top;
                b.setTranslationX(0f);
                b.setTranslationY(0f);
                b.setLayoutParams(lp);
            }
        }
    }

    private void positionItemSlotsWhenLaidOut() {''', 'follow')
if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for k, p in (('tm', TM), ('j', J)):
    s = data[k]
    if crlf[k]: s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('ok  จุดแตะไอคอนไอเทมจะย้ายตาม HUD แล้ว')
