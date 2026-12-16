# -*- coding: utf-8 -*-
# แพตช์: แสดงสกัลทูล่าทองคำ (Gold Skulltula) บนมินิแมพวงกลม + แผนที่ใหญ่
#   ตั้งค่าได้ 3 แบบ ที่ Settings > Touch > "Gold Skulltulas on Minimap"
#     ปิด
#     เฉพาะในฉาก  : จุดสีทอง เฉพาะตัวที่โหลดอยู่ตอนนี้และยังไม่ได้เก็บ (แบบเดิม)
#     แสดงทุกตัว  : อ่านรายชื่อทุกห้องของฉากนี้ (ทุกช่วงเวลา/อายุ) ตัวที่ยังไม่มีให้เป็นสีเทา
#                   (ตัวที่ซ่อนอยู่ในดิน/ลัง/ต้นไม้ ก็อยู่แบบนี้) ตัวที่เก็บแล้วจะไม่แสดง
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python gold_skulltula_minimap.py
# รันซ้ำได้ ถ้าแพตช์ไปแล้วจะข้าม (ถ้าเคยรันเวอร์ชันเก่า จะอัปเกรดให้)
import os
import re
import sys

MAP = 'soh/src/code/z_map_exp.c'
MENU = 'soh/soh/SohGui/SohMenuSettings.cpp'
THAI = 'soh/soh/SohGui/ThaiTable.inc'
NEWCPP = 'soh/soh/Enhancements/GoldSkulltulaMap.cpp'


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


CPP = r'''// THAI: list of every Gold Skulltula of the current scene, for the minimap (see Minimap_DrawGoldSkulltulas in
// z_map_exp.c). The game only has the actors of the rooms that are loaded, so this reads the actor lists of ALL
// rooms of the scene, in every header (child / adult, day / night), and keeps one entry per Gold Skulltula token.
// Besides En_Sw itself, the actors that make a Gold Skulltula later are read too: the soil spots
// (Obj_Makekinsuta), the crates (Obj_Kibako2) and the trees (En_Wood02).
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

struct GSEntry {
    float x;
    float z;
    int idx;
    int mask;
};

std::vector<GSEntry> sList;
int sKeyScene = -1;
int sKeyRooms = -1;
int sKeyMQ = -1;
const void* sKeyRoomList = nullptr;

// Same maths as EnSw_Init: which bit of gsFlags is this Gold Skulltula
bool Identify(uint16_t params, int* idx, int* mask) {
    int p = params;

    if (p & 0x8000) {
        int type = (((p - 0x8000) & 0xE000) >> 0xD) + 1;

        p = (p & 0x1FFF) | (type << 0xD);
    }
    p &= 0xFFFF;
    int i = (p & 0x1F00) >> 8;
    if (((p & 0xE000) >> 0xD) > 0) {
        i -= 1;
    }
    *idx = i;
    *mask = p & 0xFF;
    return i >= 0 && i < 24 && *mask != 0;
}

void AddEntry(std::set<int>& seen, float x, float z, uint16_t params) {
    int idx, mask;

    if (!Identify(params, &idx, &mask)) {
        return;
    }
    int key = idx * 256 + mask;
    if (!seen.insert(key).second) {
        return;
    }
    sList.push_back({ x, z, idx, mask });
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

            if (id == ACTOR_EN_SW) {
                AddEntry(seen, e.pos.x, e.pos.z, params);
            } else if (id == ACTOR_OBJ_MAKEKINSUTA) {
                AddEntry(seen, e.pos.x, e.pos.z, params | 0x8000);
            } else if (id == ACTOR_OBJ_KIBAKO2) {
                if ((params & 0x8000) == 0 && (params & 0xFF) != 0) {
                    AddEntry(seen, e.pos.x, e.pos.z, params | 0x8000);
                }
            } else if (id == ACTOR_EN_WOOD02) {
                if (((params >> 8) & 0xFF) >= 0x64 && e.rot.z != 0) {
                    AddEntry(seen, e.pos.x, e.pos.z, (uint16_t)((e.rot.z & 0x1FFF) | 0xE000));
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

extern "C" int GoldSkulltulaMap_Count(PlayState* play) {
    if (play == nullptr || play->roomList == nullptr || play->numRooms == 0) {
        return 0;
    }
    if (sKeyScene != play->sceneNum || sKeyRooms != play->numRooms || sKeyRoomList != (const void*)play->roomList ||
        sKeyMQ != (int)ResourceMgr_IsGameMasterQuest()) {
        Rebuild(play);
    }
    return (int)sList.size();
}

extern "C" int GoldSkulltulaMap_Get(int i, float* x, float* z, int* idx, int* mask) {
    if (i < 0 || i >= (int)sList.size()) {
        return 0;
    }
    *x = sList[i].x;
    *z = sList[i].z;
    *idx = sList[i].idx;
    *mask = sList[i].mask;
    return 1;
}
'''

