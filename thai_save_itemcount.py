# -*- coding: utf-8 -*-
# แพตช์: เมนูเซฟที่ดีขึ้น (BetterSaveMenu) + ข้อความนับไอเทม (InjectItemCounts) เป็นภาษาไทย
# - เลือกภาษาไทย  -> ข้อความไทย
# - ภาษาอื่น (อังกฤษ/เยอรมัน/ฝรั่งเศส) -> เหมือนเดิมทุกอย่าง
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python thai_save_itemcount.py
import re
import sys

FILES = {
    'msgviewer': 'soh/soh/Enhancements/debugger/MessageViewer.cpp',
    'msgpal': 'soh/src/code/z_message_PAL.c',
    'save': 'soh/soh/Enhancements/QoL/BetterSaveMenu.cpp',
    'count': 'soh/soh/Enhancements/Items/InjectItemCounts.cpp',
}


def load(path):
    raw = open(path, 'rb').read().decode('utf-8')
    return raw, ('\r\n' in raw), raw.replace('\r\n', '\n')


def save(path, text, crlf):
    if crlf:
        text = text.replace('\n', '\r\n')
    open(path, 'wb').write(text.encode('utf-8'))


def die(msg):
    print('!! ' + msg)
    sys.exit(1)


# ---------------------------------------------------------------- 1) MessageViewer.cpp
# ตัวสร้างข้อความไทย (ใช้ตัวแปลง UTF-8 -> โค้ดฟอนต์ไทยที่มีอยู่แล้ว)
NEW_VIEWER = r'''
// THAI: builds a message in the Thai (JPN-format, 16-bit codes) encoding from a template. Used by the Thai versions of
// the better save menu and the item count messages. Text is UTF-8 Thai, "\n" is a new line and {tokens} are control codes:
//   {w}{r}{g}{b}{l}{p}{y}{k} = text color   {q} {/q} = quick text on/off   {box} = new text box
//   {c2} {c3} = two / three choices         {item:N} = item icon          {fade:N} = close after N frames
size_t Thai_TemplateToMessageBuf(const std::string& tpl, char* buffer, size_t maxSize) {
    static const char colorKeys[] = "wrgblpyk";
    std::vector<uint16_t> codes;
    std::string text;
    auto flushText = [&]() {
        if (text.empty()) {
            return;
        }
        std::vector<char> tmp(text.size() * 8 + 16);
        size_t bytes = Thai_Utf8ToMessageBuf(text, tmp.data(), tmp.size());
        for (size_t i = 0; i + 1 < bytes; i += 2) {
            uint16_t code;
            memcpy(&code, &tmp[i], sizeof(code));
            if (code == 0x8170) { // drop the end-of-message code of the helper
                break;
            }
            codes.push_back(code);
        }
        text.clear();
    };

    size_t pos = 0;
    while (pos < tpl.size()) {
        size_t end = (tpl[pos] == '{') ? tpl.find('}', pos) : std::string::npos;
        if (end == std::string::npos) {
            text += tpl[pos++];
            continue;
        }
        flushText();
        std::string tok = tpl.substr(pos + 1, end - pos - 1);
        pos = end + 1;
        if (tok.size() == 1 && strchr(colorKeys, tok[0]) != nullptr) {
            codes.push_back(0x000B);
            codes.push_back(static_cast<uint16_t>(0x0C00 | (strchr(colorKeys, tok[0]) - colorKeys)));
        } else if (tok == "q") {
            codes.push_back(0x8189);
        } else if (tok == "/q") {
            codes.push_back(0x818A);
        } else if (tok == "box") {
            codes.push_back(0x81A5);
        } else if (tok == "c2") {
            codes.push_back(0x81BC);
        } else if (tok == "c3") {
            codes.push_back(0x81B8);
        } else if (tok.compare(0, 5, "item:") == 0) {
            codes.push_back(0x819A);
            codes.push_back(static_cast<uint16_t>(atoi(tok.c_str() + 5)));
        } else if (tok.compare(0, 5, "fade:") == 0) {
            codes.push_back(0x819E);
            codes.push_back(static_cast<uint16_t>(atoi(tok.c_str() + 5)));
        }
    }
    flushText();
    codes.push_back(0x8170); // end of message

    memset(buffer, 0, maxSize);
    size_t bytes = std::min(codes.size() * sizeof(uint16_t), maxSize & ~static_cast<size_t>(1));
    memcpy(buffer, codes.data(), bytes);
    return bytes;
}

extern "C" uint8_t gThaiCustomMessage;

// THAI: when the language is Thai, loads the Thai version of a custom message into the message font and returns true.
// Returns false in every other language (the caller then loads the normal English/German/French message).
bool Thai_LoadCustomMessage(const std::string& tpl, TextBoxType type, TextBoxPosition pos) {
    if (!gThaiMode || gSaveContext.language != LANGUAGE_JPN || gPlayState == nullptr) {
        return false;
    }
    MessageContext* msgCtx = &gPlayState->msgCtx;
    Font* font = &msgCtx->font;
    font->charTexBuf[0] = static_cast<uint8_t>((type << 4) | pos);
    size_t len = Thai_TemplateToMessageBuf(tpl, font->msgBuf, sizeof(font->msgBuf));
    msgCtx->msgLength = font->msgLength = static_cast<u32>(len);
    gThaiCustomMessage = 1; // tells Message_OpenText to keep the Thai text engine for this message
    return true;
}
'''


