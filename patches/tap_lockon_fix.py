#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py แล้ว: python3 tap_lockon_fix.py
# แก้ 2 อย่าง:
#  1) เป้าที่อยู่ไกลจากกลางจอ (โดยเฉพาะขอบขวา/ซ้าย) แตะแล้วไม่ติด: เกมคำนวณตำแหน่งในภาพ 4:3
#     แต่จอมือถือกว้างกว่า จึงต้องชดเชยก่อนเทียบกับจุดแตะ
#  2) แตะล็อกเป้าได้ทั้งจอ (ฝั่งซ้ายที่เป็นจอยก็แตะล็อกได้ ถ้าแตะเร็วๆ ไม่ลากนิ้ว)
import sys
FILES = {
 'ta': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
 'ma': 'Android/app/src/main/java/com/dishii/soh/MainActivity.java',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'TouchTapLockOn' not in data['ta']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon.py  รันอันนั้นก่อน')
if 'sendTapLockOnAt' in data['ma']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp (ชดเชยจอกว้าง)
rep('ta', '''    const float tapX = nx * 2.0f - 1.0f;
    const float tapY = 1.0f - ny * 2.0f;
''', '''    // The game projects into a 4:3 picture (320 x 240 units). On a wider screen that picture is stretched
    // sideways, so turn a 320-unit x position into a screen fraction with the same helpers the minimap uses.
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
''', 'cpp-tap')

rep('ta', '''            const float ndcX = pos.x * w;
            const float ndcY = pos.y * w;
            if (fabsf(ndcX) > 1.2f || fabsf(ndcY) > 1.2f) {
                continue; // off screen
            }
            const float dx = (ndcX - tapX) * aspect * 0.5f;
            const float dy = (ndcY - tapY) * 0.5f;
''', '''            const float ndcX = pos.x * w;
            const float ndcY = pos.y * w;
            const float screenX = (ndcX * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left edge, 1 = right edge
            const float screenY = (1.0f - ndcY) * 0.5f;                            // 0 = top, 1 = bottom
            if (screenX < -0.1f || screenX > 1.1f || screenY < -0.1f || screenY > 1.1f) {
                continue; // off screen
            }
            const float dx = (screenX - nx) * aspect;
            const float dy = screenY - ny;
''', 'cpp-loop')

# ------------------------------------------------------------------ MainActivity.java (ทั้งจอ)
rep('ma', '''    // A quick tap on the screen asks the game to lock on to the target under the finger.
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
''', '''    // A quick tap on the screen asks the game to lock on to the target under the finger.
    private void sendTapLockOn(View area, float x, float y) {
        final long now = System.currentTimeMillis();
        boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !mIsAiming && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, x, y);
        }
    }

    // Same for a tap on the left half of the screen (where the floating stick is).
    private void sendLeftTapLockOn(View area, MotionEvent event) {
        final int idx = event.getActionIndex();
        if (event.getPointerId(idx) != leftTapPointerId) {
            return;
        }
        leftTapPointerId = MotionEvent.INVALID_POINTER_ID;
        final long now = System.currentTimeMillis();
        boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 250 && !mIsAiming && !ocarinaDpadActive
                && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, event.getX(idx), event.getY(idx));
        }
    }

    // x, y are inside 'area'; the game wants them as fractions of the whole screen.
    private void sendTapLockOnAt(View area, float x, float y) {
        if (overlayView == null || overlayView.getWidth() <= 0 || overlayView.getHeight() <= 0) {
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
''', 'java-method')

rep('ma', '    private boolean leftStickEngaged = true;\n',
 '    private boolean leftStickEngaged = true;\n'
 '    // A quick tap on the left half locks on to a target (the stick only moves if the finger drags).\n'
 '    private int leftTapPointerId = MotionEvent.INVALID_POINTER_ID;\n'
 '    private float leftTapDownX, leftTapDownY;\n'
 '    private long leftTapDownTime;\n'
 '    private boolean leftTapMoved;\n', 'java-fields')

rep('ma', '''                    float downX = event.getX(actionIndex);
                    float downY = event.getY(actionIndex);
''', '''                    float downX = event.getX(actionIndex);
                    float downY = event.getY(actionIndex);
                    leftTapPointerId = event.getPointerId(actionIndex);
                    leftTapDownX = downX;
                    leftTapDownY = downY;
                    leftTapDownTime = System.currentTimeMillis();
                    leftTapMoved = false;
''', 'java-down')

rep('ma', '''                case MotionEvent.ACTION_MOVE: {
                    int idx = event.findPointerIndex(leftStickPointerId);
''', '''                case MotionEvent.ACTION_MOVE: {
                    int tapIdx = event.findPointerIndex(leftTapPointerId);
                    if (tapIdx >= 0 && Math.hypot(event.getX(tapIdx) - leftTapDownX, event.getY(tapIdx) - leftTapDownY)
                            > dpToPixels(12)) {
                        leftTapMoved = true;
                    }
                    int idx = event.findPointerIndex(leftStickPointerId);
''', 'java-move')

rep('ma', '''                case MotionEvent.ACTION_POINTER_UP:
                    if (event.getPointerId(event.getActionIndex()) == leftStickPointerId) {
                        releaseLeftStick();
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    releaseLeftStick();
                    return true;
''', '''                case MotionEvent.ACTION_POINTER_UP:
                    sendLeftTapLockOn(view, event);
                    if (event.getPointerId(event.getActionIndex()) == leftStickPointerId) {
                        releaseLeftStick();
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    sendLeftTapLockOn(view, event);
                    releaseLeftStick();
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    leftTapPointerId = MotionEvent.INVALID_POINTER_ID;
                    releaseLeftStick();
                    return true;
''', 'java-up')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: ตอนนี้แตะล็อกเป้าได้ทั้งจอ แล้ว push ให้ Actions build')
