#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 achievements_fishing.py
# ต่อสาย "จับปลาได้" จากโค้ดตกปลาของเกมเข้าระบบ achievement (เควส 38, 39, 40)
# ต้องรัน apply_achievements.py (ชุดใหม่) ก่อน เพราะฟังก์ชันรับสายอยู่ใน Achievements.cpp
import sys
P = 'soh/src/overlays/actors/ovl_Fishing/z_fishing.c'
try: raw = open(P, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % P)
crlf = '\r\n' in raw; t = raw.replace('\r\n', '\n')
if 'Achievements_OnFishCaught' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
a1 = '#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"\n'
a2 = '''                                if (play->msgCtx.choiceIndex == 0) {
                                    if (sFishOnHandLength == 0.0f) {
                                        sFishOnHandLength = this->fishLength;'''
for a in (a1, a2):
    if t.count(a) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (%d): %s' % (t.count(a), a[:60]))
t = t.replace(a1, a1 + 'extern void Achievements_OnFishCaught(s16 isLoach, f32 length);\n', 1)
t = t.replace(a2, a2.replace('                                    if (sFishOnHandLength == 0.0f) {',
  '                                    Achievements_OnFishCaught(this->isLoach, this->fishLength);\n                                    if (sFishOnHandLength == 0.0f) {', 1), 1)
if crlf: t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('เสร็จแล้ว: จับปลาแล้วกด "เก็บ" จะปลดล็อกเควส 38 / 39 / 40')
