// THAI: list of every Piece of Heart of the current scene, for the minimap (see Minimap_DrawHeartPieces in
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
