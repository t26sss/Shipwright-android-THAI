#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_equip_thai.py
# ข้อความ "ได้ดาบโคคิริ / โล่ / ชุด" + คำถาม "Would you like to equip it now?" ที่เป็นภาษาอังกฤษ:
# ตัวเลือก AskToEquip ดึงข้อความอังกฤษมาเอง -> โหมดไทยให้ใช้ข้อความไทยจากตาราง แล้วต่อท้ายด้วยคำถามภาษาไทย
# (รหัสตัวอักษรชุดนี้ตรงกับไฟล์ ThaiAll_Tha_Lang4.o2r)
import sys
F = 'soh/src/code/z_message_PAL.c'
try: raw = open(F, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % F)
crlf = '\r\n' in raw; t = raw.replace('\r\n', '\n')
if 'Thai equip prompt' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
o = '''        msgCtx->msgLength = font->msgLength = GetEquipNowMessage(font->msgBuf, font->msgOffset, sizeof(font->msgBuf));
    } else {'''
n = '''        if (gThaiMode) {
            // THAI: Thai text from the table, then the "equip it now?" question in Thai (instead of the English one)
            static const u16 sThaiEquipPrompt[] = {
                0x81A5, // new text box
                0x8E65, 0x8C6F, 0x8B41, 0x8D5B, 0x8B52, 0x8C4A, 0x8DAE, 0x8B4A, 0x8DD7, 0x8C46, 0x8DBE, 0x8E57, 0x8C6F,
                0x8F43, 0x8F4C, 0x8A42, 0x8D98, 0x8D88, 0x8C47, 0x8EA8, 0x8DD7, // ต้องการสวมใส่ตอนนี้เลยไหม
                0x8C41,                                                       // ?
                0x000A, 0x81BC, 0x000B, 0x0C02,                               // two choices, green
                0x8C46, 0x8F6B,                                               // ใช่
                0x000A, 0x8C47, 0x8DE6, 0x8C46, 0x8F6B,                       // ไม่ใช่
                0x000B, 0x0C00, 0x8170,
            };
            Message_FindMessageJPN(play, textId);
            font->msgLength = (u32)font->msgLength;
            memcpy(font->msgBuf, (char*)font->msgOffset, font->msgLength);
            {
                s32 words = (s32)(font->msgLength / 2);
                s32 end = words - 1;
                while (end > 0 && font->msgBufWide[end] != 0x8170) {
                    end--;
                }
                if (end > 0 && end + (s32)ARRAY_COUNT(sThaiEquipPrompt) < ARRAY_COUNT(font->msgBufWide)) {
                    memcpy(&font->msgBufWide[end], sThaiEquipPrompt, sizeof(sThaiEquipPrompt));
                    font->msgLength = (end + ARRAY_COUNT(sThaiEquipPrompt)) * 2;
                }
            }
            msgCtx->msgLength = font->msgLength;
        } else {
            msgCtx->msgLength = font->msgLength = GetEquipNowMessage(font->msgBuf, font->msgOffset, sizeof(font->msgBuf));
        }
    } else {'''
if t.count(o) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (%d)' % t.count(o))
# the English lookup before it must be skipped in Thai mode
o2 = '''        // NTSC TODO: Translate EquipNow Message
        Message_FindMessage(play, textId);
        if (gSaveContext.language == LANGUAGE_JPN) {'''
n2 = '''        // NTSC TODO: Translate EquipNow Message
        if (!gThaiMode) {
            Message_FindMessage(play, textId);
        }
        if (gSaveContext.language == LANGUAGE_JPN && !gThaiMode) {'''
if t.count(o2) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (2)')
t = t.replace(o, n).replace(o2, n2)
open(F, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))
print('ok  ข้อความสวมใส่ของดาบ/โล่/ชุด เป็นภาษาไทยแล้ว')
