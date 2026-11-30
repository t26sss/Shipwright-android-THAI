// Achievements: a RetroAchievements-style system for Ship of Harkinian (Thai edition).
//
// - The list of achievements (names/descriptions in English and Thai, points) lives in AchievementData.inc
// - Icons live in soh/assets/custom/textures/achievements/achNNN.rgba32.png (+ achNNN_lock.rgba32.png)
// - Unlocks are stored globally (not per save file) as CVars: gAchievements.<key> = unix time.
// - "Polled" achievements are state based and are checked a few times per second while in-game.
// - "Event" achievements (boss fights etc.) are unlocked by hooks registered in RegisterAchievementHooks.
// - Achievements without a detection rule yet are still listed (locked) and can't be unlocked.

#include "Achievements.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <cfloat>
#include <ctime>
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>
#include <unordered_set>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>
#include <ship/window/gui/Gui.h>
#include <fast/Fast3dGui.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/SohGui/ThaiText.h"

extern "C" {
#include "z64.h"
#include "macros.h"
#include "functions.h"
#include "variables.h"
#include "src/overlays/actors/ovl_Boss_Goma/z_boss_goma.h"
extern PlayState* gPlayState;
// Gohma action functions (non-static in z_boss_goma.c)
extern void BossGoma_FloorMain(BossGoma*, PlayState*);
extern void BossGoma_WallClimb(BossGoma*, PlayState*);
extern void BossGoma_CeilingMoveToCenter(BossGoma*, PlayState*);
extern void BossGoma_CeilingIdle(BossGoma*, PlayState*);
extern void BossGoma_CeilingPrepareSpawnGohmas(BossGoma*, PlayState*);
extern void BossGoma_CeilingSpawnGohmas(BossGoma*, PlayState*);
}

