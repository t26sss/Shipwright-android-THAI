#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 itembox_hold_use.py
# กล่องไอเทม (มุมขวาบน): ถ้าเลือกไอเทมไว้แล้ว กดค้างที่รูปไอเทม = ใช้ไอเทม
# (ค้างไว้เล็งได้ ลากนิ้วหมุนกล้องได้ ปล่อยนิ้ว = ยิง/ปล่อย เหมือนปุ่ม Use Item)
# แตะ/ปัดตามเดิม ไม่เปลี่ยน ไม่ต้องเปิดตัวเลือก Use Item Button
import sys
FILES = {
 'cpp': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
 'java': 'Android/app/src/main/java/com/dishii/soh/MainActivity.java',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'sBoxUseHeld' in data['cpp']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------ TouchActions.cpp
rep('cpp', 'static std::atomic<bool> sUseItemHeld{ false };\n',
 'static std::atomic<bool> sUseItemHeld{ false };\n'
 '// THAI: long press on the item box while an item is selected = use that item (works without the Use Item button)\n'
 'static std::atomic<bool> sBoxUseHeld{ false };\n', 'flag')
rep('cpp', '    } else if (UseItemButtonEnabled()) {\n',
 '    } else if (UseItemButtonEnabled() || sBoxUseHeld.load() || sUseItemPrevButton != 0) {\n', 'chain')
rep('cpp', '(sUseItemHeld.load() && slot >= 0 && slot <= 7) ? useButtons[slot] : 0;',
 '((sUseItemHeld.load() || sBoxUseHeld.load()) && slot >= 0 && slot <= 7) ? useButtons[slot] : 0;', 'btn')
rep('cpp', 'extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetUseItemHeld(JNIEnv*, jobject, jboolean held) {\n    sUseItemHeld.store(held == JNI_TRUE);\n}\n',
 'extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetUseItemHeld(JNIEnv*, jobject, jboolean held) {\n    sUseItemHeld.store(held == JNI_TRUE);\n}\n\n'
 'extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetItemBoxUseHeld(JNIEnv*, jobject, jboolean held) {\n    sBoxUseHeld.store(held == JNI_TRUE);\n}\n', 'jni')

# ------------------------------------------------------------ MainActivity.java
rep('java', '    public native void nativeSetUseItemHeld(boolean held);\n',
 '    public native void nativeSetUseItemHeld(boolean held);\n    public native void nativeSetItemBoxUseHeld(boolean held);\n', 'decl')
rep('java', '''                        case MotionEvent.ACTION_DOWN:
                            singleSwipeDownX = event.getRawX();
                            singleSwipeDownY = event.getRawY();
                            singleSwiped = false;
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            float dx = event.getRawX() - singleSwipeDownX;
''', '''                        case MotionEvent.ACTION_DOWN:
                            singleSwipeDownX = event.getRawX();
                            singleSwipeDownY = event.getRawY();
                            singleSwiped = false;
                            startBoxHoldTimer(v, event);
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            if (boxUseActive) {
                                // holding to use the item: dragging turns the aim (same as the Use / A button)
                                float rx = event.getRawX();
                                float ry = event.getRawY();
                                float stepX = rx - boxUseLastX;
                                float stepY = ry - boxUseLastY;
                                boxUseLastX = rx;
                                boxUseLastY = ry;
                                if (mIsAiming && !nativeIsGamePaused()) {
                                    final float density = getResources().getDisplayMetrics().density;
                                    nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                            stepY / density * CAMERA_DRAG_GAIN);
                                }
                                return true;
                            }
                            if (Math.hypot(event.getRawX() - singleSwipeDownX,
                                    event.getRawY() - singleSwipeDownY) > dpToPixels(16)) {
                                cancelBoxHoldTimer(v);
                            }
                            float dx = event.getRawX() - singleSwipeDownX;
''', 'down/move')
rep('java', '''                        case MotionEvent.ACTION_UP:
                            if (!singleSwiped && Math.hypot(event.getRawX() - singleSwipeDownX,''',
'''                        case MotionEvent.ACTION_UP:
                            cancelBoxHoldTimer(v);
                            if (boxUseActive) {
                                endBoxUse(v);
                                return true;
                            }
                            if (!singleSwiped && Math.hypot(event.getRawX() - singleSwipeDownX,''', 'up')
rep('java', '''                            return true;
                        default:
                            return true;
                    }
                }
                return false;
            });
            b.setOnClickListener(v -> {''', '''                            return true;
                        case MotionEvent.ACTION_CANCEL:
                            cancelBoxHoldTimer(v);
                            if (boxUseActive) {
                                endBoxUse(v);
                            }
                            return true;
                        default:
                            return true;
                    }
                }
                return false;
            });
            b.setOnClickListener(v -> {''', 'cancel')
rep('java', '    private void selectItemSlot(int slot) {\n', '''    // THAI: item box long press. While an item is selected, holding the item box uses it (hold to aim, release to fire).
    private boolean boxUseActive = false;
    private float boxUseLastX, boxUseLastY;
    private Runnable boxHoldRunnable;

    private void startBoxHoldTimer(final View v, MotionEvent e) {
        cancelBoxHoldTimer(v);
        boxUseLastX = e.getRawX();
        boxUseLastY = e.getRawY();
        if (!itemBoxUiActive() || selectedItemSlot < 0) return;
        boxHoldRunnable = () -> {
            boxHoldRunnable = null;
            if (!itemBoxUiActive() || selectedItemSlot < 0) return;
            boxUseActive = true;
            singleSwiped = true; // no tap action when the finger lifts
            nativeSetItemBoxUseHeld(true);
            v.setPressed(true);
            v.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS);
        };
        v.postDelayed(boxHoldRunnable, 350);
    }

    private void cancelBoxHoldTimer(View v) {
        if (boxHoldRunnable != null) {
            v.removeCallbacks(boxHoldRunnable);
            boxHoldRunnable = null;
        }
    }

    private void endBoxUse(View v) {
        boxUseActive = false;
        nativeSetItemBoxUseHeld(false);
        v.setPressed(false);
    }

    private void selectItemSlot(int slot) {
''', 'helpers')

if bad: sys.exit('ยังไม่ได้แก้ไฟล์ใด ๆ เพราะหาจุดไม่เจอ: ' + ', '.join(bad))
for k, p in FILES.items():
    t = data[k]
    if crlf[k]: t = t.replace('\n', '\r\n')
    open(p, 'wb').write(t.encode('utf-8'))
print('เสร็จแล้ว: กดค้างที่กล่องไอเทมเพื่อใช้ไอเทมที่เลือกไว้')
