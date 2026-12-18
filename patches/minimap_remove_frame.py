# -*- coding: utf-8 -*-
# แพตช์: ลบกรอบสี่เหลี่ยมรอบรูปแผนที่ของแต่ละห้องดันเจี้ยน (มินิแมพวงกลม + แผนที่ใหญ่)
#   รูปแผนที่ของห้องมีเส้นกรอบสี่เหลี่ยมอยู่ที่ขอบรูปเอง พอต่อหลายห้องจึงเห็นกรอบซ้อนกัน
#   แพตช์นี้ตรวจขอบของรูปตอนรัน ถ้าขอบเป็นเส้นกรอบเต็มรอบ (ความหนากี่พิกเซลก็ได้ สูงสุด 4) จะตัดส่วนนั้นทิ้งก่อนวาด
#   ถ้ารูปไม่มีกรอบ จะไม่ตัดอะไร
# ต้องรัน dungeon_minimap_connect.py มาก่อน   วิธีใช้: รันในโฟลเดอร์ repo   python minimap_remove_frame.py
import sys

MAP = 'soh/src/code/z_map_exp.c'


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


CROP_FUNC = r'''// THAI: the room pictures have a square frame drawn on their own edge. It is cut off before drawing: the outer
// rings of the 96x85 I4 picture are checked (up to 4 texels), and every ring that is lit all the way round is a frame.
// Pictures without a frame (or in another format) get 0, so nothing is cut.
#define MM_FRAME_CACHE 192
#define MM_PX(d, x, y) ((((d)[(y) * 48 + ((x) >> 1)]) >> (((x) & 1) ? 0 : 4)) & 0xF)

static f32 Minimap_FrameCrop(const char* tex) {
    static const char* sTex[MM_FRAME_CACHE];
    static u8 sCrop[MM_FRAME_CACHE];
    static s32 sCount = 0;
    const u8* data;
    s32 crop = 0;
    s32 i, k;

    if (tex == NULL) {
        return 0.0f;
    }
    for (i = 0; i < sCount; i++) {
        if (sTex[i] == tex) {
            return (f32)sCrop[i];
        }
    }
    data = (const u8*)ResourceGetDataByName(tex);
    if (data == NULL) {
        return 0.0f;
    }
    for (k = 0; k < 4; k++) {
        s32 lit = 0;
        s32 total = 0;
        s32 x, y;

        for (x = k; x < 96 - k; x++) {
            total += 2;
            lit += (MM_PX(data, x, k) != 0) + (MM_PX(data, x, 84 - k) != 0);
        }
        for (y = k + 1; y < 84 - k; y++) {
            total += 2;
            lit += (MM_PX(data, k, y) != 0) + (MM_PX(data, 95 - k, y) != 0);
        }
        if (lit * 100 < total * 95) {
            break;
        }
        crop = k + 1;
    }
    if (sCount < MM_FRAME_CACHE) {
        sTex[sCount] = tex;
        sCrop[sCount] = (u8)crop;
        sCount++;
    }
    return (f32)crop;
}

'''

crlf, s = load(MAP)
if 'Minimap_FrameCrop' in s:
    print('skip: ' + MAP)
    sys.exit(0)
if 'Minimap_DrawMapPolygonAt' not in s or 'Minimap_DrawRoomTex' not in s:
    die('ต้องรัน dungeon_minimap_connect.py ก่อน')

# polygon: clip against the cropped rectangle
a = s.find('static void Minimap_DrawMapPolygonAt(PlayState* play, f32 rdx, f32 rdy) {')
b = s.find('static void Minimap_DrawMapPolygon(PlayState* play) {')
if a < 0 or b < a:
    die('หา Minimap_DrawMapPolygonAt ไม่เจอ')
poly = s[a:b]
poly = rep(poly, 'Minimap_DrawMapPolygonAt(PlayState* play, f32 rdx, f32 rdy) {',
           'Minimap_DrawMapPolygonAt(PlayState* play, f32 rdx, f32 rdy, f32 crop) {', 'poly sig')