namespace Achievements {

struct Def {
    int num;
    const char* nameEN;
    const char* nameTH;
    const char* descEN;
    const char* descTH;
    int points;
};

static const std::vector<Def>& GetDefs() {
    static const std::vector<Def> defs = {
#define ACH(num, nameEN, nameTH, descEN, descTH, points) { num, nameEN, nameTH, descEN, descTH, points },
#include "AchievementData.inc"
#undef ACH
    };
    return defs;
}

static const Def* FindDef(int num) {
    for (const auto& d : GetDefs()) {
        if (d.num == num) {
            return &d;
        }
    }
    return nullptr;
}

static bool InGame() {
    return gPlayState != nullptr && gSaveContext.fileNum >= 0 && gSaveContext.fileNum < 3;
}

#define HAS_ITEM(item) (INV_CONTENT(item) == (item))

// State based achievements: num -> condition. Checked a few times per second while playing.
static const std::unordered_map<int, std::function<bool()>>& GetPolls() {
    static const std::unordered_map<int, std::function<bool()>> polls = {
        // Story / quest items
        { 2, [] { return CHECK_QUEST_ITEM(QUEST_KOKIRI_EMERALD) != 0; } },
        { 7, [] { return CHECK_QUEST_ITEM(QUEST_GORON_RUBY) != 0; } },
        { 9, [] { return CHECK_QUEST_ITEM(QUEST_ZORA_SAPPHIRE) != 0; } },
        { 4, [] { return Flags_GetEventChkInf(EVENTCHKINF_OBTAINED_ZELDAS_LETTER) != 0; } },
        { 3, [] { return Flags_GetEventChkInf(EVENTCHKINF_TALON_WOKEN_IN_CASTLE) != 0; } },
        { 5, [] { return CUR_UPG_VALUE(UPG_STRENGTH) >= 1; } },
        { 10, [] { return HAS_ITEM(ITEM_OCARINA_TIME); } },
        { 11, [] { return gSaveContext.linkAge == LINK_AGE_ADULT; } },
        // Medallions
        { 14, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_FOREST) != 0; } },
        { 16, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_FIRE) != 0; } },
        { 20, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_WATER) != 0; } },
        { 22, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_SHADOW) != 0; } },
        { 27, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_SPIRIT) != 0; } },
        // Equipment
        { 17, [] { return CHECK_OWNED_EQUIP(EQUIP_TYPE_BOOTS, EQUIP_INV_BOOTS_IRON) != 0; } },
        { 18, [] { return CHECK_OWNED_EQUIP(EQUIP_TYPE_TUNIC, EQUIP_INV_TUNIC_ZORA) != 0; } },
        { 65, [] { return CHECK_OWNED_EQUIP(EQUIP_TYPE_TUNIC, EQUIP_INV_TUNIC_GORON) != 0; } },
        { 70, [] { return CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_BIGGORON) != 0; } },
        { 23, [] { return CHECK_QUEST_ITEM(QUEST_GERUDO_CARD) != 0; } },
        { 25, [] { return CUR_UPG_VALUE(UPG_STRENGTH) >= 2; } },
        { 77, [] { return gSaveContext.isDoubleDefenseAcquired != 0; } },
        // Items
        { 48, [] { return HAS_ITEM(ITEM_BOMBCHU); } },
        { 49, [] { return HAS_ITEM(ITEM_DINS_FIRE); } },
        { 51, [] { return HAS_ITEM(ITEM_BEAN); } },
        { 53, [] { return HAS_ITEM(ITEM_FARORES_WIND); } },
        { 58, [] { return HAS_ITEM(ITEM_HOOKSHOT) || HAS_ITEM(ITEM_LONGSHOT); } },
        { 67, [] { return HAS_ITEM(ITEM_ARROW_FIRE); } },
        { 69, [] { return HAS_ITEM(ITEM_LENS); } },
        { 73, [] { return HAS_ITEM(ITEM_NAYRUS_LOVE); } },
        { 63,
          [] {
              return gSaveContext.inventory.items[SLOT_BOTTLE_1] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_2] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_3] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_4] != ITEM_NONE;
          } },
        { 74,
          [] {
              for (int q = QUEST_SONG_MINUET; q <= QUEST_SONG_STORMS; q++) {
                  if (!CHECK_QUEST_ITEM(q)) {
                      return false;
                  }
              }
              return true;
          } },
        { 75, [] { return gSaveContext.healthCapacity >= 20 * 16; } },
        // Gold Skulltula tokens (counts collected tokens)
        { 78, [] { return gSaveContext.inventory.gsTokens >= 10; } },
        { 79, [] { return gSaveContext.inventory.gsTokens >= 20; } },
        { 80, [] { return gSaveContext.inventory.gsTokens >= 30; } },
        { 81, [] { return gSaveContext.inventory.gsTokens >= 40; } },
        { 82, [] { return gSaveContext.inventory.gsTokens >= 50; } },
        { 83, [] { return gSaveContext.inventory.gsTokens >= 100; } },
        // Side quests and minigames (vanilla save flags, same ones the randomizer's check tracker uses)
        { 24, [] { return Flags_GetItemGetInf(ITEMGETINF_OBTAINED_NUT_UPGRADE_FROM_STAGE) != 0; } },
        { 54, [] { return Flags_GetItemGetInf(ITEMGETINF_OBTAINED_STICK_UPGRADE_FROM_STAGE) != 0; } },
        { 40, [] { return Flags_GetInfTable(INFTABLE_BOUGHT_STICK_UPGRADE) != 0; } },
        { 50, [] { return Flags_GetInfTable(INFTABLE_BOUGHT_NUT_UPGRADE) != 0; } },
        { 38, [] { return Flags_GetItemGetInf(29) != 0; } },  // Lost Woods target game (Bullet Bag)
        { 39, [] { return Flags_GetItemGetInf(23) != 0; } },  // Lost Woods ocarina memory game
        { 32, [] { return Flags_GetItemGetInf(ITEMGETINF_0D) != 0; } }, // Shooting gallery as child
        { 64, [] { return Flags_GetItemGetInf(ITEMGETINF_0E) != 0; } }, // Shooting gallery as adult
        { 42, [] { return Flags_GetItemGetInf(12) != 0; } },  // Anju's cuccos (child)
        { 36, [] { return Flags_GetItemGetInf(2) != 0; } },   // Talon's cuccos
        { 47, [] { return Flags_GetItemGetInf(17) != 0; } },  // Bombchu bowling first prize (Bomb Bag)
        { 44, [] { return Flags_GetInfTable(INFTABLE_11E) != 0; } }, // Rolling Goron (Bomb Bag)
        { 33, [] { return Flags_GetInfTable(INFTABLE_191) != 0; } }, // Lost dog
        { 71, [] { return Flags_GetItemGetInf(15) != 0; } },  // Horseback archery 1500 points
        { 52, [] { return Flags_GetEventChkInf(EVENTCHKINF_OBTAINED_SILVER_SCALE) != 0; } },
        { 35, [] { return Flags_GetEventChkInf(EVENTCHKINF_CAUGHT_BY_CASTLE_GUARDS) != 0; } },
        { 68,
          [] {
              return Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_CHOIR) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_ZL) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_EPONA) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_SUNS) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_SARIA) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_SOT) &&
                     Flags_GetEventChkInf(EVENTCHKINF_SONGS_FOR_FROGS_STORMS);
          } },
        { 37,
          [] {
              for (int slot : { SLOT_BOTTLE_1, SLOT_BOTTLE_2, SLOT_BOTTLE_3, SLOT_BOTTLE_4 }) {
                  u8 item = gSaveContext.inventory.items[slot];
                  if (item == ITEM_MILK_BOTTLE || item == ITEM_MILK_HALF) {
                      return true;
                  }
              }
              return false;
          } },
        // Minigames / records stored in the save (high scores) and other flags
        { 12,
          [] {
              Player* player = GET_PLAYER(gPlayState);
              return gPlayState->sceneNum == SCENE_HYRULE_FIELD && player != nullptr && player->rideActor != nullptr;
          } },
        { 31, [] { return gSaveContext.ship.stats.gameComplete; } },
        { 56,
          [] {
              return Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_KEATON_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_SKULL_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_SPOOKY_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_BUNNY_HOOD_FEE);
          } },
        { 59, [] { return HIGH_SCORE(HS_DAMPE_RACE) != 0 && HIGH_SCORE(HS_DAMPE_RACE) <= 60; } },
        { 62, [] { return HIGH_SCORE(HS_POE_POINTS) >= 1000; } },
        { 76, [] { return HIGH_SCORE(HS_MARATHON) != 0 && HIGH_SCORE(HS_MARATHON) < 90; } },
        { 84, [] { return (HIGH_SCORE(HS_FISHING) & HS_FISH_PRIZE_CHILD) != 0; } },
        { 85, [] { return (HIGH_SCORE(HS_FISHING) & HS_FISH_PRIZE_ADULT) != 0; } },
        { 86, [] { return (HIGH_SCORE(HS_FISHING) & HS_FISH_STOLE_HAT) != 0; } },
        { 72,
          [] {
              // Ice Arrows chest at the end of Gerudo Training Ground (chest flag 0x0C)
              return (gSaveContext.sceneFlags[SCENE_GERUDO_TRAINING_GROUND].chest & (1 << 0x0C)) != 0 ||
                     (gPlayState->sceneNum == SCENE_GERUDO_TRAINING_GROUND && Flags_GetTreasure(gPlayState, 0x0C));
          } },
        // Bonus
        { 98,
          [] {
              return CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_KOKIRI) ||
                     CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_MASTER) ||
                     CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_BIGGORON);
          } },
    };
    return polls;
}

