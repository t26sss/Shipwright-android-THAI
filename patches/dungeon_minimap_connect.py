# -*- coding: utf-8 -*-
# แพตช์: ต่อห้องของดันเจี้ยนบนมินิแมพ + แผนที่ใหญ่ซูมออกได้
#   - มินิแมพวงกลม / แผนที่ใหญ่ ในดันเจี้ยน จะวาดห้องที่เคยเข้าแล้ว "ในชั้นเดียวกัน" ต่อกับห้องปัจจุบัน
#     (ห้องอื่นสีจางกว่านิดหน่อย) ไอคอนสกัลทูล่า/ชิ้นส่วนหัวใจ/ตัวผู้เล่น ใช้พิกัดโลกอยู่แล้ว จึงตรงกับแผนที่ที่ต่อ
#   - แผนที่ใหญ่: ขนาดกรอบเท่าเดิม ตอนเปิดจะเห็นห้องปัจจุบันเต็มกรอบเหมือนเดิม
#     มีปุ่ม + / - ด้านขวา กด - เพื่อซูมออกดูห้องอื่น (3 ระดับ) กด + เพื่อซูมกลับ แตะที่อื่นเพื่อปิดเหมือนเดิม
#   - เปิด/ปิดได้ที่ Settings > Touch > "Connect Dungeon Rooms on Minimap" (ค่าเริ่มต้น: เปิด)
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python dungeon_minimap_connect.py
# รันซ้ำได้ ถ้าแพตช์แล้วจะข้าม
import re
import sys

MAP = 'soh/src/code/z_map_exp.c'
MENU = 'soh/soh/SohGui/SohMenuSettings.cpp'
THAI = 'soh/soh/SohGui/ThaiTable.inc'


def load(path):
    raw = open(path, 'rb').read().decode('utf-8')
    return ('\r\n' in raw), raw.replace('\r\n', '\n')


def save(path, text, crlf):
    if crlf:
        text = text.replace('\n', '\r\n')
    open(path, 'wb').write(text.encode('utf-8'))


def die(msg):
    print('!! ' + msg)
    sys.exit(1)


def rep(s, old, new, what):
    if s.count(old) != 1:
        die('หาจุดแก้ไม่เจอ/เจอซ้ำ: ' + what)
    return s.replace(old, new, 1)


