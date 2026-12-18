# -*- coding: utf-8 -*-
# แพตช์: บอกตำแหน่ง "ชิ้นส่วนหัวใจ" (Piece of Heart) บนมินิแมพ เหมือนสกัลทูล่าทองคำ
#        + เปลี่ยนจุดของสกัลทูล่าทองคำ เป็นรูปเหรียญสกัลทูล่า และของใหม่เป็นรูปชิ้นส่วนหัวใจ
#   ตั้งค่าได้ที่ Settings > Touch > "Heart Pieces on Minimap" (ปิด / เฉพาะในฉาก / ทุกอัน)
#     เฉพาะในฉาก : เฉพาะที่โหลดอยู่ตอนนี้ (ชิ้นส่วนหัวใจที่วางอยู่ + หีบที่ยังไม่เปิดและมีชิ้นส่วนหัวใจ)
#     ทุกอัน      : อ่านรายชื่อทุกห้องของฉากนี้ ที่ยังไม่ได้เก็บ ตัวที่ยังไม่โหลดเป็นสีเทา
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python heart_piece_minimap.py
# ต้องรัน gold_skulltula_minimap.py มาก่อน (ใน patches/) รันซ้ำได้ ถ้าแพตช์แล้วจะข้าม
import os
import re
import sys

MAP = 'soh/src/code/z_map_exp.c'
MENU = 'soh/soh/SohGui/SohMenuSettings.cpp'
THAI = 'soh/soh/SohGui/ThaiTable.inc'
NEWCPP = 'soh/soh/Enhancements/HeartPieceMap.cpp'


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


CPP = r'''// THAI: list of every Piece of Heart of the current scene, for the minimap (see Minimap_DrawHeartPieces in
// z_map_exp.c). Like GoldSkulltulaMap.cpp it reads the actor lists of ALL rooms of the scene, in every header
// (child / adult, day / night). Two kinds of spot are listed:
//   kind 0: a Piece of Heart lying on the ground (En_Item00, type ITEM00_HEART_PIECE). flag = collectible flag
//   kind 1: a chest that holds a Piece of Heart (En_Box, item GI_HEART_PIECE).          flag = treasure flag
// Pieces of Heart that an NPC hands out (minigames and so on) are not actors in the room, so they are not here.
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "soh/ResourceManagerHelpers.h"
#include "soh/resource/type/Scene.h"
#include "soh/resource/type/scenecommand/SetActorList.h"
#include "soh/resource/type/scenecommand/SetAlternateHeaders.h"
#include "soh/resource/type/scenecommand/SetRoomList.h"

extern "C" {
#include "functions.h"
#include "macros.h"
#include "variables.h"
}

namespace {

struct HPEntry {
    float x;
    float z;
    int kind;
    int flag;
};

std::vector<HPEntry> sList;
int sKeyScene = -1;
int sKeyRooms = -1;
int sKeyMQ = -1;
const void* sKeyRoomList = nullptr;

void AddEntry(std::set<int>& seen, float x, float z, int kind, int flag) {
    int key = kind * 256 + flag;

    if (!seen.insert(key).second) {
        return;
    }
    sList.push_back({ x, z, kind, flag });
}

void ReadHeader(std::set<int>& seen, SOH::Scene* header) {
    if (header == nullptr) {
        return;
    }
    for (auto& cmd : header->commands) {
        if (cmd == nullptr || cmd->cmdId != SOH::SceneCommandID::SetActorList) {
            continue;
        }
        auto* list = (SOH::SetActorList*)cmd.get();
        for (auto& e : list->actorList) {
            uint16_t id = (uint16_t)e.id;
            uint16_t params = (uint16_t)e.params;

            if (id == ACTOR_EN_ITEM00) {
                if ((params & 0xFF) == ITEM00_HEART_PIECE) {
                    AddEntry(seen, e.pos.x, e.pos.z, 0, (params >> 8) & 0x3F);
                }
            } else if (id == ACTOR_EN_BOX) {
                if (((params >> 5) & 0x7F) == GI_HEART_PIECE) {
                    AddEntry(seen, e.pos.x, e.pos.z, 1, params & 0x1F);
                }
            }
        }
    }
}

void Rebuild(PlayState* play) {
    std::set<int> seen;

    sList.clear();
    sKeyScene = play->sceneNum;
    sKeyRooms = play->numRooms;
    sKeyMQ = (int)ResourceMgr_IsGameMasterQuest();
    sKeyRoomList = play->roomList;

    for (int r = 0; r < play->numRooms; r++) {
        const char* name = play->roomList[r].fileName;

        if (name == nullptr) {
            continue;
        }
        auto room = std::static_pointer_cast<SOH::Scene>(ResourceMgr_GetResourceByNameHandlingMQ(name));
        if (room == nullptr) {
            continue;
        }
        ReadHeader(seen, room.get());
        for (auto& cmd : room->commands) {
            if (cmd == nullptr || cmd->cmdId != SOH::SceneCommandID::SetAlternateHeaders) {
                continue;
            }
            auto* alt = (SOH::SetAlternateHeaders*)cmd.get();
            for (auto& h : alt->headers) {
                ReadHeader(seen, h.get());
            }
        }
    }
}

} // namespace

extern "C" int HeartPieceMap_Count(PlayState* play) {
    if (play == nullptr || play->roomList == nullptr || play->numRooms == 0) {
        return 0;
    }
    if (sKeyScene != play->sceneNum || sKeyRooms != play->numRooms || sKeyRoomList != (const void*)play->roomList ||
        sKeyMQ != (int)ResourceMgr_IsGameMasterQuest()) {
        Rebuild(play);
    }
    return (int)sList.size();
}

extern "C" int HeartPieceMap_Get(int i, float* x, float* z, int* kind, int* flag) {
    if (i < 0 || i >= (int)sList.size()) {
        return 0;
    }
    *x = sList[i].x;
    *z = sList[i].z;
    *kind = sList[i].kind;
    *flag = sList[i].flag;
    return 1;
}
'''