// Achievements unlocked by game hooks (boss fights, game completion)
static bool IsEventDriven(int num) {
    static const std::unordered_set<int> events = { 1, 6, 8, 15, 19, 31, 88, 89, 91, 93, 94 };
    return events.count(num) > 0;
}

static bool IsSupported(int num) {
    return IsEventDriven(num) || GetPolls().count(num) > 0;
}

// Keep the old key for the bonus achievement so earlier unlocks are not lost.
static std::string CvarName(int num) {
    return num == 98 ? "gAchievements.first_blade" : "gAchievements.ach_" + std::to_string(num);
}

// Achievements waiting to be shown by the ToastWindow (front = currently on screen).
static std::vector<const Def*> sToastQueue;

bool IsUnlocked(int num) {
    return CVarGetInteger(CvarName(num).c_str(), 0) != 0;
}

void Unlock(int num) {
    const Def* def = FindDef(num);
    if (def == nullptr || IsUnlocked(num)) {
        return;
    }
    CVarSetInteger(CvarName(num).c_str(), static_cast<int32_t>(std::time(nullptr)));
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();

    sToastQueue.push_back(def);
}

void ResetAll() {
    for (const auto& d : GetDefs()) {
        CVarClear(CvarName(d.num).c_str());
    }
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

// ---------------------------------------------------------------------------------------------
// Icons
// ---------------------------------------------------------------------------------------------

// Icons are loaded the first time they are needed. Names: ACH_001, ACH_001_LOCK ...
static ImTextureID GetIcon(const Def& d, bool unlocked) {
    auto gui = std::dynamic_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    static std::unordered_set<std::string> loaded;

    char buf[48];
    snprintf(buf, sizeof(buf), unlocked ? "ACH_%03d" : "ACH_%03d_LOCK", d.num);
    std::string name = buf;

    if (loaded.insert(name).second) {
        if (d.num == 98) {
            // The bonus achievement has no custom icon: use the in-game Kokiri Sword (dimmed when locked)
            gui->LoadGuiTexture(name, "__OTR__textures/icon_item_static/gItemIconSwordKokiriTex", "",
                                unlocked ? ImVec4(1, 1, 1, 1) : ImVec4(0.3f, 0.3f, 0.3f, 1));
        } else {
            snprintf(buf, sizeof(buf), unlocked ? "__OTR__textures/achievements/ach%03d"
                                                : "__OTR__textures/achievements/ach%03d_lock",
                     d.num);
            gui->LoadGuiTexture(name, buf, "", ImVec4(1, 1, 1, 1));
        }
    }
    return gui->GetTextureByName(name);
}

// ---------------------------------------------------------------------------------------------
// Flag watcher (debug helper)
// Shows, on screen, every save/scene flag that changes while you play. Do the thing an achievement
// needs (in the debug menu / by playing), screenshot the log, and the right flag can be read off it.
// Enable it in the Achievements window ("Flag watcher").
// ---------------------------------------------------------------------------------------------

struct FlagLogEntry {
    std::string text;
    double time;
};
static std::vector<FlagLogEntry> sFlagLog;
static std::mutex sFlagLogMutex;
static bool sWatcherOn = false;
static int sLogScene = 0;

static void FlagLog(const char* fmt, ...) {
    char msg[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    char line[160];
    snprintf(line, sizeof(line), "[S%02X] %s", sLogScene, msg);
    std::lock_guard<std::mutex> lock(sFlagLogMutex);
    sFlagLog.push_back({ line, ImGui::GetTime() });
    if (sFlagLog.size() > 80) {
        sFlagLog.erase(sFlagLog.begin());
    }
}

static void ClearFlagLog() {
    std::lock_guard<std::mutex> lock(sFlagLogMutex);
    sFlagLog.clear();
}

struct FlagSnapshot {
    bool valid;
    int scene;
    u16 eventChkInf[14];
    u16 itemGetInf[4];
    u16 infTable[30];
    u16 eventInf[4];
    s32 highScores[7];
    u8 items[24];
    u32 questItems;
    u32 upgrades;
    u16 equipment;
    s16 healthCapacity;
    s32 gsTokens;
    u32 swch;
    u32 chest;
    u32 clear;
    u32 collect;
};

static void DiffBits16(const char* label, const u16* before, const u16* after, int count) {
    for (int i = 0; i < count; i++) {
        u16 diff = before[i] ^ after[i];
        for (int b = 0; diff != 0 && b < 16; b++) {
            if (diff & (1 << b)) {
                FlagLog("%s 0x%02X %s", label, i * 16 + b, ((after[i] >> b) & 1) ? "SET" : "CLEAR");
            }
        }
    }
}

static void DiffBits32(const char* label, u32 before, u32 after) {
    u32 diff = before ^ after;
    for (int b = 0; diff != 0 && b < 32; b++) {
        if (diff & (1u << b)) {
            FlagLog("%s 0x%02X %s", label, b, ((after >> b) & 1) ? "SET" : "CLEAR");
        }
    }
}

static void UpdateFlagWatcher() {
    static FlagSnapshot prev = {};
    static int frameCounter = 0;
    if (++frameCounter >= 30) {
        frameCounter = 0;
        sWatcherOn = CVarGetInteger("gAchievements.FlagWatcher", 0) != 0;
    }
    if (!sWatcherOn || !InGame()) {
        prev.valid = false;
        return;
    }

    FlagSnapshot cur = {};
    cur.scene = gPlayState->sceneNum;
    memcpy(cur.eventChkInf, gSaveContext.eventChkInf, sizeof(cur.eventChkInf));
    memcpy(cur.itemGetInf, gSaveContext.itemGetInf, sizeof(cur.itemGetInf));
    memcpy(cur.infTable, gSaveContext.infTable, sizeof(cur.infTable));
    memcpy(cur.eventInf, gSaveContext.eventInf, sizeof(cur.eventInf));
    memcpy(cur.highScores, gSaveContext.highScores, sizeof(cur.highScores));
    memcpy(cur.items, gSaveContext.inventory.items, sizeof(cur.items));
    cur.questItems = gSaveContext.inventory.questItems;
    cur.upgrades = gSaveContext.inventory.upgrades;
    cur.equipment = gSaveContext.inventory.equipment;
    cur.healthCapacity = gSaveContext.healthCapacity;
    cur.gsTokens = gSaveContext.inventory.gsTokens;
    cur.swch = gPlayState->actorCtx.flags.swch;
    cur.chest = gPlayState->actorCtx.flags.chest;
    cur.clear = gPlayState->actorCtx.flags.clear;
    cur.collect = gPlayState->actorCtx.flags.collect;

    sLogScene = cur.scene;
    if (prev.valid) {
        DiffBits16("EventChkInf", prev.eventChkInf, cur.eventChkInf, 14);
        DiffBits16("ItemGetInf", prev.itemGetInf, cur.itemGetInf, 4);
        DiffBits16("InfTable", prev.infTable, cur.infTable, 30);
        DiffBits16("EventInf", prev.eventInf, cur.eventInf, 4);
        for (int i = 0; i < 7; i++) {
            if (prev.highScores[i] != cur.highScores[i]) {
                FlagLog("HighScore[%d] %d -> %d", i, (int)prev.highScores[i], (int)cur.highScores[i]);
            }
        }
        for (int i = 0; i < 24; i++) {
            if (prev.items[i] != cur.items[i]) {
                FlagLog("Item slot %d: 0x%02X -> 0x%02X", i, prev.items[i], cur.items[i]);
            }
        }
        DiffBits32("QuestItem", prev.questItems, cur.questItems);
        if (prev.upgrades != cur.upgrades) {
            FlagLog("Upgrades 0x%08X -> 0x%08X", (unsigned)prev.upgrades, (unsigned)cur.upgrades);
        }
        if (prev.equipment != cur.equipment) {
            FlagLog("OwnedEquip 0x%04X -> 0x%04X", prev.equipment, cur.equipment);
        }
        if (prev.healthCapacity != cur.healthCapacity) {
            FlagLog("HealthCapacity %d -> %d", prev.healthCapacity, cur.healthCapacity);
        }
        if (prev.gsTokens != cur.gsTokens) {
            FlagLog("GSTokens %d -> %d", (int)prev.gsTokens, (int)cur.gsTokens);
        }
        if (prev.scene != cur.scene) {
            FlagLog("Entered scene 0x%02X", cur.scene);
        } else {
            DiffBits32("Scene swch", prev.swch, cur.swch);
            DiffBits32("Scene chest", prev.chest, cur.chest);
            DiffBits32("Scene clear", prev.clear, cur.clear);
            DiffBits32("Scene collect", prev.collect, cur.collect);
        }
    }
    prev = cur;
    prev.valid = true;
}

static void DrawFlagWatcherOverlay() {
    if (!sWatcherOn) {
        return;
    }
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> lock(sFlagLogMutex);
        double now = ImGui::GetTime();
        for (auto it = sFlagLog.rbegin(); it != sFlagLog.rend() && lines.size() < 14; ++it) {
            if (now - it->time < 45.0) {
                lines.push_back(it->text);
            }
        }
    }
    if (lines.empty()) {
        return;
    }

    auto vp = ImGui::GetMainViewport();
    ImFont* font = ImGui::GetFont();
    const float size = ImGui::GetFontSize() * 0.8f;
    const float lineH = size + 2.0f;
    const float x = vp->Pos.x + vp->Size.x * 0.17f;
    const float y = vp->Pos.y + vp->Size.y * 0.14f;
    float w = 0.0f;
    for (const auto& l : lines) {
        w = std::max(w, font->CalcTextSizeA(size, FLT_MAX, 0.0f, l.c_str()).x);
    }

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(x - 4, y - 4), ImVec2(x + w + 4, y + lines.size() * lineH + 4), IM_COL32(0, 0, 0, 170),
                      4.0f);
    for (size_t i = 0; i < lines.size(); i++) {
        dl->AddText(font, size, ImVec2(x, y + i * lineH), i == 0 ? IM_COL32(255, 220, 80, 255) : IM_COL32_WHITE,
                    lines[i].c_str());
    }
}

