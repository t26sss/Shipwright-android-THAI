#include <ship/Context.h>
#include <ship/config/Config.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/ShipInit.hpp"
#include "soh/SohGui/MenuTypes.h"
#include "soh/SohGui/UIWidgets.hpp"
#include "soh/util.h"
#include "soh/Enhancements/gameconsole.h"
#include "soh/SohGui/ThaiText.h"

extern "C" {
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "z64.h"
#include "soh/Enhancements/enhancementTypes.h"
void Sram_InitDebugSave(void);
void Select_LoadGame(SelectContext* selectContext, s32 entranceIndex);
}

#define CVAR_BOOTSEQUENCE_NAME CVAR_SETTING("BootSequence")
#define CVAR_BOOTSEQUENCE_DEFAULT BOOTSEQUENCE_DEFAULT
#define CVAR_BOOTSEQUENCE_VALUE CVarGetInteger(CVAR_BOOTSEQUENCE_NAME, CVAR_BOOTSEQUENCE_DEFAULT)

typedef struct WarpPoint {
    s32 entranceId;
    s8 roomNum;
    Vec3f pos;
    s16 rotY;
    bool bootToPoint;
} WarpPoint;
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Vec3f, x, y, z)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(WarpPoint, entranceId, roomNum, pos, rotY, bootToPoint)
std::map<std::string, WarpPoint> warpPoints;

void LoadConfig() {
    auto allConfig = Ship::Context::GetRawInstance()->GetConfig()->GetNestedJson();
    if (allConfig.find("WarpPoints") == allConfig.end() || !allConfig["WarpPoints"].is_object()) {
        allConfig["WarpPoints"] = nlohmann::json::object();
    }
    warpPoints = allConfig["WarpPoints"];
}

void SaveConfig() {
    auto allConfig = Ship::Context::GetRawInstance()->GetConfig()->GetNestedJson();
    allConfig["WarpPoints"] = warpPoints;
    Ship::Context::GetRawInstance()->GetConfig()->SetBlock("WarpPoints", warpPoints);
    Ship::Context::GetRawInstance()->GetConfig()->Save();
}

void Warp(WarpPoint& warpPoint) {
    if (gPlayState == NULL) {
        // If gPlayState is NULL, it means the user opted into BootToWarpPoint and the game is starting up.
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        gSaveContext.fileNum = 0xFE; // temporary file so that this will respect debug save file option
        Sram_InitDebugSave();
        gSaveContext.magicFillTarget = gSaveContext.magic;
        gSaveContext.magic = 0;
        gSaveContext.magicCapacity = 0;
        gSaveContext.magicLevel = gSaveContext.magic;
        gSaveContext.fileNum = 0xFF;
        gSaveContext.sceneLayer = 0;
        gSaveContext.cutsceneIndex = 0;
        gSaveContext.linkAge = 0;
        gSaveContext.nightFlag = 0;
        gSaveContext.skyboxTime = gSaveContext.dayTime = 0x8000;

        // Copied from Select_LoadGame
        for (int buttonIndex = 0; buttonIndex < ARRAY_COUNT(gSaveContext.buttonStatus); buttonIndex++) {
            gSaveContext.buttonStatus[buttonIndex] = BTN_ENABLED;
        }
        gSaveContext.nextHudVisibilityMode = gSaveContext.hudVisibilityMode = gSaveContext.hudVisibilityModeTimer = 0;
        gSaveContext.forceRisingButtonAlphas = 0;
        Audio_QueueSeqCmd(SEQ_PLAYER_BGM_MAIN << 24 | NA_BGM_STOP);
        gSaveContext.entranceIndex = warpPoint.entranceId;

        gSaveContext.seqId = (u8)NA_BGM_DISABLED;
        gSaveContext.natureAmbienceId = 0xFF;
        gSaveContext.showTitleCard = true;
        gWeatherMode = 0;
        gGameState->running = false;
        SET_NEXT_GAMESTATE(gGameState, Play_Init, PlayState);
        GameInteractor_ExecuteOnLoadGame(gSaveContext.fileNum);
    } else {
        gPlayState->nextEntranceIndex = warpPoint.entranceId;
        gPlayState->transitionTrigger = TRANS_TRIGGER_START;
        gPlayState->transitionType = TRANS_TYPE_INSTANT;
    }
    gSaveContext.respawn[RESPAWN_MODE_DOWN].entranceIndex = warpPoint.entranceId;
    gSaveContext.respawn[RESPAWN_MODE_DOWN].roomIndex = warpPoint.roomNum;
    gSaveContext.respawn[RESPAWN_MODE_DOWN].pos = warpPoint.pos;
    gSaveContext.respawn[RESPAWN_MODE_DOWN].yaw = warpPoint.rotY;
    gSaveContext.respawn[RESPAWN_MODE_DOWN].playerParams = 0xDFF;
    gSaveContext.nextTransitionType = TRANS_TYPE_FADE_BLACK_FAST;
    gSaveContext.respawnFlag = 1;
    static HOOK_ID hookId = 0;
    hookId = REGISTER_VB_SHOULD(VB_INFLICT_VOID_DAMAGE, {
        *should = false;
        GameInteractor::Instance->UnregisterGameHookForID<GameInteractor::OnVanillaBehavior>(hookId);
    });
}

