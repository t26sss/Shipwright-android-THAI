#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_title_tap.py
# 1) แตะข้ามโลโก้: เกมนี้ใช้ CustomLogoTitle แทน Title_Main (โค้ดแตะเดิมเลยไม่เคยถูกเรียก) -> ใส่ใน CustomLogoTitle.cpp
# 2) แตะหน้า PRESS START: ตัวรับปุ่ม Start อยู่ใน En_Mag (โลโก้ Zelda)
import sys
FS = {'lg': 'soh/soh/Enhancements/cosmetics/CustomLogoTitle.cpp',
      'mg': 'soh/src/overlays/actors/ovl_En_Mag/z_en_mag.c'}
data = {}; crlf = {}
for k, p in FS.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
msgs = []; bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return False
    data[k] = data[k].replace(o, n); return True

if 'TouchMenu_ConsumeTap' in data['lg']: msgs.append('ข้าม: โลโก้มีตัวรับแตะแล้ว')
else:
    rep('lg', '#include "soh/cvar_prefixes.h"\n', '#include "soh/cvar_prefixes.h"\n#include "soh/Enhancements/TouchMenu/TouchMenu.h"\n', 'lg-inc')
    rep('lg', '''    if (CHECK_BTN_ANY(titleContext->state.input->press.button, BTN_A | BTN_B | BTN_START)) {
        // Force''', '''    // THAI: tapping the screen skips the logo too
    bool touchSkip = false;
    {
        float touchHx, touchHy;
        TouchMenu_MarkActive();
        touchSkip = TouchMenu_ConsumeTap(&touchHx, &touchHy);
    }

    if (touchSkip || CHECK_BTN_ANY(titleContext->state.input->press.button, BTN_A | BTN_B | BTN_START)) {
        // Force''', 'lg-skip')
    msgs.append('ok  แตะข้ามโลโก้')

if 'TouchMenu_ConsumeTap' in data['mg']: msgs.append('ข้าม: En_Mag มีตัวรับแตะแล้ว')
else:
    a = '#include <string.h>\n'
    b = '    if (gSaveContext.fileNum != 0xFEDC) {\n        if (this->globalState < MAG_STATE_DISPLAY) {'
    if rep('mg', a, a + '#include "soh/Enhancements/TouchMenu/TouchMenu.h"\n', 'mg-inc') and rep('mg', b, '''    // THAI: tap the screen on the PRESS START title to press Start.
    {
        float touchHx, touchHy;
        TouchMenu_MarkActive();
        if (TouchMenu_ConsumeTap(&touchHx, &touchHy)) {
            play->state.input[0].press.button |= BTN_START;
        }
    }

''' + b, 'mg-tap'):
        msgs.append('ok  แตะหน้า PRESS START')
if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for k, p in FS.items():
    s = data[k]
    if crlf[k]: s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('\n'.join(msgs))
