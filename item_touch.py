#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 item_touch.py
# เมนูไอเทม: แตะไอเทม แล้วแตะช่อง C-ซ้าย / C-ล่าง / C-ขวา / D-pad (ขึ้น ลง ซ้าย ขวา) บน HUD เพื่อวางไอเทม
import sys
FILES = {
 'tm': 'soh/soh/Enhancements/TouchMenu/TouchMenu.cpp',
 'th': 'soh/soh/Enhancements/TouchMenu/TouchMenu.h',
 'zp': 'soh/src/code/z_parameter.c',
 'kz': 'soh/src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope_PAL.c',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'TouchMenu_HudButtonPos' in data['tm']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# --- TouchMenu.cpp: ปุ่ม HUD เพิ่มเป็น 7 (A,B,Start,C-ซ้าย,C-ล่าง,C-ขวา,D-pad)
rep('tm', 'static std::atomic<float> sHudX[3] = { -9999.0f, -9999.0f, -9999.0f };\nstatic std::atomic<float> sHudY[3] = { -9999.0f, -9999.0f, -9999.0f };\nstatic std::atomic<float> sHudAlpha[3] = { 0.0f, 0.0f, 0.0f };',
 'static constexpr int kHudCount = 7;\nstatic std::atomic<float> sHudX[kHudCount] = {};\nstatic std::atomic<float> sHudY[kHudCount] = {};\nstatic std::atomic<float> sHudAlpha[kHudCount] = {};', 'arr')
rep('tm', 'if (id < 0 || id > 2) {', 'if (id < 0 || id >= kHudCount) {', 'bound')
rep('tm', '    for (int i = 0; i < 3; i++) {\n        if (sHudAlpha[i].load() < 60.0f) {', '    for (int i = 0; i < kHudCount; i++) {\n        if (sHudAlpha[i].load() < 60.0f) {', 'loop')
rep('tm', 'extern "C" bool TouchMenu_ConsumeTap(float* hx, float* hy) {',
 '''// Centre of a HUD button in the 2340x1080 reference pixels.
extern "C" bool TouchMenu_HudButtonPos(int id, float* px, float* py) {
    if (id < 0 || id >= kHudCount) {
        return false;
    }
    *px = 1170.0f + (sHudX[id].load() - 160.0f) * 4.5f;
    *py = sHudY[id].load() * 4.5f;
    return true;
}

extern "C" bool TouchMenu_ConsumeTap(float* hx, float* hy) {''', 'pos')
rep('th', 'bool TouchMenu_HudButtonAt(float px, float py, int* id);',
 '''bool TouchMenu_HudButtonAt(float px, float py, int* id);
// Ids 3-5 = C-left / C-down / C-right, 6 = the D-pad. Centre of a button in the same reference pixels.
bool TouchMenu_HudButtonPos(int id, float* px, float* py);''', 'hdr')

# --- z_parameter.c: รายงานตำแหน่ง C-ซ้าย/ล่าง/ขวา และ D-pad
for name, i, ident in (('Left', 1, 3), ('Down', 2, 4), ('Right', 3, 5)):
    o = '    gSPWideTextureRectangle(OVERLAY_DISP++, C_%s_BTN_Pos[0] << 2, C_%s_BTN_Pos[1] << 2,' % (name, name)
    n = ('    // THAI: remember where the C-%s button is so the pause menu can be tapped there\n'
         '    TouchMenu_SetHudButton(%d, C_%s_BTN_Pos[0] + R_ITEM_BTN_WIDTH(%d) / 2.0f,\n'
         '                           C_%s_BTN_Pos[1] + R_ITEM_BTN_WIDTH(%d) / 2.0f, 255.0f);\n') % (name.lower(), ident, name, i, name, i)
    rep('zp', o, n + o, 'C' + name)
rep('zp', '            gDPSetPrimColor(OVERLAY_DISP++, 0, 0, dPadColor.r, dPadColor.g, dPadColor.b, dpadAlpha);',
 '            // THAI: remember where the D-pad is so the pause menu can be tapped there\n'
 '            TouchMenu_SetHudButton(6, DpadPosX + 16.0f, DpadPosY + 16.0f, 255.0f);\n'
 '            gDPSetPrimColor(OVERLAY_DISP++, 0, 0, dPadColor.r, dPadColor.g, dPadColor.b, dpadAlpha);', 'dpad')

# --- kaleido: แตะช่อง C / D-pad = กดปุ่มนั้นบนหน้าไอเทม
rep('kz', '''        if (TouchMenu_HudButtonAt(px, py, &hudId)) {
            input->press.button |= (hudId == 0) ? BTN_A : (hudId == 1) ? BTN_B : BTN_START;
            return;
        }''', '''        if (TouchMenu_HudButtonAt(px, py, &hudId)) {
            if (hudId <= 2) {
                input->press.button |= (hudId == 0) ? BTN_A : (hudId == 1) ? BTN_B : BTN_START;
            } else if (pauseCtx->pageIndex == PAUSE_ITEM) {
                // Tap a C button / D-pad direction: same as pressing it with an item highlighted (assigns the item).
                if (hudId == 3) {
                    input->press.button |= BTN_CLEFT;
                } else if (hudId == 4) {
                    input->press.button |= BTN_CDOWN;
                } else if (hudId == 5) {
                    input->press.button |= BTN_CRIGHT;
                } else {
                    f32 cx, cy;
                    if (TouchMenu_HudButtonPos(6, &cx, &cy)) {
                        f32 dx = px - cx;
                        f32 dy = py - cy;
                        input->press.button |=
                            (fabsf(dx) > fabsf(dy)) ? ((dx < 0.0f) ? BTN_DLEFT : BTN_DRIGHT)
                                                    : ((dy < 0.0f) ? BTN_DUP : BTN_DDOWN);
                        // With "D-pad on pause menu" the D-pad only equips while C-up is held
                        input->cur.button |= BTN_CUP;
                    }
                }
            }
            return;
        }''', 'kaleido')

if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for k, p in FILES.items():
    s = data[k]
    if crlf[k]: s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('ok  แตะไอเทม แล้วแตะช่อง C / D-pad เพื่อวางไอเทมได้แล้ว')