// ---------------------------------------------------------------------------------------------
// Window (list of all achievements)
// ---------------------------------------------------------------------------------------------

void Window::DrawElement() {
    int earned = 0;
    int total = 0;
    int earnedPts = 0;
    int totalPts = 0;
    int supported = 0;
    for (const auto& d : GetDefs()) {
        total++;
        totalPts += d.points;
        if (IsSupported(d.num)) {
            supported++;
        }
        if (IsUnlocked(d.num)) {
            earned++;
            earnedPts += d.points;
        }
    }

    ImGui::Text(SohGui::T("%d / %d  (%d / %d pts)"), earned, total, earnedPts, totalPts);
    ImGui::ProgressBar(total ? static_cast<float>(earned) / total : 0.0f, ImVec2(-1, 0));
    ImGui::TextDisabled(SohGui::T("Detection implemented for %d of %d achievements"), supported, total);
    bool watcher = CVarGetInteger("gAchievements.FlagWatcher", 0) != 0;
    if (ImGui::Checkbox(SohGui::T("Flag watcher (debug: show changed flags on screen)"), &watcher)) {
        CVarSetInteger("gAchievements.FlagWatcher", watcher ? 1 : 0);
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
    if (watcher) {
        ImGui::SameLine();
        if (ImGui::Button(SohGui::T("Clear log"))) {
            ClearFlagLog();
        }
    }

    static bool sHideLocked = false;
    static bool sOnlySupported = false;
    ImGui::Checkbox(SohGui::T("Hide locked"), &sHideLocked);
    ImGui::SameLine();
    ImGui::Checkbox(SohGui::T("Only detectable"), &sOnlySupported);
    ImGui::Separator();

    const float iconSize = ImGui::GetFontSize() * 2.8f;

    for (const auto& d : GetDefs()) {
        bool unlocked = IsUnlocked(d.num);
        bool supportedNow = IsSupported(d.num);
        if ((sHideLocked && !unlocked) || (sOnlySupported && !supportedNow)) {
            continue;
        }

        ImGui::PushID(d.num);
        ImGui::Image(GetIcon(d, unlocked), ImVec2(iconSize, iconSize));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImVec4 titleColor = unlocked ? ImVec4(1.0f, 0.8f, 0.2f, 1.0f) : ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
        ImGui::TextColored(titleColor, "%s (%d)", d.nameTH, d.points);
        ImGui::TextWrapped("%s", d.descTH);
        ImGui::TextDisabled("%s", d.nameEN);
        if (unlocked) {
            time_t t = static_cast<time_t>(CVarGetInteger(CvarName(d.num).c_str(), 0));
            char buf[32] = "";
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", std::localtime(&t));
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "%s", buf);
        } else if (!supportedNow) {
            ImGui::TextDisabled("%s", SohGui::T("(not detectable yet)"));
        }
        ImGui::EndGroup();
        ImGui::Separator();
        ImGui::PopID();
    }

    if (ImGui::Button(SohGui::T("Reset all achievements"))) {
        ImGui::OpenPopup("ResetAchievementsConfirm");
    }
    if (ImGui::BeginPopupModal("ResetAchievementsConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s", SohGui::T("Really reset every achievement?"));
        if (ImGui::Button(SohGui::T("Yes"))) {
            ResetAll();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(SohGui::T("Cancel"))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ---------------------------------------------------------------------------------------------
// Toast (GTA style card, top center)
// ---------------------------------------------------------------------------------------------

void ToastWindow::Draw() {
    DrawFlagWatcherOverlay();

    if (sToastQueue.empty()) {
        return;
    }

    static float elapsed = 0.0f;
    const float slideIn = 0.4f;
    const float hold = 5.0f;
    const float slideOut = 0.5f;
    const float total = slideIn + hold + slideOut;

    const Def* def = sToastQueue.front();
    elapsed += ImGui::GetIO().DeltaTime;
    if (elapsed >= total) {
        elapsed = 0.0f;
        sToastQueue.erase(sToastQueue.begin());
        return;
    }

    // 0 -> 1 while sliding in, 1 while holding, 1 -> 0 while sliding out
    float t = 1.0f;
    if (elapsed < slideIn) {
        t = elapsed / slideIn;
    } else if (elapsed > slideIn + hold) {
        t = 1.0f - (elapsed - slideIn - hold) / slideOut;
    }
    const float ease = 1.0f - (1.0f - t) * (1.0f - t); // ease-out

    // Card: dark body, thick gold border with a label sitting on the top border, icon on the left,
    // big title and wrapped description. The card grows wider when the text is long.
    auto vp = ImGui::GetMainViewport();
    ImFont* font = ImGui::GetFont();
    const float unit = ImGui::GetFontSize();
    const float border = std::max(3.0f, unit * 0.4f);
    const float rounding = unit * 1.1f;
    const float pad = unit * 0.9f;
    const float iconSize = unit * 3.8f;
    const float legendSize = unit * 0.85f;
    const float titleSize = unit * 1.5f;
    const float descSize = unit * 0.9f;
    const float margin = border + 2.0f; // room around the card so the border is not clipped
    const float screenMargin = unit * 1.0f;

    char title[160];
    snprintf(title, sizeof(title), "%s (%d)", def->nameTH, def->points);
    const char* legend = "ปลดล็อคความสำเร็จ";

    const ImVec2 legendSz = font->CalcTextSizeA(legendSize, FLT_MAX, 0.0f, legend);
    const ImVec2 titleSz = font->CalcTextSizeA(titleSize, FLT_MAX, 0.0f, title);
    const ImVec2 descFull = font->CalcTextSizeA(descSize, FLT_MAX, 0.0f, def->descTH);

    const float textLeft = pad + iconSize + pad;
    const float maxCardW = std::min(vp->Size.x * 0.85f, unit * 48.0f);
    float textW = std::max({ unit * 14.0f, titleSz.x, std::min(descFull.x, unit * 26.0f) });
    textW = std::min(textW, maxCardW - textLeft - pad);
    const ImVec2 descSz = font->CalcTextSizeA(descSize, FLT_MAX, textW, def->descTH);

    const float cardW = textLeft + textW + pad;
    const float textTop = legendSize * 0.6f + pad * 0.4f;
    const float gap = unit * 0.2f;
    const float cardH = std::max(iconSize + pad * 2.0f, textTop + titleSz.y + gap + descSz.y + pad);

    const float winW = cardW + margin * 2.0f;
    const float winH = cardH + margin * 2.0f;
    const float y = vp->Pos.y + screenMargin - (1.0f - ease) * (winH + screenMargin);

    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, y), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(winW, winH));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));

    ImGui::Begin("AchievementToast", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground);

    // Colors (fade with the slide animation)
    auto col = [ease](float r, float g, float b, float a) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * ease));
    };
    const ImU32 bg = col(0.06f, 0.06f, 0.08f, 1.0f);
    const ImU32 gold = col(1.0f, 0.8f, 0.2f, 1.0f);
    const ImU32 black = col(0.0f, 0.0f, 0.0f, 1.0f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos();
    const ImVec2 p0(wp.x + margin, wp.y + margin);
    const ImVec2 p1(p0.x + cardW, p0.y + cardH);

    // Body + border
    dl->AddRectFilled(p0, p1, bg, rounding);
    dl->AddRect(p0, p1, gold, rounding, 0, border);

    // Label sitting on the top border (the border is cut behind it)
    const float lx = p0.x + (cardW - legendSz.x) * 0.5f;
    const float ly = p0.y - legendSz.y * 0.5f;
    dl->AddRectFilled(ImVec2(lx - pad * 0.6f, ly), ImVec2(lx + legendSz.x + pad * 0.6f, ly + legendSz.y), bg,
                      unit * 0.3f);
    dl->AddText(font, legendSize, ImVec2(lx, ly), gold, legend);

    // Icon in a black frame, vertically centered
    const ImVec2 i0(p0.x + pad, p0.y + (cardH - iconSize) * 0.5f);
    const ImVec2 i1(i0.x + iconSize, i0.y + iconSize);
    dl->AddRectFilled(i0, i1, black, unit * 0.2f);
    dl->AddImage(GetIcon(*def, true), i0, i1, ImVec2(0, 0), ImVec2(1, 1), col(1.0f, 1.0f, 1.0f, 1.0f));
    dl->AddRect(i0, i1, black, unit * 0.2f, 0, 3.0f);

    // Title (big) and description (small, wrapped)
    const float tx = p0.x + textLeft;
    const float ty = p0.y + textTop;
    dl->AddText(font, titleSize, ImVec2(tx, ty), col(1.0f, 1.0f, 1.0f, 1.0f), title);
    dl->AddText(font, descSize, ImVec2(tx, ty + titleSz.y + gap), col(0.8f, 0.8f, 0.8f, 1.0f), def->descTH, nullptr,
                textW);

    ImGui::End();
    ImGui::PopStyleColor(1);
    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------------------------

// Boss challenges. While Link is in a boss room we watch his health (damage / healing), the Lens of Truth,
// the Goron Tunic and water. When the boss dies, every rule for that boss whose conditions held is unlocked.
struct BossRule {
    int num;
    int16_t scene;
    int actor;
    bool noDamage;
    bool noHeal;
    bool threeHearts;
    bool noLens;
    bool noGoronTunic;
    bool noWater;
};

static const std::vector<BossRule>& GetBossRules() {
    //                          num scene                       actor                 dmg    heal   3hrt   lens   tunic  water
    static const std::vector<BossRule> rules = {
        { 8,  SCENE_JABU_JABU_BOSS,       ACTOR_BOSS_VA,        true,  false, false, false, false, false }, // Barinade
        { 91, SCENE_FOREST_TEMPLE_BOSS,   ACTOR_BOSS_GANONDROF, false, true,  true,  false, false, false }, // Phantom Ganon
        { 15, SCENE_FIRE_TEMPLE_BOSS,     ACTOR_BOSS_FD2,       false, false, false, false, true,  false }, // Volvagia
        { 19, SCENE_WATER_TEMPLE_BOSS,    ACTOR_BOSS_MO,        true,  false, false, false, false, true  }, // Morpha
        { 93, SCENE_WATER_TEMPLE_BOSS,    ACTOR_BOSS_MO,        true,  false, true,  false, false, true  }, // Morpha
        { 94, SCENE_SHADOW_TEMPLE_BOSS,   ACTOR_BOSS_SST,       false, true,  true,  true,  false, false }, // Bongo Bongo
    };
    return rules;
}

static struct {
    bool active = false;
    bool damaged = false;
    bool healed = false;
    bool lens = false;
    bool goronTunic = false;
    bool water = false;
    bool threeHearts = false;
    int lastHealth = 0;
} sBoss;

static bool IsBossScene(int16_t scene) {
    if (scene == SCENE_DODONGOS_CAVERN_BOSS) {
        return true;
    }
    for (const auto& r : GetBossRules()) {
        if (r.scene == scene) {
            return true;
        }
    }
    return false;
}

// Called every frame
static void TrackBossFight() {
    if (!InGame() || !IsBossScene(gPlayState->sceneNum)) {
        sBoss.active = false;
        return;
    }
    if (!sBoss.active) {
        sBoss = {};
        sBoss.active = true;
        sBoss.threeHearts = gSaveContext.healthCapacity <= 3 * 16;
        sBoss.lastHealth = gSaveContext.health;
    }
    if (gSaveContext.health < sBoss.lastHealth) {
        sBoss.damaged = true;
    } else if (gSaveContext.health > sBoss.lastHealth) {
        sBoss.healed = true;
    }
    sBoss.lastHealth = gSaveContext.health;

    if (gPlayState->actorCtx.lensActive) {
        sBoss.lens = true;
    }
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_TUNIC) == EQUIP_VALUE_TUNIC_GORON) {
        sBoss.goronTunic = true;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (player != nullptr && (player->stateFlags1 & PLAYER_STATE1_IN_WATER)) {
        sBoss.water = true;
    }
}

