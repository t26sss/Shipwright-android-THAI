#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_pause_slots.py
# สาเหตุที่แตะวางไอเทมในเมนูพักเกมไม่ได้: จุดแตะไอคอนไอเทม (ปุ่มโปร่งใสบนจอ) ทับตำแหน่ง C / D-pad ไว้
# แล้วดักการแตะไปเลือกไอเทมแทนที่จะส่งให้เมนู -> ตอนเมนูเปิดให้ส่งการแตะต่อไปให้เกม
import sys
J = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
try: raw = open(J, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % J)
crlf = '\r\n' in raw; t = raw.replace('\r\n', '\n')
if 'forward taps to the game menus' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
o = '''            b.setOnTouchListener(null);
            b.setOnClickListener(v -> selectItemSlot(selectedItemSlot == slot ? -1 : slot));'''
n = '''            // While a game menu / the pause menu is open, forward taps to the game menus instead of selecting an item
            // (these transparent buttons sit right over the HUD's C / D-pad icons).
            b.setOnTouchListener((v, event) -> {
                if (isGameMenuTapActive()) {
                    handleGameMenuTap(event);
                    return true;
                }
                return false;
            });
            b.setOnClickListener(v -> selectItemSlot(selectedItemSlot == slot ? -1 : slot));'''
if t.count(o) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (%d)' % t.count(o))
t = t.replace(o, n)
open(J, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))
print('ok  เมนูพักเกมแตะช่อง C / D-pad ได้แล้ว')