FUNC = r'''// THAI: Gold Skulltulas and Pieces of Heart on the round / big minimap, drawn as little pictures (the quest status
// icons of the Gold Skulltula token and the Piece of Heart).
// Setting "Gold Skulltulas on Minimap":
//   1 = only the Gold Skulltulas that are loaded in the scene right now (En_Sw) and not collected yet.
//   2 = every Gold Skulltula of the scene (list built in GoldSkulltulaMap.cpp), grey when it is not there right now
//       (other time of day, still in the soil, in a crate or tree...). Collected ones are never shown.
// Setting "Heart Pieces on Minimap" (list built in HeartPieceMap.cpp):
//   1 = only the Pieces of Heart that are loaded right now (on the ground, or in a chest that is still closed).
//   2 = every one of the scene that you have not collected, grey when it is not loaded right now.
// Pictures that fall outside the round map are pinned to its edge.
int GoldSkulltulaMap_Count(PlayState* play);
int GoldSkulltulaMap_Get(int i, float* x, float* z, int* idx, int* mask);
int HeartPieceMap_Count(PlayState* play);
int HeartPieceMap_Get(int i, float* x, float* z, int* kind, int* flag);

// A 24x24 RGBA32 picture, centred on a world position. cr / cg / cb tint it (255 = as it is).
static void Minimap_DrawWorldIcon(PlayState* play, const void* tex, f32 wx, f32 wz, u8 cr, u8 cg, u8 cb, u8 ca) {
    f32 tx, ty, ox, oy;
    f32 size = sMMBig ? 11.0f : 9.0f;
    s32 left4, top4, size4;

    Minimap_WorldToTexel(wx, wz, &tx, &ty);
    Minimap_TexelToOffset(tx, ty, &ox, &oy);
    Minimap_ClampOffset(&ox, &oy, MM_RADIUS - size * 0.5f - 0.5f);
    left4 = (s32)((sMM.cx + ox - size * 0.5f) * 4.0f);
    top4 = (s32)((sMM.cy + oy - size * 0.5f) * 4.0f);
    size4 = (s32)(size * 4.0f);

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, cr, cg, cb, MM_ALPHA(ca));
    gDPLoadTextureBlock(OVERLAY_DISP++, tex, G_IM_FMT_RGBA, G_IM_SIZ_32b, 24, 24, 0, G_TX_NOMIRROR | G_TX_WRAP,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle(OVERLAY_DISP++, left4, top4, left4 + size4, top4 + size4, G_TX_RENDERTILE, 0, 0,
                            (s32)((24.0f / size) * 1024.0f), (s32)((24.0f / size) * 1024.0f));

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_DrawGoldSkulltulas(PlayState* play) {
    s32 mode = CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapGoldSkulltula"), 1);
    Actor* actor;
    s32 i;

    if (mode <= 0) {
        return;
    }

    if (mode >= 2) {
        s32 count = GoldSkulltulaMap_Count(play);

        for (i = 0; i < count; i++) {
            f32 x, z;
            s32 idx, mask;
            s32 live = false;

            if (!GoldSkulltulaMap_Get(i, &x, &z, &idx, &mask)) {
                continue;
            }
            if (GET_GS_FLAGS(idx) & mask) {
                continue; // collected
            }
            // a live En_Sw has already counted its params down (see EnSw_Init), so idx / mask match directly
            for (actor = play->actorCtx.actorLists[ACTORCAT_NPC].head; actor != NULL; actor = actor->next) {
                if (actor->id == ACTOR_EN_SW && actor->update != NULL && ((actor->params & 0x1F00) >> 8) == idx &&
                    (actor->params & 0xFF) == mask) {
                    live = true;
                    break;
                }
            }
            if (!live) {
                Minimap_DrawWorldIcon(play, gQuestIconGoldSkulltulaTex, x, z, 110, 110, 110, 210);
            }
        }
    }

    for (actor = play->actorCtx.actorLists[ACTORCAT_NPC].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_EN_SW && actor->update != NULL) {
            Minimap_DrawWorldIcon(play, gQuestIconGoldSkulltulaTex, actor->world.pos.x, actor->world.pos.z, 255, 255,
                                  255, 255);
        }
    }
}

// kind 0: a Piece of Heart on the ground, kind 1: a chest with a Piece of Heart that is not opened yet
static s32 Minimap_HeartPieceIsLive(PlayState* play, f32 x, f32 z, s32 kind) {
    Actor* actor;

    if (kind == 0) {
        for (actor = play->actorCtx.actorLists[ACTORCAT_MISC].head; actor != NULL; actor = actor->next) {
            if (actor->id == ACTOR_EN_ITEM00 && actor->update != NULL && actor->params == ITEM00_HEART_PIECE &&
                fabsf(actor->world.pos.x - x) < 24.0f && fabsf(actor->world.pos.z - z) < 24.0f) {
                return true;
            }
        }
    } else {
        for (actor = play->actorCtx.actorLists[ACTORCAT_CHEST].head; actor != NULL; actor = actor->next) {
            if (actor->id == ACTOR_EN_BOX && actor->update != NULL && ((actor->params >> 5) & 0x7F) == GI_HEART_PIECE &&
                fabsf(actor->world.pos.x - x) < 24.0f && fabsf(actor->world.pos.z - z) < 24.0f) {
                return true;
            }
        }
    }
    return false;
}

static void Minimap_DrawHeartPieces(PlayState* play) {
    s32 mode = CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapHeartPiece"), 1);
    Actor* actor;
    s32 i;

    if (mode <= 0) {
        return;
    }

    if (mode >= 2) {
        s32 count = HeartPieceMap_Count(play);

        for (i = 0; i < count; i++) {
            f32 x, z;
            s32 kind, flag;

            if (!HeartPieceMap_Get(i, &x, &z, &kind, &flag)) {
                continue;
            }
            if (kind == 0 ? Flags_GetCollectible(play, flag) : Flags_GetTreasure(play, flag)) {
                continue; // collected
            }
            if (!Minimap_HeartPieceIsLive(play, x, z, kind)) {
                Minimap_DrawWorldIcon(play, gQuestIconHeartPieceTex, x, z, 110, 110, 110, 210);
            }
        }
    }

    for (actor = play->actorCtx.actorLists[ACTORCAT_MISC].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_EN_ITEM00 && actor->update != NULL && actor->params == ITEM00_HEART_PIECE) {
            Minimap_DrawWorldIcon(play, gQuestIconHeartPieceTex, actor->world.pos.x, actor->world.pos.z, 255, 255,
                                  255, 255);
        }
    }
    for (actor = play->actorCtx.actorLists[ACTORCAT_CHEST].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_EN_BOX && actor->update != NULL && ((actor->params >> 5) & 0x7F) == GI_HEART_PIECE &&
            !Flags_GetTreasure(play, actor->params & 0x1F)) {
            Minimap_DrawWorldIcon(play, gQuestIconHeartPieceTex, actor->world.pos.x, actor->world.pos.z, 255, 255,
                                  255, 255);
        }
    }
}

'''