HELPERS = r'''
// THAI: connected dungeon rooms. Every dungeon room has its own 96x85 map picture and a compass offset (the same
// numbers Minimap_WorldToTexel uses), so a room's picture can be moved into the texel space of the room you are in:
//   texel in the current room = texel in room r + ((offX_cur - offX_r) / 10, (offY_r - offY_cur) / 10)
// Only the rooms of the current floor that you have already visited are drawn, a bit fainter than the current room.
#define MM_MAX_ROOMS 24
#define MM_BIG_STEPS 3 // zoom-out steps of the big map
#define MM_BTN_X 284.0f // zoom buttons of the big map (320x240 screen units)
#define MM_BTN_PLUS_Y 100.0f
#define MM_BTN_MINUS_Y 132.0f
#define MM_BTN_R 12.0f

typedef struct {
    const char* tex;
    f32 dx, dy;
} MinimapRoom;

static s32 sMMBigStep = 0; // 0 = the current room fills the box, MM_BIG_STEPS = everything fits

static s32 Minimap_GetStitchedRooms(PlayState* play, MinimapRoom* out, s32 max) {
    s32 mapIndex = gSaveContext.mapIndex;
    s32 floor = VREG(30);
    s32 cur = play->interfaceCtx.mapRoomNum;
    s32 n = 0;
    s32 i;

    if (!CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapConnectRooms"), 1) || play->sceneNum > SCENE_ICE_CAVERN ||
        mapIndex < 0 || mapIndex > 9) {
        return 0;
    }
    if (floor < 0 || floor >= 8 || cur < 0 || cur >= 32) {
        return 0;
    }
    for (i = 0; i < gMapData->maxPaletteCount[mapIndex] && n < max; i++) {
        s32 room = gMapData->paletteRoom[mapIndex][floor][i];

        if (room == 0xFF || room < 0 || room >= 32 || room == cur) {
            continue;
        }
        if (room >= gMapData->dgnMinimapCount[mapIndex]) {
            continue;
        }
        if (!(gSaveContext.sceneFlags[mapIndex].rooms & gBitFlags[room])) {
            continue; // not visited yet
        }
        out[n].tex = minimapTableDangeon[gMapData->dgnMinimapTexIndexOffset[mapIndex] + room];
        out[n].dx = (gMapData->roomCompassOffsetX[mapIndex][cur] - gMapData->roomCompassOffsetX[mapIndex][room]) / 10.0f;
        out[n].dy = (gMapData->roomCompassOffsetY[mapIndex][room] - gMapData->roomCompassOffsetY[mapIndex][cur]) / 10.0f;
        n++;
    }
    return n;
}

// One room picture, moved by (rdx, rdy) texels. Small map: the part inside the circle. Big map: the whole picture.
static void Minimap_DrawRoomTex(PlayState* play, const char* tex, f32 rdx, f32 rdy, Color_RGB8 color, s32 alpha) {
    f32 x[4], y[4], u[4], v[4];
    s32 i;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    gDPSetCombineLERP(OVERLAY_DISP++, 1, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, 1, 0, PRIMITIVE, 0, TEXEL0, 0,
                      PRIMITIVE, 0);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, color.r, color.g, color.b, alpha);
    gDPLoadTextureBlock_4b(OVERLAY_DISP++, tex, G_IM_FMT_I, 96, 85, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                           G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    Minimap_SetMatrix(play);
    if (sMMBig) {
        u[0] = 0.0f;  v[0] = 0.0f;
        u[1] = 96.0f; v[1] = 0.0f;
        u[2] = 96.0f; v[2] = 85.0f;
        u[3] = 0.0f;  v[3] = 85.0f;
        for (i = 0; i < 4; i++) {
            Minimap_TexelToOffset(u[i] + rdx, v[i] + rdy, &x[i], &y[i]);
        }
        Minimap_EmitFan(play, x, y, u, v, 4);
    } else {
        Minimap_DrawMapPolygonAt(play, rdx, rdy);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_DrawNeighborRooms(PlayState* play, Color_RGB8 color, s32 alpha) {
    MinimapRoom rooms[MM_MAX_ROOMS];
    s32 n = Minimap_GetStitchedRooms(play, rooms, MM_MAX_ROOMS);
    s32 i;

    for (i = 0; i < n; i++) {
        Minimap_DrawRoomTex(play, rooms[i].tex, rooms[i].dx, rooms[i].dy, color, (alpha * 7) / 10);
    }
}

// 1 = the "+" button (zoom in), -1 = the "-" button (zoom out), 0 = neither. px / py in 320x240 screen units.
static s32 Minimap_BigButtonAt(f32 px, f32 py) {
    f32 dx = px - MM_BTN_X;
    f32 dp = py - MM_BTN_PLUS_Y;
    f32 dm = py - MM_BTN_MINUS_Y;

    if (dx * dx + dp * dp <= 18.0f * 18.0f) {
        return 1;
    }
    if (dx * dx + dm * dm <= 18.0f * 18.0f) {
        return -1;
    }
    return 0;
}

static void Minimap_DrawBigButton(PlayState* play, f32 by, s32 plus, s32 enabled) {
    f32 ox = MM_BTN_X - sMM.cx;
    f32 oy = by - sMM.cy;
    u8 g = enabled ? 255 : 110;
    f32 x[4], y[4];

    Minimap_DrawDisc(play, ox, oy, MM_BTN_R, 20, 0, 0, 0, 210);
    Minimap_DrawDisc(play, ox, oy, MM_BTN_R - 1.5f, 20, 35, 60, 60, 235);
    Minimap_SetColor(play, g, g, g, 255);
    x[0] = ox - 5.5f; y[0] = oy - 1.3f;
    x[1] = ox + 5.5f; y[1] = oy - 1.3f;
    x[2] = ox + 5.5f; y[2] = oy + 1.3f;
    x[3] = ox - 5.5f; y[3] = oy + 1.3f;
    Minimap_EmitFan(play, x, y, NULL, NULL, 4);
    if (plus) {
        x[0] = ox - 1.3f; y[0] = oy - 5.5f;
        x[1] = ox + 1.3f; y[1] = oy - 5.5f;
        x[2] = ox + 1.3f; y[2] = oy + 5.5f;
        x[3] = ox - 1.3f; y[3] = oy + 5.5f;
        Minimap_EmitFan(play, x, y, NULL, NULL, 4);
    }
}

static void Minimap_DrawBigButtons(PlayState* play) {
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Minimap_SetFlatMode(play);
    Minimap_SetMatrix(play);
    Minimap_DrawBigButton(play, MM_BTN_PLUS_Y, 1, sMMBigStep > 0);
    Minimap_DrawBigButton(play, MM_BTN_MINUS_Y, 0, sMMBigStep < MM_BIG_STEPS);
}
'''

