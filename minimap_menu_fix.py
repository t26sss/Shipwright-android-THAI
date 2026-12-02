#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 minimap_menu_fix.py
# แก้: ตอนเปิดเมนูตั้งค่า (ปุ่ม ≡) การแตะตรงตำแหน่งมินิแมพ (มุมซ้ายบน) ไปซ่อน HUD แทนที่จะกดเมนู
# ทำให้โซนแตะมินิแมพถูกซ่อนทันทีที่เมนูเปิด และกลับมาเมื่อเมนูปิด
import sys
P = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
try: raw = open(P, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % P)
crlf = '\r\n' in raw; s = raw.replace('\r\n', '\n')
if '!ocarinaDpadActive && !touchControlsMenuVisible' in s:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(o, n, tag):
    global s
    if s.count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, s.count(o)); return
    s = s.replace(o, n)

rep('        if (!touchEditMode && !ocarinaEditMode && !ocarinaDpadActive && overlayView.getWidth() > 0) {\n',
    '        if (!touchEditMode && !ocarinaEditMode && !ocarinaDpadActive && !touchControlsMenuVisible\n'
    '                && overlayView.getWidth() > 0) {\n', 'area')

rep('''            touchControlsMenuVisible = visible;
            applyTouchControlsVisibility();
''', '''            touchControlsMenuVisible = visible;
            applyTouchControlsVisibility();
            updateMinimapTapArea(); // hide the minimap tap area at once while the settings menu is open
''', 'menu-flag')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์' % len(bad))
open(P, 'wb').write((s.replace('\n', '\r\n') if crlf else s).encode('utf-8'))
print('เรียบร้อย: เปิดเมนูตั้งค่าแล้วแตะตรงมินิแมพจะกดเมนูได้ตามปกติ')
