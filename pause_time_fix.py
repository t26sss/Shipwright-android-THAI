# -*- coding: utf-8 -*-
# แพตช์: ตอนเปิดหน้ารายการไอเทม (กล่องไอเทม) หรือแผนที่ใหญ่ เวลาในเกมยังเดินอยู่
# (นาฬิกาเวลากลางวัน/กลางคืน, ท้องฟ้า, แสงสิ่งแวดล้อม) -> ทำให้หยุดนิ่งเหมือนตอนเปิดเมนูพักเกม
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python pause_time_fix.py
import sys

P = 'soh/src/code/z_kankyo.c'
try:
    raw = open(P, 'rb').read().decode('utf-8')
except OSError:
    sys.exit('!! ไม่พบ ' + P + ' (ต้องรันในโฟลเดอร์ repo)')
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')

if 'TouchActions_ItemPageOpen' in t:
    sys.exit('เคยแก้แล้ว')

inc = '#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"\n'
old = '    if (pauseCtx->state == 0) {\n        if ((play->pauseCtx.state == 0) && (play->pauseCtx.debugState == 0)) {\n'
if t.count(inc) != 1 or t.count(old) != 1:
    sys.exit('!! หาจุดแก้ใน z_kankyo.c ไม่เจอ')

t = t.replace(inc, inc + '\n// THAI: the item list page and the big map pause the game without opening the pause menu\n'
              'extern int TouchActions_ItemPageOpen(void);\nextern int TouchActions_MinimapBigOpen(void);\n', 1)
t = t.replace(old, '    // THAI: also stop the day clock / sky / environment while the item list page or big map is open\n'
              '    if (pauseCtx->state == 0 && !TouchActions_ItemPageOpen() && !TouchActions_MinimapBigOpen()) {\n'
              '        if ((play->pauseCtx.state == 0) && (play->pauseCtx.debugState == 0)) {\n', 1)
if crlf:
    t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('ok')
