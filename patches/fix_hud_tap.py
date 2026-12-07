import os, sys
FILES = {
 'h':  'soh/soh/Enhancements/TouchMenu/TouchMenu.h',
 'cpp':'soh/soh/Enhancements/TouchMenu/TouchMenu.cpp',
 'par':'soh/src/code/z_parameter.c',
 'kal':'soh/src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope_PAL.c',
}
for f in FILES.values():
    if not os.path.exists(f): sys.exit('!! ไม่เจอ %s กรุณารันในโฟลเดอร์ repo' % f)
def rd(p):
    raw=open(p,'rb').read().decode('utf-8'); return ('\r\n' in raw), raw.replace('\r\n','\n')
def wr(p,t,crlf):
    if crlf: t=t.replace('\n','\r\n')
    open(p,'wb').write(t.encode('utf-8'))
bad=[]
def rep(t,old,new,tag):
    if t.count(old)!=1:
        bad.append(tag); print('  !! หาจุดที่จะแก้ไม่เจอ:',tag,'(%d)'%t.count(old)); return t
    return t.replace(old,new)

crlf,t=rd(FILES['h'])
if 'TouchMenu_SetHudButton' in t: sys.exit('เคยแก้แล้ว')
t=rep(t,'bool TouchMenu_ConsumeTap(float* hx, float* hy);\n','''bool TouchMenu_ConsumeTap(float* hx, float* hy);

// The HUD buttons shown at the top of the pause screen (A = 0, B = 1, Start = 2). The HUD code reports where it drew
// each one (centre in 4:3 screen units, so it follows the HUD position settings); the pause menu asks which one a
// tap landed on. px/py are in the 2340x1080 reference pixels used by the pause menu touch code.
void TouchMenu_SetHudButton(int id, float centerX, float centerY, float alpha);
bool TouchMenu_HudButtonAt(float px, float py, int* id);
''','h')
wr(FILES['h'],t,crlf)

crlf,t=rd(FILES['cpp'])
t=rep(t,'extern "C" bool TouchMenu_ConsumeTap(float* hx, float* hy) {','''static std::atomic<float> sHudX[3] = { -9999.0f, -9999.0f, -9999.0f };
static std::atomic<float> sHudY[3] = { -9999.0f, -9999.0f, -9999.0f };
static std::atomic<float> sHudAlpha[3] = { 0.0f, 0.0f, 0.0f };

extern "C" void TouchMenu_SetHudButton(int id, float centerX, float centerY, float alpha) {
    if (id < 0 || id > 2) {
        return;
    }
    sHudX[id].store(centerX);
    sHudY[id].store(centerY);
    sHudAlpha[id].store(alpha);
}

extern "C" bool TouchMenu_HudButtonAt(float px, float py, int* id) {
    const float kReach = 85.0f; // pixels; a HUD button is about 135 px wide
    float best = kReach * kReach;
    int found = -1;
    for (int i = 0; i < 3; i++) {
        if (sHudAlpha[i].load() < 60.0f) {
            continue; // not shown (or faded out)
        }
        // 4:3 units -> reference pixels: 4.5 px per unit, the centre of the screen is x = 160
        float cx = 1170.0f + (sHudX[i].load() - 160.0f) * 4.5f;
        float cy = sHudY[i].load() * 4.5f;
        float dx = px - cx;
        float dy = py - cy;
        float d = dx * dx + dy * dy;
        if (d <= best) {
            best = d;
            found = i;
        }
    }
    if (found < 0) {
        return false;
    }
    *id = found;
    return true;
}

extern "C" bool TouchMenu_ConsumeTap(float* hx, float* hy) {''','cpp')
wr(FILES['cpp'],t,crlf)

crlf,t=rd(FILES['par'])
t=rep(t,'#include "soh/Enhancements/speedrun/Speedrun.h"\n','#include "soh/Enhancements/speedrun/Speedrun.h"\n#include "soh/Enhancements/TouchMenu/TouchMenu.h"\n','par-inc')
t=rep(t,'    OVERLAY_DISP = Gfx_TextureIA8(OVERLAY_DISP, gButtonBackgroundTex, BBtn_Size, BBtn_Size, PosX_BtnB, PosY_BtnB,\n',
'''    // THAI: remember where the B button is so the pause menu can be tapped there
    TouchMenu_SetHudButton(1, PosX_BtnB + BBtnScaled / 2.0f, PosY_BtnB + BBtnScaled / 2.0f, interfaceCtx->bAlpha);
    OVERLAY_DISP = Gfx_TextureIA8(OVERLAY_DISP, gButtonBackgroundTex, BBtn_Size, BBtn_Size, PosX_BtnB, PosY_BtnB,
''','par-B')
t=rep(t,'            gSPWideTextureRectangle(OVERLAY_DISP++, PosX_StartBtn << 2, PosY_StartBtn << 2,\n',
'''            // THAI: remember where the Start button is so the pause menu can be tapped there
            TouchMenu_SetHudButton(2, PosX_StartBtn + StartBTN_W_Scaled / 2.0f, PosY_StartBtn + StartBTN_H_Scaled / 2.0f,
                                   interfaceCtx->startAlpha);
            gSPWideTextureRectangle(OVERLAY_DISP++, PosX_StartBtn << 2, PosY_StartBtn << 2,
''','par-start')
t=rep(t,'            Interface_DrawActionButton(play, PosX_BtnA, PosY_BtnA);\n',
'''            // THAI: remember where the A button is so the pause menu can be tapped there
            TouchMenu_SetHudButton(0, PosX_BtnA + 23.0f, PosY_BtnA + 23.0f, interfaceCtx->aAlpha);
            Interface_DrawActionButton(play, PosX_BtnA, PosY_BtnA);
''','par-A')
wr(FILES['par'],t,crlf)

crlf,t=rd(FILES['kal'])
t=rep(t,'''    // Bottom name bar (map / page name on every page) = B, which opens the save prompt.
''','''    // The A / B / Start buttons of the HUD (wherever the HUD settings put them): A confirms, B opens the save
    // prompt, Start closes the pause menu.
    {
        int hudId;
        if (TouchMenu_HudButtonAt(px, py, &hudId)) {
            input->press.button |= (hudId == 0) ? BTN_A : (hudId == 1) ? BTN_B : BTN_START;
            return;
        }
    }

    // Bottom name bar (map / page name on every page) = B, which opens the save prompt.
''','kal')
wr(FILES['kal'],t,crlf)
if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ: %s'%bad)
print('ok')
