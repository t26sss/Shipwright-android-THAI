#!/usr/bin/env python3
# รันในโฟลเดอร์ ~/soh-931 : ปุ่ม A ตอนเลือกรูปดาบ = กลิ้งตามปกติ (ไม่ฟันดาบ)
F='soh/soh/Enhancements/TouchActions/TouchActions.cpp'
b=open(F,'rb').read().decode('utf-8'); nl='\r\n' if '\r\n' in b else '\n'; t=b.replace('\r\n','\n')
o='        if (slot >= 0 && slot <= 7) {\n            static const u16 cButtons[8]'
n='        // Slot 7 (the sword) only draws it: A stays A (roll), it must not become B (attack)\n        if (slot >= 0 && slot <= 6) {\n            static const u16 cButtons[8]'
if t.count(o)!=1: raise SystemExit('!! หาจุดแก้ไม่เจอ (อาจแก้แล้ว)')
open(F,'wb').write(t.replace(o,n).replace('\n',nl).encode('utf-8')); print('ok')
