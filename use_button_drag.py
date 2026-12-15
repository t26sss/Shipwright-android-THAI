# -*- coding: utf-8 -*-
# แพตช์: ปุ่ม Use (ใช้ไอเทมแยก) กดค้างแล้วลากนิ้วเลื่อนมุมกล้อง/เล็งได้ เหมือนปุ่ม A
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ Android/)   python use_button_drag.py
import re
import sys

P = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'

NEW = '''    private void addUseItemTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener(new View.OnTouchListener() {
            // THAI: last finger position, to turn the aim by dragging the finger that holds Use (same as the A button)
            private float useLastRawX, useLastRawY;

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                final int action = event.getActionMasked();
                if (action == MotionEvent.ACTION_DOWN) {
                    useLastRawX = event.getRawX();
                    useLastRawY = event.getRawY();
                } else if (action == MotionEvent.ACTION_MOVE) {
                    float rx = event.getRawX();
                    float ry = event.getRawY();
                    float stepX = rx - useLastRawX;
                    float stepY = ry - useLastRawY;
                    useLastRawX = rx;
                    useLastRawY = ry;
                    if (mIsAiming && !nativeIsGamePaused()) {
                        final float density = getResources().getDisplayMetrics().density;
                        nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                stepY / density * CAMERA_DRAG_GAIN);
                    }
                    return true;
                }
                if (nativeIsUseItemToggleMode()) {
                    // Toggle mode: each tap switches A between "uses the selected item only" and normal A.
                    if (action == MotionEvent.ACTION_DOWN) {
                        v.setPressed(nativeToggleUseItemMode());
                    }
                    return true;
                }
                switch (action) {
                    case MotionEvent.ACTION_DOWN:
                        nativeSetUseItemHeld(true);
                        v.setPressed(true);
                        break;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        nativeSetUseItemHeld(false);
                        v.setPressed(false);
                        break;
                }
                return true;
            }
        });
    }

'''

raw = open(P, 'rb').read().decode('utf-8')
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')
if 'useLastRawX' in t:
    print('เคยแก้แล้ว')
    sys.exit(0)
m = re.search(r'    private void addUseItemTouchListener\(Button button\) \{\n.*?\n    \}\n\n(?=    private void syncUseItemButton)', t, re.S)
if not m:
    print('!! ไม่พบฟังก์ชัน addUseItemTouchListener')
    sys.exit(1)
t = t[:m.start()] + NEW + t[m.end():]
if crlf:
    t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('ok')