// Cartographer: every Map and Compass (Deku Tree .. Ice Cavern) and every Boss Key (5 temples + Ganon's Castle)
static bool HasAllDungeonItems() {
    for (int d : { SCENE_DEKU_TREE, SCENE_DODONGOS_CAVERN, SCENE_JABU_JABU, SCENE_FOREST_TEMPLE, SCENE_FIRE_TEMPLE,
                   SCENE_WATER_TEMPLE, SCENE_SPIRIT_TEMPLE, SCENE_SHADOW_TEMPLE, SCENE_BOTTOM_OF_THE_WELL,
                   SCENE_ICE_CAVERN }) {
        if (!CHECK_DUNGEON_ITEM(DUNGEON_MAP, d) || !CHECK_DUNGEON_ITEM(DUNGEON_COMPASS, d)) {
            return false;
        }
    }
    for (int d : { SCENE_FOREST_TEMPLE, SCENE_FIRE_TEMPLE, SCENE_WATER_TEMPLE, SCENE_SPIRIT_TEMPLE,
                   SCENE_SHADOW_TEMPLE, SCENE_INSIDE_GANONS_CASTLE }) {
        if (!CHECK_DUNGEON_ITEM(DUNGEON_KEY_BOSS, d)) {
            return false;
        }
    }
    return true;
}

