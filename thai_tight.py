#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 thai_tight.py
# ตัวอักษรไทยในกล่องข้อความชิดกันขึ้นอีก 1 พิกเซล (จาก 1 เป็น 2) และเพิ่มแถบปรับในเมนู
# เกม > ปรับปรุง "ความชิดของตัวอักษรไทย: %d" (0-4 พิกเซล, ค่าเริ่มต้น 2)
import sys
F = {'m': 'soh/src/code/z_message_PAL.c',
     'e': 'soh/soh/SohGui/SohMenuEnhancements.cpp',
     't': 'soh/soh/SohGui/ThaiTable.inc'}
data = {}; crlf = {}
for k, p in F.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'ThaiLetterTight' in data['m']: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)
rep('m', 'msgCtx->textPosX += (character >> 8) - 0x84 - 1; // THAI: 1px tighter',
    'msgCtx->textPosX += (character >> 8) - 0x84 - CVarGetInteger(CVAR_ENHANCEMENT("ThaiLetterTight"), 2); // THAI: tighter', 'adv')
rep('e', '''    AddWidget(path, T("Models & Textures"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Disable LOD"), WIDGET_CVAR_CHECKBOX)''',
'''    AddWidget(path, T("Thai Letter Tightness: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("ThaiLetterTight"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(4).DefaultValue(2).Tooltip(
            T("How many pixels closer Thai letters are drawn in text boxes (0 = original spacing).")));
    AddWidget(path, T("Models & Textures"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Disable LOD"), WIDGET_CVAR_CHECKBOX)''', 'menu')
rep('t', '{ "Ingame Text Spacing: %d", "ระยะห่างข้อความในเกม: %d" },',
    '{ "Ingame Text Spacing: %d", "ระยะห่างข้อความในเกม: %d" },\n'
    '{ "Thai Letter Tightness: %d", "ความชิดของตัวอักษรไทย: %d" },\n'
    '{ "How many pixels closer Thai letters are drawn in text boxes (0 = original spacing).", "ตัวอักษรไทยในกล่องข้อความชิดกันขึ้นกี่พิกเซล (0 = ระยะเดิม)" },', 'tab')
if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for k, p in F.items():
    s = data[k]
    if crlf[k]: s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('ok  ตัวอักษรไทยชิดขึ้น และมีแถบปรับในเมนู')
