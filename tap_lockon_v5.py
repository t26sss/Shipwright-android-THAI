#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py, tap_lockon_fix.py, tap_lockon_v3.py, tap_lockon_v4.py แล้ว:
#   python3 tap_lockon_v5.py
# ตอนเล็ง (บุคคลที่หนึ่ง) เมื่อเปิด "แตะเพื่อล็อกเป้า":
#  - การแตะ/ค้างที่อื่นบนจอ ไม่เล็งและไม่ยิงอีกต่อไป (เล็งด้วยการกดปุ่ม A/ปุ่มไอเทมค้างเท่านั้น)
#  - แตะเร็วๆ ที่อื่น = ล็อกเป้า (ใช้อีกนิ้วแตะระหว่างที่นิ้วหนึ่งกด A ค้างอยู่ได้)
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
if 'nativeConsumeLockResult' not in data['ma']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon_v4.py  รันตัวก่อนหน้าให้ครบก่อน')
if 'nativeIsTapLockOnEnabled' in data['ma']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp
rep('ta', '''extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeConsumeLockResult(JNIEnv*, jobject) {
    return sTapLockResult.exchange(0);
}
''', '''extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeConsumeLockResult(JNIEnv*, jobject) {
    return sTapLockResult.exchange(0);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsTapLockOnEnabled(JNIEnv*, jobject) {
    return TapLockOnEnabled() ? JNI_TRUE : JNI_FALSE;
}
''', 'jni')

# ------------------------------------------------------------------ MainActivity.java
rep('ma', '    public native int nativeConsumeLockResult();\n',
 '    public native int nativeConsumeLockResult();\n'
 '    public native boolean nativeIsTapLockOnEnabled();\n', 'java-native')

# 1) while aiming, touching the screen no longer holds the aim / fires when "tap to lock on" is on
rep('ma', '                            if (!itemSelectActive && !aimFromNavi) {\n',
 '                            if (!itemSelectActive && !aimFromNavi && !nativeIsTapLockOnEnabled()) {\n', 'java-hold')

# 2) quick taps lock on also while aiming (right half and left half)
rep('ma', '''        boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !mIsAiming && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, x, y);''', '''        boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, x, y);''', 'java-right-tap')

rep('ma', '''        boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 250 && !mIsAiming && !ocarinaDpadActive
                && !nativeIsGamePaused();''', '''        boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 250 && !ocarinaDpadActive
                && !nativeIsGamePaused();''', 'java-left-tap')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: ตอนเล็ง เล็งด้วยปุ่มเท่านั้น และแตะที่อื่นเพื่อล็อกเป้า')