// Queen Gohma: fail the run once she goes back up to the ceiling after the fight has started.
static bool sGohmaFightStarted = false;
static bool sGohmaRetreated = false;

// King Dodongo: fail the run if the number of bombs in the bag ever goes down inside the boss room.
static bool sDodongoBombUsed = false;
static int sLastBombCount = 0;

static void PollAchievements() {
    TrackBossFight();
    UpdateFlagWatcher();

    static int frameCounter = 0;
    if (!InGame()) {
        return;
    }
    // Check ~4 times a second
    if (++frameCounter < 5) {
        return;
    }
    frameCounter = 0;

    for (const auto& [num, check] : GetPolls()) {
        if (!IsUnlocked(num) && check()) {
            Unlock(num);
        }
    }

    if (gPlayState->sceneNum == SCENE_DODONGOS_CAVERN_BOSS) {
        int bombs = AMMO(ITEM_BOMB);
        if (bombs < sLastBombCount) {
            sDodongoBombUsed = true;
        }
        sLastBombCount = bombs;
    }
}

static void RegisterAchievementHooks() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(PollAchievements);

    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneInit>([](int16_t sceneNum) {
        sBoss.active = false; // restart boss-fight tracking in every new scene
        if (sceneNum == SCENE_DEKU_TREE_BOSS) {
            sGohmaFightStarted = false;
            sGohmaRetreated = false;
        } else if (sceneNum == SCENE_DODONGOS_CAVERN_BOSS) {
            sDodongoBombUsed = false;
            sLastBombCount = AMMO(ITEM_BOMB);
        }
    });

    // Gohma
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnActorUpdate>(ACTOR_BOSS_GOMA, [](void* refActor) {
        BossGoma* gohma = static_cast<BossGoma*>(refActor);
        if (gohma->actionFunc == BossGoma_FloorMain) {
            sGohmaFightStarted = true;
        } else if (sGohmaFightStarted &&
                   (gohma->actionFunc == BossGoma_WallClimb || gohma->actionFunc == BossGoma_CeilingMoveToCenter ||
                    gohma->actionFunc == BossGoma_CeilingIdle ||
                    gohma->actionFunc == BossGoma_CeilingPrepareSpawnGohmas ||
                    gohma->actionFunc == BossGoma_CeilingSpawnGohmas)) {
            sGohmaRetreated = true;
        }
    });
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnBossDefeat>(ACTOR_BOSS_GOMA, [](void* refActor) {
        if (sGohmaFightStarted && !sGohmaRetreated) {
            Unlock(1); // Spider Net
        }
    });

    // King Dodongo
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnBossDefeat>(ACTOR_BOSS_DODONGO,
                                                                                  [](void* refActor) {
        if (!sDodongoBombUsed) {
            Unlock(6); // Bombalicious
            if (sBoss.active && !sBoss.damaged && sBoss.threeHearts) {
                Unlock(89); // Dangerously Delicious
            }
        }
    });

    // Other bosses with challenge rules
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnBossDefeat>([](void* refActor) {
        if (!InGame() || !sBoss.active) {
            return;
        }
        int actorId = static_cast<Actor*>(refActor)->id;
        for (const auto& r : GetBossRules()) {
            if (r.actor != actorId || r.scene != gPlayState->sceneNum) {
                continue;
            }
            if ((r.noDamage && sBoss.damaged) || (r.noHeal && sBoss.healed) || (r.threeHearts && !sBoss.threeHearts) ||
                (r.noLens && sBoss.lens) || (r.noGoronTunic && sBoss.goronTunic) || (r.noWater && sBoss.water)) {
                continue;
            }
            Unlock(r.num);
        }
    });

    // Ganon: game completion
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnBossDefeat>(ACTOR_BOSS_GANON2,
                                                                                  [](void* refActor) {
        Unlock(31); // Home Sweet Home
        if (HasAllDungeonItems()) {
            Unlock(88); // Cartographer
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterAchievementHooks);

} // namespace Achievements