def patch_viewer():
    p = FILES['msgviewer']
    raw, crlf, t = load(p)
    if 'Thai_TemplateToMessageBuf' in t:
        return 'MessageViewer.cpp: เคยแก้แล้ว'
    m = re.search(r'static size_t Thai_Utf8ToMessageBuf\(.*?\n}\n', t, re.S)
    if not m:
        die('MessageViewer.cpp: ไม่พบฟังก์ชัน Thai_Utf8ToMessageBuf')
    t = t[:m.end()] + NEW_VIEWER + t[m.end():]
    if '#include <cstring>' not in t:
        t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cstring>\n', 1)
    save(p, t, crlf)
    return 'MessageViewer.cpp: ok'


# ---------------------------------------------------------------- 2) z_message_PAL.c
def patch_msgpal():
    p = FILES['msgpal']
    raw, crlf, t = load(p)
    if 'gThaiCustomMessage' in t:
        return 'z_message_PAL.c: เคยแก้แล้ว'
    a = 'u8 gThaiMode = 0;\n'
    if a not in t:
        die('z_message_PAL.c: ไม่พบ "u8 gThaiMode = 0;"')
    t = t.replace(
        a, a + 'u8 gThaiCustomMessage = 0; // THAI: set when a custom message was already built in Thai '
        '(Thai_LoadCustomMessage)\n', 1)
    b = ('    if (!loadFromMessageTable) {\n'
         '        osSyncPrintf("Found custom message");\n'
         '        if (gSaveContext.language == LANGUAGE_JPN) {\n')
    if t.count(b) != 1:
        die('z_message_PAL.c: ไม่พบจุดแก้ใน Message_OpenText (!loadFromMessageTable)')
    c = ('    if (!loadFromMessageTable) {\n'
         '        osSyncPrintf("Found custom message");\n'
         '        // THAI: a custom message that was already built in Thai keeps the Thai (JPN) text engine\n'
         '        u8 thaiCustom = gThaiCustomMessage;\n'
         '        gThaiCustomMessage = 0;\n'
         '        if (gSaveContext.language == LANGUAGE_JPN && !thaiCustom) {\n')
    t = t.replace(b, c, 1)
    save(p, t, crlf)
    return 'z_message_PAL.c: ok'


# ---------------------------------------------------------------- 3) BetterSaveMenu.cpp
THAI_SAVE = '''// THAI: Thai versions of the messages above (used when the language is Thai)
static const std::string thaiSaveMsg = "{q}ต้องการเซฟหรือไม่?\\n{c2}{g}ใช่\\nไม่{w}{/q}";
static const std::string thaiContinueOverworldMsg = "{q}เล่นต่อหรือไม่?\\n{c2}{g}เล่นต่อ\\nรีเซ็ตไปจุดเกิด{w}{/q}";
static const std::string thaiContinueDungeonMsg = "{q}{c3}{g}เล่นต่อ\\nรีเซ็ต\\nรีเซ็ตไปจุดเกิด{w}{/q}";
bool Thai_LoadCustomMessage(const std::string& tpl, TextBoxType type, TextBoxPosition pos);

'''


def add_thai_branch(t, name, var, label):
    pat = re.compile(r'^([ \t]*)' + re.escape(name) + r'\.LoadIntoFont\(\);', re.M)
    ms = pat.findall(t)
    if len(ms) != 1:
        die('BetterSaveMenu.cpp: ไม่พบ ' + name + '.LoadIntoFont() (พบ %d)' % len(ms))
    def rep(m):
        i = m.group(1)
        return (i + 'if (Thai_LoadCustomMessage(' + var + ', TEXTBOX_TYPE_BLUE, TEXTBOX_POS_BOTTOM)) {\n' +
                i + '    *loadFromMessageTable = false;\n' +
                i + '    return;\n' +
                i + '}\n' +
                i + name + '.LoadIntoFont();')
    return pat.sub(rep, t, count=1)


