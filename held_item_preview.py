# -*- coding: utf-8 -*-
# เพิ่มตัวช่วยปรับไอเทมในมือ: "ให้ลิงก์ยืนนิ่งและซูมไปที่มือ"
#  - ติ๊กในเมนู Touch Controls (หัวข้อ Held Item Position) -> ลิงก์หยุดนิ่ง (ไม่ขยับ ไม่โดนตี) กล้องซูมเข้าไปที่ไอเทมในมือ
#  - ปรับ ระยะซูม / มุมมองรอบตัวลิงก์ / มุมก้ม-เงย ได้ด้วยแถบเลื่อน
#  - ปิดเมนูแล้วดูภาพเต็มได้ (ค่าที่ติ๊กยังอยู่) และจะปิดเองเมื่อเปลี่ยนพื้นที่
# ต้องรัน held_item_rotation.py ก่อนหรือหลังก็ได้ ไม่เกี่ยวกัน
# วิธีใช้: รันในโฟลเดอร์ repo   python held_item_preview.py
import os
import sys


def load(path):
    if not os.path.exists(path):
        sys.exit('!! ไม่พบไฟล์ ' + path + ' (ต้องรันในโฟลเดอร์ repo)')
    raw = open(path, 'rb').read().decode('utf-8')
    return ('\r\n' in raw), raw.replace('\r\n', '\n')


def save(path, crlf, t):
    if crlf:
        t = t.replace('\n', '\r\n')
    open(path, 'wb').write(t.encode('utf-8'))


def edit(path, marker, pairs):
    crlf, t = load(path)
    if marker in t:
        print('เคยแก้แล้ว:', path)
        return
    for old, new in pairs:
        if t.count(old) != 1:
            sys.exit('!! หาจุดแก้ใน %s ไม่เจอ (พบ %d):\n%s' % (path, t.count(old), old[:140]))
        t = t.replace(old, new, 1)
    save(path, crlf, t)
    print('ok:', path)


CV = 'gEnhancements.TouchHeldAdj.'

# ---------------------------------------------------------------- z_player_lib.c
LIB_FUNCS = '''static s32 sTouchHeldLastIndex = -1;

// THAI (temporary tuning tool): "Freeze Link and zoom to hand" (Touch Controls menu).
// The held model records where it was drawn; while the option is on, Link stops updating and the camera looks at it.
static Vec3f sTouchHeldWorldPos;
static s16 sTouchHeldPlayerYaw;
static u32 sTouchHeldFrame;
static PlayState* sTouchHeldPlay = NULL;

s32 Player_TouchHeldPreviewActive(void) {
    if (sTouchHeldPlay == NULL || !CVarGetInteger("%(cv)sPreview", 0)) {
        return 0;
    }
    // the held model must have been drawn very recently (not put away, no cutscene...)
    return (u32)(sTouchHeldPlay->gameplayFrames - sTouchHeldFrame) <= 3;
}

void Player_TouchHeldPreviewReset(void) {
    CVarSetInteger("%(cv)sPreview", 0);
}

// Fills the camera eye / at for the close-up. Returns 0 when the close-up is not active.
s32 Player_TouchHeldPreviewView(Vec3f* eye, Vec3f* at) {
    if (!Player_TouchHeldPreviewActive()) {
        return 0;
    }
    f32 dist = (f32)CVarGetInteger("%(cv)sPreviewDist", 60);
    s16 yaw = sTouchHeldPlayerYaw + (s16)(CVarGetInteger("%(cv)sPreviewAngle", 0) * 0x10000 / 360);
    s16 pitch = (s16)(CVarGetInteger("%(cv)sPreviewTilt", 10) * 0x10000 / 360);

    *at = sTouchHeldWorldPos;
    eye->x = at->x + dist * Math_CosS(pitch) * Math_SinS(yaw);
    eye->y = at->y + dist * Math_SinS(pitch);
    eye->z = at->z + dist * Math_CosS(pitch) * Math_CosS(yaw);
    return 1;
}
''' % {'cv': CV}

LIB_DRAW_OLD = '''            Matrix_Get(&sTouchHeldMtx);
            sTouchHeldGid = touchHeldGid;
'''
LIB_DRAW_NEW = '''            Matrix_Get(&sTouchHeldMtx);
            {
                // THAI: remember where the held model is (for the "freeze Link and zoom to hand" tuning option)
                Vec3f touchHeldOrigin = { 0.0f, 0.0f, 0.0f };
                Matrix_MultVec3f(&touchHeldOrigin, &sTouchHeldWorldPos);
                sTouchHeldPlayerYaw = this->actor.shape.rot.y;
                sTouchHeldFrame = play->gameplayFrames;
                sTouchHeldPlay = play;
            }
            sTouchHeldGid = touchHeldGid;
'''

# ---------------------------------------------------------------- z_camera.c
CAM_EXT_OLD = 'extern void TouchActions_ConsumeCameraDelta(f32* camX, f32* camY);\n'
CAM_EXT_NEW = CAM_EXT_OLD + 'extern s32 Player_TouchHeldPreviewView(Vec3f* eye, Vec3f* at);\n'
CAM_OLD = '''    camera->play->view.fovy = viewFov;
    func_800AA358(&camera->play->view, &viewEye, &viewAt, &viewUp);
'''
CAM_NEW = '''#ifdef __ANDROID__
    {
        // THAI: close-up of the held item while the "freeze Link and zoom to hand" tuning option is on
        Vec3f thaiEye, thaiAt;
        if ((camera->status == CAM_STAT_ACTIVE) && Player_TouchHeldPreviewView(&thaiEye, &thaiAt)) {
            VecSph thaiAngle;
            viewEye = thaiEye;
            viewAt = thaiAt;
            OLib_Vec3fDiffToVecSphGeo(&thaiAngle, &viewEye, &viewAt);
            Camera_CalcUpFromPitchYawRoll(&viewUp, thaiAngle.pitch, thaiAngle.yaw, 0);
        }
    }
#endif
''' + CAM_OLD