static std::string warpNameInput = "";
static std::string warpPendingDelete = ""; // THAI: delete needs a second tap (a stray finger is easy on a phone)

// THAI: name for "save here" without typing: the scene name (+ room), made unique with a number.
static std::string AutoWarpName() {
    std::string base = SohUtils::GetSceneName(gPlayState->sceneNum);
    if (gPlayState->roomCtx.curRoom.num != 0) {
        base += " (" + std::to_string(gPlayState->roomCtx.curRoom.num) + ")";
    }
    std::string name = base;
    for (int n = 2; warpPoints.find(name) != warpPoints.end(); n++) {
        name = base + " #" + std::to_string(n);
    }
    return name;
}

static void AddWarpPointHere(const std::string& name) {
    Player* player = GET_PLAYER(gPlayState);
    warpPoints[name] = WarpPoint{
        .entranceId = gSaveContext.entranceIndex,
        .roomNum = gPlayState->roomCtx.curRoom.num,
        .pos = player->actor.world.pos,
        .rotY = player->actor.shape.rot.y,
    };
    SaveConfig();
}

// THAI: made for a phone - big buttons with a text label (no icon-only buttons), a "save here" button that needs no
// keyboard, and delete asks for a second tap.
void WarpPointsWidget(WidgetInfo& info) {
    ImGui::SeparatorText(SohGui::T("Warp Points"));
    const float btnH = ImGui::GetFrameHeight() * 1.7f;
    const float gap = ImGui::GetStyle().ItemSpacing.x;

    if (gPlayState != NULL && GET_PLAYER(gPlayState) != NULL) {
        // one tap: save this spot under the scene name
        if (UIWidgets::Button(
                (std::string(ICON_FA_PLUS " ") + SohGui::T("Save Here (Auto Name)")).c_str(),
                { .size = ImVec2(ImGui::GetContentRegionAvail().x, btnH), .color = UIWidgets::Colors::Green })) {
            AddWarpPointHere(AutoWarpName());
        }

        // or type a name
        UIWidgets::InputString("##WarpPointNameInput", &warpNameInput,
                               {
                                   .size = ImVec2(ImGui::GetContentRegionAvail().x - btnH - gap, 0.0f),
                                   .placeholder = SohGui::T("Enter warp point name..."),
                               });

        ImGui::SameLine();
        bool isEmpty = warpNameInput.empty();
        if (isEmpty) {
            ImGui::BeginDisabled();
        }
        if (UIWidgets::Button(ICON_FA_PLUS, { .size = ImVec2(btnH, 0.0f) })) {
            AddWarpPointHere(warpNameInput);
            warpNameInput = "";
        }
        if (isEmpty) {
            ImGui::EndDisabled();
        }
    }

    // List of warp points: the name, then Warp / Boot / Delete as three wide buttons
    for (auto it = warpPoints.begin(); it != warpPoints.end();) {
        ImGui::PushID(it->first.c_str());
        ImGui::Spacing();

        ImGui::AlignTextToFramePadding();
        ImGui::TextWrapped("%s", it->first.c_str());
        if (it->second.bootToPoint) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.85f, 0.55f, 0.0f, 1.0f), "%s", SohGui::T("[Boot]"));
        }

        const float w = (ImGui::GetContentRegionAvail().x - gap * 2.0f) / 3.0f;

        if (gPlayState == NULL) {
            ImGui::BeginDisabled();
        }
        if (UIWidgets::Button((std::string(ICON_FA_PLANE " ") + SohGui::T("Warp")).c_str(),
                              { .size = ImVec2(w, btnH) })) {
            // Warp to this point
            warpPendingDelete = "";
            Warp(it->second);
        }
        if (gPlayState == NULL) {
            ImGui::EndDisabled();
        }

        ImGui::SameLine();
        if (UIWidgets::Button((std::string(ICON_FA_REFRESH " ") + SohGui::T("Boot")).c_str(),
                              { .size = ImVec2(w, btnH),
                                .color = it->second.bootToPoint ? UIWidgets::Colors::Green : UIWidgets::Colors::Orange })) {
            // tap again on the active boot point to clear it
            bool wasBoot = it->second.bootToPoint;
            for (auto& wp : warpPoints) {
                wp.second.bootToPoint = false;
            }
            it->second.bootToPoint = !wasBoot;
            warpPendingDelete = "";
            SaveConfig();
        }

        ImGui::SameLine();
        bool confirming = warpPendingDelete == it->first;
        std::string delLabel = std::string(ICON_FA_TRASH " ") + SohGui::T(confirming ? "Tap again to delete" : "Delete");
        if (UIWidgets::Button(delLabel.c_str(), { .size = ImVec2(w, btnH), .color = UIWidgets::Colors::Red })) {
            if (confirming) {
                warpPendingDelete = "";
                it = warpPoints.erase(it);
                SaveConfig();
                ImGui::PopID();
                continue;
            }
            warpPendingDelete = it->first;
        }
        ImGui::PopID();

        ++it;
    }
}