def patch_save():
    p = FILES['save']
    raw, crlf, t = load(p)
    if 'Thai_LoadCustomMessage' in t:
        return 'BetterSaveMenu.cpp: เคยแก้แล้ว'
    a = 'extern "C" uint8_t Randomizer_GetSettingValue(RandomizerSettingKey randoSettingKey);\n'
    if a not in t:
        die('BetterSaveMenu.cpp: ไม่พบจุดวางข้อความไทย')
    t = t.replace(a, THAI_SAVE + a, 1)
    t = add_thai_branch(t, 'saveMsg', 'thaiSaveMsg', 'save')
    t = add_thai_branch(t, 'continueOverworldMsg', 'thaiContinueOverworldMsg', 'overworld')
    t = add_thai_branch(t, 'continueDungeonMsg', 'thaiContinueDungeonMsg', 'dungeon')
    save(p, t, crlf)
    return 'BetterSaveMenu.cpp: ok'


# ---------------------------------------------------------------- 4) InjectItemCounts.cpp
THAI_GS = '''    // THAI: Thai text when the language is Thai (other languages are unchanged)
    {
        std::string thai = "{item:" + std::to_string(static_cast<int>(ITEM_SKULL_TOKEN)) +
                           "}ได้รับ{r}เหรียญสกัลทูลาทอง{w}!\\nสะสมได้ทั้งหมด {r}" +
                           std::to_string(static_cast<int>(static_cast<uint8_t>(gsCount))) + "{w} เหรียญ";
        if (CVarGetInteger(CVAR_ENHANCEMENT("SkulltulaFreeze"), 0) != 0 &&
            !(IS_RANDO && RAND_GET_OPTION(RSK_SHUFFLE_TOKENS))) {
            thai += "{fade:60}";
        }
        if (Thai_LoadCustomMessage(thai, TEXTBOX_TYPE_BLUE, TEXTBOX_POS_BOTTOM)) {
            *loadFromMessageTable = false;
            return;
        }
    }
'''

THAI_HC = '''    // THAI: Thai text when the language is Thai (other languages are unchanged)
    {
        std::string thai = "{item:" + std::to_string(static_cast<int>(ITEM_HEART_CONTAINER)) +
                           "}ได้รับ{r}หัวใจเสริม{w}!\\nสะสมได้ทั้งหมด {r}" +
                           std::to_string(gSaveContext.ship.stats.heartContainers + 1) + "{w} ดวง";
        if (Thai_LoadCustomMessage(thai, TEXTBOX_TYPE_BLACK, TEXTBOX_POS_BOTTOM)) {
            *loadFromMessageTable = false;
            return;
        }
    }
'''

THAI_HP = '''    // THAI: Thai text when the language is Thai (other languages are unchanged)
    {
        std::string thai = "{item:" + std::to_string(static_cast<int>(ITEM_HEART_PIECE)) +
                           "}ได้รับ{r}ชิ้นส่วนหัวใจ{w}!\\nสะสมได้ทั้งหมด {r}" +
                           std::to_string(gSaveContext.ship.stats.heartPieces + 1) + "{w} ชิ้น";
        if (Thai_LoadCustomMessage(thai, TEXTBOX_TYPE_BLUE, TEXTBOX_POS_BOTTOM)) {
            *loadFromMessageTable = false;
            return;
        }
    }
'''


def insert_before(t, anchor, block, what):
    if t.count(anchor) != 1:
        die('InjectItemCounts.cpp: ไม่พบจุดแก้ของ ' + what + ' (พบ %d)' % t.count(anchor))
    return t.replace(anchor, block + anchor, 1)


def patch_count():
    p = FILES['count']
    raw, crlf, t = load(p)
    if 'Thai_LoadCustomMessage' in t:
        return 'InjectItemCounts.cpp: เคยแก้แล้ว'
    a = '#include "variables.h"\n}\n'
    if t.count(a) != 1:
        die('InjectItemCounts.cpp: ไม่พบจุดวาง declaration')
    t = t.replace(
        a, a + '\n// THAI: defined in MessageViewer.cpp\n'
        'bool Thai_LoadCustomMessage(const std::string& tpl, TextBoxType type, TextBoxPosition pos);\n', 1)
    t = insert_before(t, '    msg.InsertNumber(static_cast<uint8_t>(gsCount));\n', THAI_GS, 'Gold Skulltula')
    t = insert_before(t, '    msg.AutoFormat(ITEM_HEART_CONTAINER);\n', THAI_HC, 'Heart Container')
    t = insert_before(t, '    msg.AutoFormat(ITEM_HEART_PIECE);\n', THAI_HP, 'Heart Piece')
    save(p, t, crlf)
    return 'InjectItemCounts.cpp: ok'


if __name__ == '__main__':
    for key in FILES.values():
        try:
            open(key, 'rb').close()
        except OSError:
            die('ไม่พบไฟล์ ' + key + ' (ต้องรันในโฟลเดอร์ repo)')
    # แต่ละไฟล์ตรวจจุดแก้ก่อนเขียนเอง และข้ามถ้าเคยแก้แล้ว จึงรันซ้ำได้
    for fn in (patch_viewer, patch_msgpal, patch_save, patch_count):
        print(fn())
    print('เสร็จ')