# ---------------------------------------------------------------- z_player.c
PL_EXT_OLD = 's32 Player_TouchHeldModelGid(Player* this);\n'
PL_EXT_NEW = (PL_EXT_OLD + 's32 Player_TouchHeldPreviewActive(void);\n' +
              'void Player_TouchHeldPreviewReset(void);\n')
PL_UPD_OLD = '''    Input input;

    if (Player_UpdateNoclip(this, play)) {
'''
PL_UPD_NEW = '''    Input input;

#ifdef __ANDROID__
    // THAI: tuning tool - Link stands still while his held item is being adjusted (Touch Controls menu)
    if (Player_TouchHeldPreviewActive()) {
        return;
    }
#endif

    if (Player_UpdateNoclip(this, play)) {
'''
PL_INIT_OLD = 'void Player_Init(Actor* thisx, PlayState* play2) {\n'
PL_INIT_NEW = PL_INIT_OLD + '''#ifdef __ANDROID__
    Player_TouchHeldPreviewReset(); // THAI: the freeze option never survives a new area
#endif
'''

# ---------------------------------------------------------------- SohMenuSettings.cpp
def slider(label, cvar, lo, hi, default, tip):
    return '''    AddWidget(path, T("%s: %%d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.%s"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(%d).Max(%d).DefaultValue(%d).ShowButtons(true).Format("").Tooltip(
            T("%s")));
''' % (label, cvar, lo, hi, default, tip)

TIP_CHECK = ('Keeps Link standing still and zooms the camera in on the item in his hand, so it is easier to adjust. '
             'Close this menu to see it fully. It turns itself off when you change area.')
TIP_DIST = 'How far the camera is from the item. Smaller = closer.'
TIP_ANGLE = 'Moves the camera around Link. 0 = in front of Link, 180 = behind him, plus and minus = his two sides.'
TIP_TILT = 'Raises or lowers the camera. Positive = the camera is higher and looks down.'

MENU_ADD = ('''    AddWidget(path, T("Freeze Link and Zoom To Hand"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.Preview"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            T("%s")));
''' % TIP_CHECK +
            slider('Zoom Distance', 'PreviewDist', 20, 200, 60, TIP_DIST) +
            slider('Zoom Angle', 'PreviewAngle', -180, 180, 0, TIP_ANGLE) +
            slider('Zoom Tilt', 'PreviewTilt', -80, 80, 10, TIP_TILT))
MENU_MARK = '    AddWidget(path, T("Axis 1 (X): %d"), WIDGET_CVAR_SLIDER_INT)'

# ---------------------------------------------------------------- ThaiTable.inc
TH = ('''{ "Freeze Link and Zoom To Hand", "ให้ลิงก์ยืนนิ่งและซูมไปที่มือ" },
{ "%s", "ให้ลิงก์ยืนนิ่งและซูมกล้องเข้าไปที่ไอเทมในมือ เพื่อให้ปรับง่ายขึ้น ปิดเมนูนี้เพื่อดูภาพเต็ม และจะปิดเองเมื่อเปลี่ยนพื้นที่" },
{ "Zoom Distance: %%d", "ระยะซูม: %%d" },
{ "%s", "ระยะกล้องจากไอเทม ค่าน้อย = ใกล้" },
{ "Zoom Angle: %%d", "มุมมอง: %%d°" },
{ "%s", "พากล้องวนรอบลิงก์ 0 = ด้านหน้า 180 = ด้านหลัง ค่าบวกกับลบ = ด้านข้างคนละฝั่ง" },
{ "Zoom Tilt: %%d", "มุมก้ม/เงย: %%d°" },
{ "%s", "ยกกล้องขึ้นหรือลง ค่าบวก = กล้องอยู่สูงและมองลง" },
''' % (TIP_CHECK, TIP_DIST, TIP_ANGLE, TIP_TILT))
TH_MARK = '{ "Held Item Size: %d %%"'

if __name__ == '__main__':
    edit('soh/src/code/z_player_lib.c', 'Player_TouchHeldPreviewActive', [
        ('static s32 sTouchHeldLastIndex = -1;\n', LIB_FUNCS),
        (LIB_DRAW_OLD, LIB_DRAW_NEW),
    ])
    edit('soh/src/code/z_camera.c', 'Player_TouchHeldPreviewView', [
        (CAM_EXT_OLD, CAM_EXT_NEW),
        (CAM_OLD, CAM_NEW),
    ])
    edit('soh/src/overlays/actors/ovl_player_actor/z_player.c', 'Player_TouchHeldPreviewActive', [
        (PL_EXT_OLD, PL_EXT_NEW),
        (PL_UPD_OLD, PL_UPD_NEW),
        (PL_INIT_OLD, PL_INIT_NEW),
    ])
    edit('soh/soh/SohGui/SohMenuSettings.cpp', 'Freeze Link and Zoom To Hand', [
        (MENU_MARK, MENU_ADD + MENU_MARK),
    ])
    edit('soh/soh/SohGui/ThaiTable.inc', 'Freeze Link and Zoom To Hand', [
        (TH_MARK, TH + TH_MARK),
    ])
    print('เสร็จ')