MENU_ADD = '''    AddWidget(path, T("Heart Pieces on Minimap"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapHeartPiece"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Piece of Heart pictures on the round minimap and the big map. In Scene Only: the "
                                "Pieces of Heart that are loaded now (on the ground, or in a chest that is not opened "
                                "yet). All: every Piece of Heart of the scene that you have not collected, grey when "
                                "it is not loaded now. Pieces of Heart that people give you (minigames and so on) are "
                                "not shown."))
                     .ComboMap(touchGoldSkulltulaMap)
                     .DefaultIndex(1));
'''

TH_ADD = '''{ "Heart Pieces on Minimap", "ชิ้นส่วนหัวใจบนมินิแมพ" },
{ "Piece of Heart pictures on the round minimap and the big map. In Scene Only: the Pieces of Heart that are loaded now (on the ground, or in a chest that is not opened yet). All: every Piece of Heart of the scene that you have not collected, grey when it is not loaded now. Pieces of Heart that people give you (minigames and so on) are not shown.", "รูปชิ้นส่วนหัวใจบนมินิแมพวงกลมและแผนที่ใหญ่ เฉพาะในฉาก: ชิ้นส่วนหัวใจที่โหลดอยู่ตอนนี้ (วางอยู่บนพื้น หรืออยู่ในหีบที่ยังไม่เปิด) ทุกอัน: ทุกชิ้นของฉากนี้ที่ยังไม่ได้เก็บ เป็นสีเทาเมื่อตอนนี้ยังไม่โหลด ชิ้นส่วนหัวใจที่ได้จากคนอื่น (มินิเกมและอื่น ๆ) จะไม่แสดง" },
'''