FUNC = '''// THAI: Gold Skulltulas on the round / big minimap (setting "Gold Skulltulas on Minimap").
// 1 = only the Gold Skulltulas that are loaded in the scene right now (En_Sw) and not collected yet, gold dots.
// 2 = every Gold Skulltula of the scene (list built in GoldSkulltulaMap.cpp), grey when it is not there right now
//     (other time of day, still in the soil, in a crate or tree...). Collected ones are never shown.
// Dots that fall outside the round map are pinned to its edge.
int GoldSkulltulaMap_Count(PlayState* play);
int GoldSkulltulaMap_Get(int i, float* x, float* z, int* idx, int* mask);

static void Minimap_DrawGoldSkulltulaDot(PlayState* play, f32 wx, f32 wz, u8 cr, u8 cg, u8 cb) {
    f32 tx, ty, ox, oy;

    Minimap_WorldToTexel(wx, wz, &tx, &ty);
    Minimap_TexelToOffset(tx, ty, &ox, &oy);
    Minimap_ClampOffset(&ox, &oy, MM_RADIUS - 3.5f);
    Minimap_DrawDisc(play, ox, oy, sMMBig ? 4.0f : 3.2f, 12, 0, 0, 0, 255);
    Minimap_DrawDisc(play, ox, oy, sMMBig ? 3.0f : 2.2f, 12, cr, cg, cb, 255);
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
                Minimap_DrawGoldSkulltulaDot(play, x, z, 150, 150, 150);
            }
        }
    }

    for (actor = play->actorCtx.actorLists[ACTORCAT_NPC].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_EN_SW && actor->update != NULL) {
            Minimap_DrawGoldSkulltulaDot(play, actor->world.pos.x, actor->world.pos.z, 255, 200, 0);
        }
    }
}

'''

MENU_ADD = '''    static const std::map<int32_t, const char*> touchGoldSkulltulaMap = {
        { 0, T("Off") },
        { 1, T("In Scene Only") },
        { 2, T("All (Grey = Not There Now)") },
    };
    AddWidget(path, T("Gold Skulltulas on Minimap"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapGoldSkulltula"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Gold dots on the round minimap and the big map. In Scene Only: the Gold Skulltulas "
                                "that are loaded now and not collected yet. All: every Gold Skulltula of the scene "
                                "that you have not collected, grey when it is not there now (other time of day, in "
                                "the soil, crate or tree)."))
                     .ComboMap(touchGoldSkulltulaMap)
                     .DefaultIndex(1));
'''

TH_ADD = '''{ "In Scene Only", "เฉพาะในฉาก" },
{ "All (Grey = Not There Now)", "ทุกตัว (สีเทา = ตอนนี้ยังไม่มี)" },
{ "Gold Skulltulas on Minimap", "สกัลทูล่าทองคำบนมินิแมพ" },
{ "Gold dots on the round minimap and the big map. In Scene Only: the Gold Skulltulas that are loaded now and not collected yet. All: every Gold Skulltula of the scene that you have not collected, grey when it is not there now (other time of day, in the soil, crate or tree).", "จุดสีทองบนมินิแมพวงกลมและแผนที่ใหญ่ เฉพาะในฉาก: ตัวที่โหลดอยู่ตอนนี้และยังไม่ได้เก็บ ทุกตัว: ทุกตัวของฉากนี้ที่ยังไม่ได้เก็บ เป็นสีเทาเมื่อตอนนี้ยังไม่มี (เวลาอื่น อยู่ในดิน ลัง หรือต้นไม้)" },
'''

# --- ไฟล์ใหม่
os.makedirs(os.path.dirname(NEWCPP), exist_ok=True)
open(NEWCPP, 'wb').write(CPP.encode('utf-8'))
print('ok: ' + NEWCPP)

# --- z_map_exp.c
crlf, s = load(MAP)
if 'GoldSkulltulaMap_Count' in s:
    print('skip: ' + MAP)
else:
    end = '// Player (dot in the middle) and the bar for the spot you came in from.\nvoid Minimap_DrawCompassIcons'
    if s.count(end) != 1:
        die('หาจุดแทรกใน ' + MAP + ' ไม่เจอ')
    if 'Minimap_DrawGoldSkulltulas' in s:
        # เวอร์ชันเก่า: เอาบล็อกเก่าออกก่อน
        m = re.search(r'// THAI: Gold Skulltulas on the round / big minimap\..*?(?=' + re.escape(end) + ')', s, re.S)
        if not m:
            die('เจอแพตช์เก่าแต่หาขอบบล็อกไม่เจอ')
        s = s[:m.start()] + FUNC + s[m.end():]
    else:
        b = '        // Player: a dot with a thin dark outline'
        if s.count(b) != 1:
            die('หาจุดแทรกใน ' + MAP + ' ไม่เจอ (2)')
        s = s.replace(end, FUNC + end, 1)
        s = s.replace(b, '        Minimap_DrawGoldSkulltulas(play);\n\n' + b, 1)
    save(MAP, s, crlf)
    print('ok: ' + MAP)

# --- เมนู
crlf, s = load(MENU)
if 'touchGoldSkulltulaMap' in s:
    print('skip: ' + MENU)
else:
    old = re.search(r'    AddWidget\(path, T\("Show Gold Skulltulas on Minimap"\).*?\.DefaultValue\(true\)\);\n', s, re.S)
    if old:
        s = s[:old.start()] + MENU_ADD + s[old.end():]
    else:
        a = '    AddWidget(path, T("Circular Minimap Size: %d %%"), WIDGET_CVAR_SLIDER_INT)'
        if s.count(a) != 1:
            die('หาจุดแทรกใน ' + MENU + ' ไม่เจอ')
        s = s.replace(a, MENU_ADD + a, 1)
    save(MENU, s, crlf)
    print('ok: ' + MENU)

# --- คำแปลไทย
crlf, s = load(THAI)
if 'In Scene Only' in s:
    print('skip: ' + THAI)
else:
    if not s.endswith('\n'):
        s += '\n'
    s += TH_ADD
    save(THAI, s, crlf)
    print('ok: ' + THAI)

print('เสร็จ')
