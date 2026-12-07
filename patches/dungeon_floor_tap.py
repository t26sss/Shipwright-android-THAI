#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 dungeon_floor_tap.py
# เพิ่มการแตะเลือกชั้น (3F / 2F / 1F / B1 / B2 ...) ในหน้าแผนที่ของดันเจี้ยนในเมนูพักเกม
# ตำแหน่งปุ่มชั้นอ่านจากข้อมูล vertex ของเกมเอง (mapPageVtx[84 + 4*i]) เหมือนที่จุดสีน้ำเงินบนแผนที่โลกทำ
import sys
F = 'soh/src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope_PAL.c'
try: raw = open(F, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % F)
crlf = '\r\n' in raw; t = raw.replace('\r\n', '\n')
if 'THAI: dungeon floor buttons' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')

o = '''    }
}

void KaleidoScope_Update(PlayState* play) {'''
n = '''    } else if (pauseCtx->pageIndex == PAUSE_MAP && sInDungeonScene) {
        // THAI: dungeon floor buttons. Tap a floor (8F ... 1F, B1 ...) to switch the map to that floor. The buttons are
        // quads 84 + 4 * i of mapPageVtx; same 4.7 px per unit / (1165, 537) centre as the quest page.
        f32 ux = (px - 1165.0f) / 4.7f;
        f32 uy = (537.0f - py) / 4.7f;
        s16 i;
        s16 hit = -1;
        f32 bestDist = 1000.0f;
        if (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0)) {
            ux = -ux;
        }
        for (i = 0; i < 8; i++) {
            Vtx* b = &pauseCtx->mapPageVtx[84 + i * 4];
            f32 left = b[0].v.ob[0];
            f32 right = b[1].v.ob[0];
            f32 top = b[0].v.ob[1];
            f32 bottom = b[2].v.ob[1];
            f32 cx = (left + right) / 2.0f;
            f32 cy = (top + bottom) / 2.0f;
            f32 dx = fabsf(ux - cx);
            f32 dy = fabsf(uy - cy);
            // Same rule as the game uses to show a floor button: visited, or the dungeon map was found.
            bool shown = (gSaveContext.sceneFlags[gSaveContext.mapIndex].floors & gBitFlags[i]) ||
                         (CHECK_DUNGEON_ITEM(DUNGEON_MAP, gSaveContext.mapIndex) &&
                          gMapData->floorID[play->interfaceCtx.unk_25A][i] != 0);
            // Buttons are 14 units apart, so +-7 units vertically never overlaps; sideways is a bit generous.
            if (shown && dx <= (right - left) / 2.0f + 10.0f && dy <= 7.0f && dy < bestDist) {
                bestDist = dy;
                hit = i;
            }
        }
        if (hit >= 0) {
            s16 oldTex = R_MAP_TEX_INDEX;
            pauseCtx->nameDisplayTimer = 0;
            pauseCtx->cursorSpecialPos = 0;
            pauseCtx->cursorX[PAUSE_MAP] = 0;
            pauseCtx->cursorPoint[PAUSE_MAP] = hit + 3;
            pauseCtx->cursorSlot[PAUSE_MAP] = hit + 3;
            pauseCtx->dungeonMapSlot = hit + 3;
            R_MAP_TEX_INDEX = R_MAP_TEX_INDEX_BASE + gMapData->floorTexIndexOffset[gSaveContext.mapIndex][hit];
            if (oldTex != R_MAP_TEX_INDEX) {
                KaleidoScope_UpdateDungeonMap(play);
            }
            KaleidoScope_SetCursorVtx(pauseCtx, 72 + (hit + 3) * 4, pauseCtx->mapPageVtx);
            Audio_PlaySfxGeneral(NA_SE_SY_CURSOR, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,
                                 &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
        }
    }
}

void KaleidoScope_Update(PlayState* play) {'''
if t.count(o) != 1: sys.exit('!! หาจุดแก้ไม่เจอ (%d)' % t.count(o))
t = t.replace(o, n)
open(F, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))
print('ok  แตะเลือกชั้นในแผนที่ดันเจี้ยนได้แล้ว')