poly = rep(poly, 'Minimap_ClipEdge(ax, ay, n, bx, by, 0, 0.0f, 1);',
           'Minimap_ClipEdge(ax, ay, n, bx, by, 0, crop, 1);', 'clip 1')
poly = rep(poly, 'Minimap_ClipEdge(bx, by, n, ax, ay, 0, (f32)sMM.mapW, 0);',
           'Minimap_ClipEdge(bx, by, n, ax, ay, 0, (f32)sMM.mapW - crop, 0);', 'clip 2')
poly = rep(poly, 'Minimap_ClipEdge(ax, ay, n, bx, by, 1, 0.0f, 1);',
           'Minimap_ClipEdge(ax, ay, n, bx, by, 1, crop, 1);', 'clip 3')
poly = rep(poly, 'Minimap_ClipEdge(bx, by, n, ax, ay, 1, (f32)sMM.mapH, 0);',
           'Minimap_ClipEdge(bx, by, n, ax, ay, 1, (f32)sMM.mapH - crop, 0);', 'clip 4')
s = s[:a] + poly + s[b:]

s = rep(s, '    Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f);\n', '    Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f, 0.0f);\n', 'wrapper')

# the crop function goes in front of the room drawing
s = rep(s, '// One room picture, moved by (rdx, rdy) texels.', CROP_FUNC + '// One room picture, moved by (rdx, rdy) texels.', 'crop func place')

# connected rooms
s = rep(s, 'static void Minimap_DrawRoomTex(PlayState* play, const char* tex, f32 rdx, f32 rdy, Color_RGB8 color, s32 alpha) {\n'
           '    f32 x[4], y[4], u[4], v[4];\n    s32 i;\n',
        'static void Minimap_DrawRoomTex(PlayState* play, const char* tex, f32 rdx, f32 rdy, Color_RGB8 color, s32 alpha) {\n'
        '    f32 x[4], y[4], u[4], v[4];\n    f32 c = Minimap_FrameCrop(tex);\n    s32 i;\n', 'roomtex decl')
s = rep(s, '        u[0] = 0.0f;  v[0] = 0.0f;\n        u[1] = 96.0f; v[1] = 0.0f;\n        u[2] = 96.0f; v[2] = 85.0f;\n        u[3] = 0.0f;  v[3] = 85.0f;\n',
        '        u[0] = c;        v[0] = c;\n        u[1] = 96.0f - c; v[1] = c;\n        u[2] = 96.0f - c; v[2] = 85.0f - c;\n        u[3] = c;        v[3] = 85.0f - c;\n',
        'roomtex quad')
s = rep(s, '        Minimap_DrawMapPolygonAt(play, rdx, rdy);\n', '        Minimap_DrawMapPolygonAt(play, rdx, rdy, c);\n', 'roomtex poly')

# the room you are in: small map
s = rep(s, '        Minimap_DrawMapPolygon(play);\n',
        '        Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f,\n'
        '                                 isDungeon ? Minimap_FrameCrop(interfaceCtx->mapSegmentName[0]) : 0.0f);\n',
        'small map poly')

# the room you are in: big map
old = ('        u[0] = 0.0f;              v[0] = 0.0f;\n'
       '        u[1] = (f32)sMM.mapW;     v[1] = 0.0f;\n'
       '        u[2] = (f32)sMM.mapW;     v[2] = (f32)sMM.mapH;\n'
       '        u[3] = 0.0f;              v[3] = (f32)sMM.mapH;\n')
new = ('        {\n'
       '            f32 c = isDungeon ? Minimap_FrameCrop(interfaceCtx->mapSegmentName[0]) : 0.0f;\n\n'
       '            u[0] = c;                  v[0] = c;\n'
       '            u[1] = (f32)sMM.mapW - c;  v[1] = c;\n'
       '            u[2] = (f32)sMM.mapW - c;  v[2] = (f32)sMM.mapH - c;\n'
       '            u[3] = c;                  v[3] = (f32)sMM.mapH - c;\n'
       '        }\n')
s = rep(s, old, new, 'big map quad')

save(MAP, s, crlf)
print('ok: ' + MAP)
print('เสร็จ')