BIG_ZOOM = '''    sMMBigZoom = MIN(MM_BIG_BOX_W / sMM.mapW, MM_BIG_BOX_H / sMM.mapH);
    sMM.pTx = sMM.mapW / 2.0f; // the middle of the map sits in the middle of the screen
    sMM.pTy = sMM.mapH / 2.0f;
    if (nRooms > 0 && sMMBigStep > 0) {
        // THAI: zoom out: the view slides to the middle of all the connected rooms and shrinks until they all fit
        f32 minX = 0.0f, minY = 0.0f, maxX = (f32)sMM.mapW, maxY = (f32)sMM.mapH;
        f32 fit, t;

        for (i = 0; i < nRooms; i++) {
            minX = MIN(minX, rooms[i].dx);
            minY = MIN(minY, rooms[i].dy);
            if (rooms[i].dx + 96.0f > maxX) {
                maxX = rooms[i].dx + 96.0f;
            }
            if (rooms[i].dy + 85.0f > maxY) {
                maxY = rooms[i].dy + 85.0f;
            }
        }
        fit = MIN(MM_BIG_BOX_W / (maxX - minX), MM_BIG_BOX_H / (maxY - minY));
        t = (f32)sMMBigStep / (f32)MM_BIG_STEPS;
        if (fit < sMMBigZoom) {
            sMMBigZoom *= powf(fit / sMMBigZoom, t);
        }
        sMM.pTx += ((minX + maxX) / 2.0f - sMM.pTx) * t;
        sMM.pTy += ((minY + maxY) / 2.0f - sMM.pTy) * t;
    }
'''

crlf, s = load(MAP)
if 'Minimap_GetStitchedRooms' in s:
    print('skip: ' + MAP)
else:
    # 1) polygon with an offset
    a = s.find('// The part of the map texture that is inside the circle, drawn as one polygon.')
    b = s.find('// Magic arc (top right)')
    if a < 0 or b < 0 or b < a:
        die('หา Minimap_DrawMapPolygon ไม่เจอ')
    poly = s[a:b]
    poly = rep(poly, 'static void Minimap_DrawMapPolygon(PlayState* play) {',
               'static void Minimap_DrawMapPolygonAt(PlayState* play, f32 rdx, f32 rdy) {', 'poly sig')
    poly = rep(poly, 'ax[i] = sMM.pTx + m * sx / MM_ZOOM;', 'ax[i] = sMM.pTx + m * sx / MM_ZOOM - rdx;', 'poly ax')
    poly = rep(poly, 'ay[i] = sMM.pTy + sy / MM_ZOOM;', 'ay[i] = sMM.pTy + sy / MM_ZOOM - rdy;', 'poly ay')
    poly = rep(poly, 'Minimap_TexelToOffset(ax[i], ay[i], &ox[i], &oy[i]);',
               'Minimap_TexelToOffset(ax[i] + rdx, ay[i] + rdy, &ox[i], &oy[i]);', 'poly offs')
    poly = poly.rstrip('\n') + '\n\nstatic void Minimap_DrawMapPolygon(PlayState* play) {\n' \
        '    Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f);\n}\n' + HELPERS + '\n'
    s = s[:a] + poly + s[b:]

    # 2) small map: neighbours first, and the zoom step goes back to 0
    s = rep(s, '    if (hasMap && sMM.mapW > 0 && sMM.mapH > 0) {\n',
            '    if (hasMap && sMM.mapW > 0 && sMM.mapH > 0) {\n'
            '        if (isDungeon) {\n'
            '            Minimap_DrawNeighborRooms(play, minimapColor, interfaceCtx->minimapAlpha);\n'
            '        }\n', 'DrawCircle map block')
    s = rep(s, '    Minimap_CalcCenter(&sMM.cx, &sMM.cy);\n    if (isDungeon) {\n',
            '    sMMBigStep = 0;\n    Minimap_CalcCenter(&sMM.cx, &sMM.cy);\n    if (isDungeon) {\n', 'DrawCircle reset')

    # 3) big map
    s = rep(s, '    f32 halfW, halfH, left, right;\n    s32 i;\n\n    TouchActions_MinimapBigDrawn();',
            '    f32 halfW, halfH, left, right;\n    s32 i;\n    MinimapRoom rooms[MM_MAX_ROOMS];\n    s32 nRooms;\n    s32 tapped;\n\n'
            '    TouchActions_MinimapBigDrawn();', 'DrawBig decl')
    s = rep(s, '    if (TouchMenu_ConsumeTap(&hx, &hy) || CHECK_BTN_ANY(play->state.input[0].press.button, BTN_B | BTN_L)) {\n'
               '        TouchActions_MinimapBigClose();',
            '    nRooms = (hasMap && isDungeon) ? Minimap_GetStitchedRooms(play, rooms, MM_MAX_ROOMS) : 0;\n'
            '    tapped = TouchMenu_ConsumeTap(&hx, &hy);\n'
            '    if (tapped && nRooms > 0) {\n'
            '        // THAI: the + / - buttons zoom the big map, they do not close it\n'
            '        s32 btn = Minimap_BigButtonAt(SCREEN_WIDTH / 2.0f + hx * 240.0f, hy * 240.0f);\n\n'
            '        if (btn != 0) {\n'
            '            sMMBigStep = CLAMP(sMMBigStep - btn, 0, MM_BIG_STEPS);\n'
            '            Audio_PlaySfxGeneral(NA_SE_SY_CURSOR, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,\n'
            '                                 &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);\n'
            '            tapped = false;\n'
            '        }\n'
            '    }\n'
            '    if (tapped || CHECK_BTN_ANY(play->state.input[0].press.button, BTN_B | BTN_L)) {\n'
            '        sMMBigStep = 0;\n'
            '        TouchActions_MinimapBigClose();', 'DrawBig tap')
    old_zoom = ('    sMMBigZoom = MIN(MM_BIG_BOX_W / sMM.mapW, MM_BIG_BOX_H / sMM.mapH);\n'
                '    sMM.pTx = sMM.mapW / 2.0f; // the middle of the map sits in the middle of the screen\n'
                '    sMM.pTy = sMM.mapH / 2.0f;\n')
    s = rep(s, old_zoom, BIG_ZOOM, 'DrawBig zoom')
    s = rep(s, '    halfH = sMM.mapH * sMMBigZoom / 2.0f;\n',
            '    halfH = sMM.mapH * sMMBigZoom / 2.0f;\n'
            '    if (nRooms > 0) {\n        halfW = MM_BIG_BOX_W / 2.0f;\n        halfH = MM_BIG_BOX_H / 2.0f;\n    }\n',
            'DrawBig half')
    s = rep(s, '    // the map texture, whole\n    if (hasMap) {\n',
            '    // the map texture, whole\n    if (hasMap) {\n'
            '        if (isDungeon) {\n            Minimap_DrawNeighborRooms(play, minimapColor, 255);\n        }\n',
            'DrawBig neighbours')
    s = rep(s, '    CLOSE_DISPS(play->state.gfxCtx);\n\n    sMMBig = false;\n    sMMPlayerOx = 0.0f;\n    sMMPlayerOy = 0.0f;\n}\n',
            '    if (nRooms > 0) {\n        Minimap_DrawBigButtons(play);\n    }\n\n'
            '    CLOSE_DISPS(play->state.gfxCtx);\n\n    sMMBig = false;\n    sMMPlayerOx = 0.0f;\n    sMMPlayerOy = 0.0f;\n}\n',
            'DrawBig buttons')
    save(MAP, s, crlf)
    print('ok: ' + MAP)

