// THAI: list of every Gold Skulltula of the current scene, for the minimap (see Minimap_DrawGoldSkulltulas in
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
    if ((p & 0xE000) == 0) {
        return false; // an ordinary Skullwalltula
    }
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