# --- ไฟล์ใหม่
os.makedirs(os.path.dirname(NEWCPP), exist_ok=True)
open(NEWCPP, 'wb').write(CPP.encode('utf-8'))
print('ok: ' + NEWCPP)

# --- z_map_exp.c
crlf, s = load(MAP)
if 'HeartPieceMap_Count' in s:
    print('skip: ' + MAP)
else:
    start = '// THAI: Gold Skulltulas on the round / big minimap'
    end = '// Player (dot in the middle) and the bar for the spot you came in from.\nvoid Minimap_DrawCompassIcons'
    a = s.find(start)
    b = s.find(end)
    if a < 0 or b < 0 or b < a:
        die('หาบล็อกสกัลทูล่าใน ' + MAP + ' ไม่เจอ (ต้องรัน gold_skulltula_minimap.py ก่อน)')
    s = s[:a] + FUNC + s[b:]

    call = '        Minimap_DrawGoldSkulltulas(play);\n'
    if s.count(call) != 1:
        die('หาจุดเรียก Minimap_DrawGoldSkulltulas ไม่เจอ')
    s = s.replace(call, call + '        Minimap_DrawHeartPieces(play);\n\n'
                  '        // the pictures use texture mode, go back to flat colours for the player dot\n'
                  '        Gfx_SetupDL_39Overlay(play->state.gfxCtx);\n'
                  '        Minimap_SetFlatMode(play);\n'
                  '        Minimap_SetMatrix(play);\n', 1)

    inc = '#include "textures/map_grand_static/map_grand_static.h"\n'
    if s.count(inc) != 1:
        die('หาจุดแทรก include ไม่เจอ')
    s = s.replace(inc, inc + '#include "textures/icon_item_24_static/icon_item_24_static.h"\n', 1)
    save(MAP, s, crlf)
    print('ok: ' + MAP)

# --- เมนู
crlf, s = load(MENU)
if 'TouchMinimapHeartPiece' in s:
    print('skip: ' + MENU)
else:
    m = re.search(r'CVAR_ENHANCEMENT\("TouchMinimapGoldSkulltula"\).*?\.DefaultIndex\(1\)\);\n', s, re.S)
    if not m:
        die('หาเมนูสกัลทูล่าใน ' + MENU + ' ไม่เจอ (ต้องรัน gold_skulltula_minimap.py ก่อน)')
    s = s[:m.end()] + MENU_ADD + s[m.end():]
    save(MENU, s, crlf)
    print('ok: ' + MENU)

# --- คำแปลไทย
crlf, s = load(THAI)
if 'Heart Pieces on Minimap' in s:
    print('skip: ' + THAI)
else:
    if not s.endswith('\n'):
        s += '\n'
    s += TH_ADD
    save(THAI, s, crlf)
    print('ok: ' + THAI)
print('เสร็จ')