MENU_ADD = '''    AddWidget(path, T("Connect Dungeon Rooms on Minimap"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapConnectRooms"))
        .RaceDisable(false)
        .Options(CheckboxOptions()
                     .Tooltip(T("On (default): in dungeons the minimap and the big map also show the rooms you have "
                                "visited on the same floor, joined to the room you are in. The big map has + and - "
                                "buttons to zoom out. Off: only the room you are in."))
                     .DefaultValue(true));
'''
TH_ADD = '''{ "Connect Dungeon Rooms on Minimap", "ต่อห้องดันเจี้ยนบนมินิแมพ" },
{ "On (default): in dungeons the minimap and the big map also show the rooms you have visited on the same floor, joined to the room you are in. The big map has + and - buttons to zoom out. Off: only the room you are in.", "เปิด (ค่าเริ่มต้น): ในดันเจี้ยน มินิแมพและแผนที่ใหญ่จะแสดงห้องที่เคยเข้าแล้วในชั้นเดียวกันต่อกับห้องที่อยู่ แผนที่ใหญ่มีปุ่ม + และ - สำหรับซูมออก ปิด: แสดงเฉพาะห้องที่อยู่" },
'''

crlf, s = load(MENU)
if 'TouchMinimapConnectRooms' in s:
    print('skip: ' + MENU)
else:
    s = rep(s, '    AddWidget(path, T("Circular Minimap Size: %d %%"), WIDGET_CVAR_SLIDER_INT)',
            MENU_ADD + '    AddWidget(path, T("Circular Minimap Size: %d %%"), WIDGET_CVAR_SLIDER_INT)', 'menu anchor')
    save(MENU, s, crlf)
    print('ok: ' + MENU)

crlf, s = load(THAI)
if 'Connect Dungeon Rooms on Minimap' in s:
    print('skip: ' + THAI)
else:
    if not s.endswith('\n'):
        s += '\n'
    s += TH_ADD
    save(THAI, s, crlf)
    print('ok: ' + THAI)
print('เสร็จ')