void RegisterWarping() {
    static bool loadedConfig = false;
    if (!loadedConfig) {
        LoadConfig();
        loadedConfig = true;
    }

    COND_HOOK(OnZTitleUpdate, CVAR_BOOTSEQUENCE_VALUE == BOOTSEQUENCE_DEBUGWARPSCREEN, [](void* gameState) {
        TitleContext* titleContext = (TitleContext*)gameState;

        gSaveContext.seqId = (u8)NA_BGM_DISABLED;
        gSaveContext.natureAmbienceId = 0xFF;
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        titleContext->state.running = false;
        SET_NEXT_GAMESTATE(&titleContext->state, Select_Init, SelectContext);
    });

    COND_HOOK(OnZTitleUpdate, CVAR_BOOTSEQUENCE_VALUE == BOOTSEQUENCE_WARPPOINT, [](void* gameState) {
        for (auto& wp : warpPoints) {
            if (wp.second.bootToPoint) {
                Warp(wp.second);
                return;
            }
        }

        // Fallback to Debug Warp Screen if no warp point is set to boot to
        TitleContext* titleContext = (TitleContext*)gameState;

        gSaveContext.seqId = (u8)NA_BGM_DISABLED;
        gSaveContext.natureAmbienceId = 0xFF;
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        titleContext->state.running = false;
        SET_NEXT_GAMESTATE(&titleContext->state, Select_Init, SelectContext);
    });
}

static RegisterShipInitFunc initFunc(RegisterWarping, { CVAR_BOOTSEQUENCE_NAME });
