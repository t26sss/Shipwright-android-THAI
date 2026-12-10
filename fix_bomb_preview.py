#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_bomb_preview.py
# แก้ให้โมเดลระเบิดในมือขึ้นตอนเลือกระเบิด (มือว่างมีค่า -1 ด้วย ไม่ใช่แค่ 0)
import sys
p = 'soh/src/overlays/actors/ovl_player_actor/z_player.c'
try: raw = open(p, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')
old = 'if (!(this->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) && this->heldItemAction == PLAYER_IA_NONE) {'
new = 'if (!(this->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) && this->heldItemAction <= PLAYER_IA_NONE) {'
if t.count(new) == 1: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
if t.count(old) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (ต้องรัน fix_bean_bomb_hold.py ก่อน)')
t = t.replace(old, new)
open(p, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))
print('เรียบร้อย')
