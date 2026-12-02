#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py และ tap_lockon_fix.py แล้ว: python3 tap_lockon_v3.py
#  1) แตะตรงที่ศัตรูกับ NPC/ป้ายอยู่ใกล้กัน จะเลือกศัตรูก่อน
#  2) เพิ่มสไลเดอร์ในเมนู "พื้นที่แตะล็อกเป้า" (5-30% ของความสูงจอ, ค่าเริ่มต้น 14%) ปรับได้โดยไม่ต้อง build ใหม่
import sys
FILES = {
 'ta': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
 'sm': 'soh/soh/SohGui/SohMenuSettings.cpp',
 'tt': 'soh/soh/SohGui/ThaiTable.inc',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'edgeLeft' not in data['ta']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon.py และ tap_lockon_fix.py  รันสองอันนั้นก่อน')
if 'TouchTapLockOnRadius' in data['ta']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

rep('ta', '#define CVAR_TOUCH_TAP_LOCKON CVAR_ENHANCEMENT("TouchTapLockOn")\n',
 '#define CVAR_TOUCH_TAP_LOCKON CVAR_ENHANCEMENT("TouchTapLockOn")\n'
 '#define CVAR_TOUCH_TAP_LOCKON_RADIUS CVAR_ENHANCEMENT("TouchTapLockOnRadius")\n', 'cvar')

rep('ta', 'static constexpr float LOCK_TAP_RADIUS = 0.14f;           // how far from the finger a target may be (screen heights)\n',
 'static constexpr float LOCK_HOSTILE_BIAS = 0.6f;         // enemies count as this much closer to the finger\n', 'const')

rep('ta', '    float bestDist = LOCK_TAP_RADIUS;\n',
 '    // How far from the finger a target may be, in screen heights (menu slider, percent).\n'
 '    const float radius = CLAMP(CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_RADIUS, 14), 5, 30) / 100.0f;\n'
 '    float bestScore = 1000.0f;\n', 'radius')

rep('ta', '''            if (dist < bestDist) {
                best = actor;
                bestDist = dist;
            }
''', '''            if (dist > radius) {
                continue;
            }
            // Enemies win over friendly actors that are about as close to the finger.
            const float score = (actor->flags & ACTOR_FLAG_HOSTILE) ? dist * LOCK_HOSTILE_BIAS : dist;
            if (score < bestScore) {
                best = actor;
                bestScore = score;
            }
''', 'pick')

rep('sm', '    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)',
 '''    AddWidget(path, T("Tap Lock-On Area: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnRadius"))
        .Options(IntSliderOptions().Min(5).Max(30).DefaultValue(14).ShowButtons(true).Format("").Tooltip(
            T("How far from your finger a target can be and still be locked on, as a percentage of the screen "
              "height. Higher is easier to hit, but a nearby target may be picked by mistake.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)''', 'menu')

rep('tt', '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n',
 '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n'
 '{ "Tap Lock-On Area: %d %%", "พื้นที่แตะล็อกเป้า: %d %%" },\n'
 '{ "How far from your finger a target can be and still be locked on, as a percentage of the screen height. Higher is easier to hit, but a nearby target may be picked by mistake.", '
 '"ระยะที่เป้าอยู่ห่างจากนิ้วได้แล้วยังล็อกติด (เป็น % ของความสูงจอ) ยิ่งมากยิ่งแตะง่าย แต่อาจล็อกโดนตัวที่อยู่ใกล้ๆ ผิดตัว" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: ศัตรูได้สิทธิ์ก่อน + มีสไลเดอร์ "พื้นที่แตะล็อกเป้า" ในเมนู')
