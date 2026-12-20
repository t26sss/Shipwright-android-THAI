// Achievements: ระบบความสำเร็จสำหรับ Ship of Harkinian (ฉบับภาษาไทย)
//
// - รายการเควส (ชื่อ/คำอธิบายภาษาไทย, แต้ม, หมวดหมู่) อยู่ใน AchievementData.inc (สร้างจาก soh_oot_achievements_th-1.csv)
//   เลขเควส = ลำดับแถวใน CSV
// - ความคืบหน้าเก็บแบบทั้งบัญชี (ไม่แยกไฟล์เซฟ) เป็น CVar: gAchievements.q_<เลข> = unix time
// - เควสแบบ "Polled" ตรวจจากสถานะในเซฟ ทุก ๆ ไม่กี่เฟรมตอนอยู่ในเกม
// - เควสแบบ "Event" ปลดล็อกจาก hook (บอส, ศัตรู, เข้าฉาก, ได้ไอเทม)
// - เควสที่ยังไม่มีเงื่อนไขตรวจจับ ยังแสดงในรายการ (ล็อก) พร้อมข้อความ "ยังใช้ไม่ได้" และปลดล็อกไม่ได้
// - ไอคอน: ตอนนี้ใช้ไอคอนชั่วคราวที่วาดด้วยโค้ด ถ้าจะใส่รูปจริง ดู kIconsReady ด้านล่าง

#include "Achievements.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <cfloat>
#include <ctime>
#include <string>
#include <utility>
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

extern "C" {
#include "z64.h"
#include "macros.h"
#include "functions.h"
#include "variables.h"
#include "textures/icon_item_static/icon_item_static.h"
#include "textures/icon_item_24_static/icon_item_24_static.h"
extern PlayState* gPlayState;
}

namespace Achievements {

struct Def {
    int num;
    const char* name;
    const char* desc;
    int points;
    const char* category;
};

static const std::vector<Def>& GetDefs() {
    static const std::vector<Def> defs = {
#define ACH(num, name, desc, points, category) { num, name, desc, points, category },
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

static bool HasAllMedallions() {
    for (int q = QUEST_MEDALLION_FOREST; q <= QUEST_MEDALLION_LIGHT; q++) {
        if (!CHECK_QUEST_ITEM(q)) {
            return false;
        }
    }
    return true;
}

static bool HasAllSongs() {
    for (int q = QUEST_SONG_MINUET; q <= QUEST_SONG_STORMS; q++) {
        if (!CHECK_QUEST_ITEM(q)) {
            return false;
        }
    }
    return true;
}

static bool HasBottleItem(u8 item) {
    for (int slot : { SLOT_BOTTLE_1, SLOT_BOTTLE_2, SLOT_BOTTLE_3, SLOT_BOTTLE_4 }) {
        if (gSaveContext.inventory.items[slot] == item) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// เควสแบบตรวจจากสถานะในเซฟ: เลขเควส -> เงื่อนไข
// ---------------------------------------------------------------------------------------------
static const std::unordered_map<int, std::function<bool()>>& GetPolls() {
    static const std::unordered_map<int, std::function<bool()>> polls = {
        // เนื้อเรื่อง
        { 1, [] { return true; } }, // อยู่ในเกมแล้ว = เริ่มต้นการเดินทาง
        { 3, [] { return CHECK_QUEST_ITEM(QUEST_GORON_RUBY) != 0; } },
        { 4, [] { return CHECK_QUEST_ITEM(QUEST_ZORA_SAPPHIRE) != 0; } },
        { 5, [] { return Flags_GetEventChkInf(EVENTCHKINF_OBTAINED_ZELDAS_LETTER) != 0; } },
        { 6, [] { return Flags_GetEventChkInf(EVENTCHKINF_PULLED_MASTER_SWORD_FROM_PEDESTAL) != 0; } },
        { 7,
          [] {
              return Flags_GetEventChkInf(EVENTCHKINF_TIME_TRAVELED_TO_ADULT) != 0 ||
                     gSaveContext.linkAge == LINK_AGE_ADULT;
          } },
        { 8, [] { return HasAllMedallions(); } },
        { 99, [] { return Flags_GetEventChkInf(EVENTCHKINF_MET_DEKU_TREE) != 0; } },
        { 100, [] { return Flags_GetEventChkInf(EVENTCHKINF_DEKU_TREE_OPENED_MOUTH) != 0; } },
        { 102, [] { return Flags_GetEventChkInf(EVENTCHKINF_SPOKE_TO_KAEPORA_BY_LOST_WOODS) != 0; } },
        { 103, [] { return Flags_GetEventChkInf(EVENTCHKINF_BOMBED_DODONGOS_CAVERN_ENTRANCE) != 0; } },
        { 105, [] { return CHECK_QUEST_ITEM(QUEST_SONG_SARIA) != 0; } },
        { 106, [] { return CUR_UPG_VALUE(UPG_STRENGTH) >= 1; } }, // Goron's Bracelet จาก Darunia
        { 108, [] { return Flags_GetInfTable(0x141) != 0 || Flags_GetInfTable(0x142) != 0; } }, // คุย Ruto ใน/นอกคัตซีน
        { 111, [] { return Flags_GetEventChkInf(EVENTCHKINF_DRAINED_WELL_IN_KAKARIKO) != 0; } },
        { 112, [] { return CHECK_QUEST_ITEM(QUEST_SONG_NOCTURNE) != 0; } },
        { 114, [] { return CHECK_QUEST_ITEM(QUEST_SONG_REQUIEM) != 0; } },
        { 116, [] { return GET_EVENTCHKINF_CARPENTERS_FREE_ALL() != 0; } },
        { 117, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_FOREST) != 0; } },
        { 118, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_FIRE) != 0; } },
        { 119, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_WATER) != 0; } },
        { 120, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_SHADOW) != 0; } },
        { 121, [] { return CHECK_QUEST_ITEM(QUEST_MEDALLION_SPIRIT) != 0; } },
        { 122, [] { return HAS_ITEM(ITEM_ARROW_LIGHT); } },
        { 123, [] { return Flags_GetEventChkInf(EVENTCHKINF_RAINBOW_BRIDGE_BUILT) != 0; } },
        // สำรวจ: ไปถึงครบทุกที่ในหมวดนี้ (เควส 11-18)
        { 19,
          [] {
              for (int n = 11; n <= 18; n++) {
                  if (!IsUnlocked(n)) {
                      return false;
                  }
              }
              return true;
          } },
        // สะสม
        { 29, [] { return CUR_UPG_VALUE(UPG_BULLET_BAG) >= 1; } },
        { 30, [] { return (gSaveContext.inventory.questItems & 0xF0000000) != 0; } }, // ตัวนับ Heart Piece (ตัวจริงจับด้วย hook ตอนได้รับ)
        { 31, [] { return gSaveContext.healthCapacity >= 20 * 16; } },
        { 32, [] { return HasBottleItem(ITEM_BUG); } },
        { 33,
          [] {
              return Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_KEATON_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_SKULL_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_SPOOKY_MASK_FEE) &&
                     Flags_GetEventChkInf(EVENTCHKINF_PAID_BACK_BUNNY_HOOD_FEE);
          } },
        { 34, [] { return gSaveContext.inventory.gsTokens >= 50; } },
        { 35, [] { return gSaveContext.inventory.gsTokens >= 100; } },
        { 37,
          [] {
              return gSaveContext.inventory.items[SLOT_BOTTLE_1] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_2] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_3] != ITEM_NONE &&
                     gSaveContext.inventory.items[SLOT_BOTTLE_4] != ITEM_NONE;
          } },
        // ภารกิจพิเศษ
        { 39, [] { return (HIGH_SCORE(HS_FISHING) & HS_FISH_PRIZE_CHILD) != 0; } }, // ปลาตั้งแต่ 10 ปอนด์ (รางวัลเด็ก)
        { 41, [] { return Flags_GetEventChkInf(EVENTCHKINF_EPONA_OBTAINED) != 0; } },
        { 42,
          [] {
              // ผลการแข่ง Ingo เก็บใน EventInf[0] 4 บิตล่าง: 4 = ชนะ, 6 = ชนะรอบพนัน Epona (บิต 0x02 ตามที่ Flag watcher เห็น)
              const int state = gSaveContext.eventInf[0] & 0xF;
              return state == 4 || state == 6;
          } },
        { 43, [] { return Flags_GetItemGetInf(15) != 0; } }, // Horseback Archery 1,500 คะแนน
        { 45, [] { return Flags_GetEventChkInf(EVENTCHKINF_OBTAINED_SILVER_SCALE) != 0; } },
        { 46, [] { return Flags_GetEventChkInf(EVENTCHKINF_BOMBED_DODONGOS_CAVERN_ENTRANCE) != 0; } },
        { 47, [] { return HasAllSongs(); } },
        { 48,
          [] {
              // เคยข้ามเวลาเป็นผู้ใหญ่ในเซฟนี้ และตอนนี้กลับมาเป็นเด็กแล้ว
              return Flags_GetEventChkInf(EVENTCHKINF_TIME_TRAVELED_TO_ADULT) != 0 &&
                     gSaveContext.linkAge == LINK_AGE_CHILD;
          } },
        // ภารกิจลับ
        { 50, [] { return HAS_ITEM(ITEM_DINS_FIRE) && HAS_ITEM(ITEM_FARORES_WIND) && HAS_ITEM(ITEM_NAYRUS_LOVE); } },
        { 53, [] { return (HIGH_SCORE(HS_FISHING) & HS_FISH_STOLE_HAT) != 0; } },
        { 54, [] { return Flags_GetItemGetInf(12) != 0; } }, // Cuccos ของ Anju
        // ความแม่นยำ
        { 80, [] { return Flags_GetItemGetInf(15) != 0; } }, // Horseback Archery 1,500 คะแนน (เงื่อนไขเดียวกับเควส 43)
        { 82, [] { return Flags_GetItemGetInf(ITEMGETINF_0D) != 0 || Flags_GetItemGetInf(ITEMGETINF_0E) != 0; } },
    };
    return polls;
}

// เควสที่ปลดล็อกจาก hook (ศัตรู บอส เข้าฉาก ไอเทม)
static bool IsEventDriven(int num) {
    static const std::unordered_set<int> events = {
        2,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 21, 22, 23, 24, 25,  26,  27, 28,
        38, 40,
        30, 49, 51, 55, 63, 66, 67, 68, 69, 70, 71, 72, 74, 77, 93, 101, 104, 107, 109, 110,
        113, 115,
    };
    return events.count(num) > 0;
}

static bool IsSupported(int num) {
    return IsEventDriven(num) || GetPolls().count(num) > 0;
}

// ชื่อ CVar ใช้ q_ นำหน้า เพื่อไม่ชนกับค่าเก่า ach_<เลข> ของระบบรุ่นก่อน (เลขเควสคนละชุดกัน)
static std::string CvarName(int num) {
    return "gAchievements.q_" + std::to_string(num);
}

// เควสที่รออยู่ในคิวแสดงป้ายแจ้งเตือน (ตัวหน้าสุด = กำลังแสดง)
static std::vector<const Def*> sToastQueue;

bool IsUnlocked(int num) {
    return CVarGetInteger(CvarName(num).c_str(), 0) != 0;
}

static void SaveCVars() {
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

void Unlock(int num) {
    const Def* def = FindDef(num);
    if (def == nullptr || IsUnlocked(num)) {
        return;
    }
    CVarSetInteger(CvarName(num).c_str(), static_cast<int32_t>(std::time(nullptr)));
    SaveCVars();

    sToastQueue.push_back(def);
}

// ตัวนับที่เก็บข้ามเซฟ (จำนวนศัตรู ฯลฯ) และธงบอสที่เคยชนะ
static const char* kKillsCvar = "gAchievements.stat_kills";
static const char* kStalfosCvar = "gAchievements.stat_stalfos";

struct BossDef {
    int actor;
    int defeatA; // เควส "เอาชนะบอส"
    int defeatB; // เควสที่ปลดล็อกพร้อมกัน (0 = ไม่มี)
    int noDamage; // เควส "เอาชนะโดยไม่ถูกโจมตี" (0 = ไม่มี)
};

static const std::vector<BossDef>& GetBossDefs() {
    static const std::vector<BossDef> bosses = {
        { ACTOR_BOSS_GOMA, 2, 101, 66 },     // Queen Gohma
        { ACTOR_BOSS_DODONGO, 104, 0, 0 },   // King Dodongo
        { ACTOR_BOSS_VA, 109, 0, 0 },        // Barinade
        { ACTOR_BOSS_GANONDROF, 26, 0, 68 }, // Phantom Ganon
        { ACTOR_BOSS_FD2, 25, 107, 67 },     // Volvagia
        { ACTOR_BOSS_MO, 110, 0, 69 },       // Morpha
        { ACTOR_BOSS_SST, 113, 0, 70 },      // Bongo Bongo
        { ACTOR_BOSS_TW, 115, 0, 71 },       // Twinrova
        { ACTOR_BOSS_GANON, 9, 0, 72 },      // Ganondorf
    };
    return bosses;
}

static std::string BossCvarName(int actor) {
    return "gAchievements.boss_" + std::to_string(actor);
}

void ResetAll() {
    for (const auto& d : GetDefs()) {
        CVarClear(CvarName(d.num).c_str());
    }
    for (const auto& b : GetBossDefs()) {
        CVarClear(BossCvarName(b.actor).c_str());
    }
    CVarClear(kKillsCvar);
    CVarClear(kStalfosCvar);
    SaveCVars();
}

// ---------------------------------------------------------------------------------------------
// ไอคอน
// ใช้รูปไอคอนจากเกม (ไอเทม/เหรียญปราชญ์/หินศักดิ์สิทธิ์ ฯลฯ) ตามตาราง GetGameIconPath ด้านล่าง
// ถ้าจะใส่รูปทำเองให้เควสไหน: วางไฟล์ ach<เลข 3 หลัก>.rgba32.png และ ach<เลข 3 หลัก>_lock.rgba32.png
// (PNG 64x64) ไว้ที่ soh/assets/custom/textures/achievements/ แล้วเพิ่มเลขเควสนั้นใน kIconsReady
// ---------------------------------------------------------------------------------------------

static const char* GetGameIconPath(int num) {
    static const std::unordered_map<int, const char*> paths = {
        { 1, dgItemIconOcarinaFairyTex },
        { 2, dgQuestIconKokiriEmeraldTex },
        { 3, dgQuestIconGoronRubyTex },
        { 4, dgQuestIconZoraSapphireTex },
        { 5, dgItemIconZeldasLetterTex },
        { 6, dgItemIconSwordMasterTex },
        { 7, dgItemIconOcarinaOfTimeTex },
        { 8, dgQuestIconMedallionLightTex },
        { 9, dgItemIconGoldenGauntletsTex },
        { 10, dgQuestIconHeartContainerTex },
        { 11, dgItemIconShieldDekuTex },
        { 12, dgItemIconDekuStickTex },
        { 13, dgItemIconMaskGerudoTex },
        { 14, dgItemIconTunicGoronTex },
        { 15, dgItemIconBootsIronTex },
        { 16, dgItemIconTunicZoraTex },
        { 17, dgItemIconPocketCuccoTex },
        { 18, dgQuestIconDungeonBossKeyTex },
        { 19, dgItemIconLongshotTex },
        { 20, dgItemIconSwordKokiriTex },
        { 21, dgItemIconShieldHylianTex },
        { 22, dgItemIconSwordBiggoronTex },
        { 23, dgItemIconLensOfTruthTex },
        { 24, dgItemIconBrokenGoronsSwordTex },
        { 25, dgQuestIconMedallionFireTex },
        { 26, dgQuestIconMedallionForestTex },
        { 27, dgItemIconMaskTruthTex },
        { 28, dgQuestIconDungeonBossKeyTex },
        { 29, dgItemIconBulletBag30Tex },
        { 30, dgQuestIconHeartPieceTex },
        { 31, dgQuestIconHeartContainerTex },
        { 32, dgItemIconBottleBugTex },
        { 33, dgItemIconMaskKeatonTex },
        { 34, dgQuestIconGoldSkulltulaTex },
        { 35, dgQuestIconGoldSkulltulaTex },
        { 36, dgItemIconHookshotTex },
        { 37, dgItemIconBottleEmptyTex },
        { 38, dgItemIconFishingPoleTex },
        { 39, dgItemIconBottleFishTex },
        { 40, dgItemIconScaleGoldenTex },
        { 41, dgItemIconBottleMilkFullTex },
        { 42, dgItemIconBottleMilkHalfTex },
        { 43, dgItemIconBowTex },
        { 44, dgItemIconMaskBunnyHoodTex },
        { 45, dgItemIconScaleSilverTex },
        { 46, dgItemIconBombTex },
        { 47, dgItemIconOcarinaOfTimeTex },
        { 48, dgItemIconTunicKokiriTex },
        { 49, dgItemIconBottleFairyTex },
        { 50, dgItemIconDinsFireTex },
        { 51, dgItemIconMagicBeanTex },
        { 52, dgQuestIconStoneOfAgonyTex },
        { 53, dgItemIconMaskSkullTex },
        { 54, dgItemIconChickenTex },
        { 55, dgItemIconShieldMirrorTex },
        { 56, dgItemIconBottleFairyTex },
        { 57, dgItemIconAdultsWalletTex },
        { 58, dgItemIconGiantsWalletTex },
        { 59, dgItemIconHammerTex },
        { 60, dgItemIconMaskTruthTex },
        { 61, dgItemIconShieldHylianTex },
        { 62, dgItemIconSwordKokiriTex },
        { 63, dgItemIconSwordMasterTex },
        { 64, dgItemIconSwordKokiriTex },
        { 65, dgItemIconSwordBiggoronTex },
        { 66, dgQuestIconKokiriEmeraldTex },
        { 67, dgQuestIconMedallionFireTex },
        { 68, dgQuestIconMedallionForestTex },
        { 69, dgQuestIconMedallionWaterTex },
        { 70, dgQuestIconMedallionShadowTex },
        { 71, dgQuestIconMedallionSpiritTex },
        { 72, dgQuestIconDungeonBossKeyTex },
        { 73, dgQuestIconHeartContainerTex },
        { 74, dgQuestIconHeartPieceTex },
        { 75, dgItemIconBottleFairyTex },
        { 76, dgItemIconBottlePotionBlueTex },
        { 77, dgQuestIconHeartPieceTex },
        { 78, dgQuestIconDungeonBossKeyTex },
        { 79, dgQuestIconHeartContainerTex },
        { 80, dgItemIconBowTex },
        { 81, dgItemIconBowFireTex },
        { 82, dgItemIconSlingshotTex },
        { 83, dgItemIconBombBag30Tex },
        { 84, dgItemIconBoomerangTex },
        { 85, dgItemIconQuiver50Tex },
        { 86, dgItemIconBootsHoverTex },
        { 87, dgQuestIconGerudosCardTex },
        { 88, dgItemIconTunicGoronTex },
        { 89, dgItemIconBootsHoverTex },
        { 90, dgItemIconOcarinaOfTimeTex },
        { 91, dgItemIconOcarinaOfTimeTex },
        { 92, dgItemIconTunicKokiriTex },
        { 93, dgQuestIconHeartContainerTex },
        { 94, dgItemIconSwordBiggoronTex },
        { 95, dgQuestIconMagicJarBigTex },
        { 96, dgItemIconBottleFairyTex },
        { 97, dgItemIconBottlePotionRedTex },
        { 98, dgQuestIconHeartContainerTex },
        { 99, dgItemIconShieldDekuTex },
        { 100, dgItemIconDekuNutTex },
        { 101, dgQuestIconKokiriEmeraldTex },
        { 102, dgItemIconOcarinaFairyTex },
        { 103, dgItemIconBombBag20Tex },
        { 104, dgQuestIconGoronRubyTex },
        { 105, dgItemIconOcarinaFairyTex },
        { 106, dgItemIconGoronsBraceletTex },
        { 107, dgQuestIconMedallionFireTex },
        { 108, dgItemIconBottleRutosLetterTex },
        { 109, dgQuestIconZoraSapphireTex },
        { 110, dgQuestIconMedallionWaterTex },
        { 111, dgItemIconLensOfTruthTex },
        { 112, dgQuestIconMedallionShadowTex },
        { 113, dgQuestIconMedallionShadowTex },
        { 114, dgQuestIconMedallionSpiritTex },
        { 115, dgQuestIconMedallionSpiritTex },
        { 116, dgQuestIconGerudosCardTex },
        { 117, dgQuestIconMedallionForestTex },
        { 118, dgQuestIconMedallionFireTex },
        { 119, dgQuestIconMedallionWaterTex },
        { 120, dgQuestIconMedallionShadowTex },
        { 121, dgQuestIconMedallionSpiritTex },
        { 122, dgItemIconArrowLightTex },
        { 123, dgQuestIconMedallionLightTex },
    };
    auto it = paths.find(num);
    return it == paths.end() ? nullptr : it->second;
}
static const std::unordered_set<int>& GetIconsReady() {
    // เควสที่มีรูปทำเอง (ach<เลข 3 หลัก>.rgba32.png) ใส่เลขตรงนี้ จะใช้รูปนั้นแทนรูปจากเกม
    static const std::unordered_set<int> kIconsReady = {};
    return kIconsReady;
}

// รูปของเควส: ใช้รูปทำเอง (ถ้ามี) ไม่งั้นใช้รูปจากเกม (GetGameIconPath) ถ้าไม่มีทั้งคู่ใช้ไอคอนชั่วคราว
static ImTextureID GetIcon(const Def& d, bool unlocked) {
    auto gui = std::dynamic_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    static std::unordered_set<std::string> loaded;

    char buf[64];
    snprintf(buf, sizeof(buf), unlocked ? "ACH_%03d" : "ACH_%03d_LOCK", d.num);
    std::string name = buf;

    if (loaded.insert(name).second) {
        if (GetIconsReady().count(d.num) > 0) {
            snprintf(buf, sizeof(buf), unlocked ? "__OTR__textures/achievements/ach%03d"
                                                : "__OTR__textures/achievements/ach%03d_lock",
                     d.num);
            gui->LoadGuiTexture(name, buf, "", ImVec4(1, 1, 1, 1));
        } else {
            const ImVec4 tint = unlocked ? ImVec4(1, 1, 1, 1) : ImVec4(0.3f, 0.3f, 0.3f, 1);
            gui->LoadGuiTexture(name, GetGameIconPath(d.num), "", tint);
        }
    }
    return gui->GetTextureByName(name);
}

static bool HasIcon(const Def& d) {
    return GetIconsReady().count(d.num) > 0 || GetGameIconPath(d.num) != nullptr;
}

// วาดไอคอนในกรอบ p0-p1 (alpha ใช้ตอนป้ายแจ้งเตือนเลื่อนเข้า/ออก)
static void DrawIcon(ImDrawList* dl, const Def& d, bool unlocked, ImVec2 p0, ImVec2 p1, float alpha) {
    const float w = p1.x - p0.x;
    const float h = p1.y - p0.y;
    auto col = [alpha](float r, float g, float b) { return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, alpha)); };
    if (HasIcon(d)) {
        const bool custom = GetIconsReady().count(d.num) > 0;
        if (custom) {
            dl->AddImage(GetIcon(d, unlocked), p0, p1, ImVec2(0, 0), ImVec2(1, 1),
                         ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, alpha)));
        } else {
            // รูปจากเกม: พื้นหลังมืด + เว้นขอบนิดหน่อย
            dl->AddRectFilled(p0, p1, unlocked ? col(0.12f, 0.10f, 0.05f) : col(0.10f, 0.10f, 0.12f));
            const ImVec2 q0(p0.x + w * 0.1f, p0.y + h * 0.1f);
            const ImVec2 q1(p1.x - w * 0.1f, p1.y - h * 0.1f);
            dl->AddImage(GetIcon(d, unlocked), q0, q1, ImVec2(0, 0), ImVec2(1, 1),
                         ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, alpha)));
        }
        return;
    }
    const ImU32 bg = unlocked ? col(0.30f, 0.22f, 0.05f) : col(0.14f, 0.14f, 0.16f);
    const ImU32 edge = unlocked ? col(1.0f, 0.8f, 0.2f) : col(0.35f, 0.35f, 0.38f);
    const ImU32 tri = unlocked ? col(1.0f, 0.8f, 0.2f) : col(0.35f, 0.35f, 0.38f);
    dl->AddRectFilled(p0, p1, bg);
    dl->AddRect(p0, p1, edge, 0.0f, 0, 2.0f);
    // สามเหลี่ยมคล้าย Triforce ตรงกลาง
    dl->AddTriangleFilled(ImVec2(p0.x + w * 0.5f, p0.y + h * 0.22f), ImVec2(p0.x + w * 0.22f, p0.y + h * 0.72f),
                          ImVec2(p0.x + w * 0.78f, p0.y + h * 0.72f), tri);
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
// หน้าต่างรายการความสำเร็จ (แยกตามหมวดหมู่)
// ---------------------------------------------------------------------------------------------

void Window::DrawElement() {
    int earned = 0;
    int total = 0;
    int earnedPts = 0;
    int totalPts = 0;
    int supported = 0;
    std::vector<std::string> categories;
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
        if (std::find(categories.begin(), categories.end(), d.category) == categories.end()) {
            categories.push_back(d.category);
        }
    }

    ImGui::Text("ปลดล็อกแล้ว %d / %d  (%d / %d แต้ม)", earned, total, earnedPts, totalPts);
    ImGui::ProgressBar(total ? static_cast<float>(earned) / total : 0.0f, ImVec2(-1, 0));
    ImGui::TextDisabled("ใช้งานได้แล้ว %d จาก %d เควส (ที่เหลือยังใช้ไม่ได้)", supported, total);
    bool watcher = CVarGetInteger("gAchievements.FlagWatcher", 0) != 0;
    if (ImGui::Checkbox("Flag watcher (debug: show changed flags on screen)", &watcher)) {
        CVarSetInteger("gAchievements.FlagWatcher", watcher ? 1 : 0);
        SaveCVars();
    }
    if (watcher) {
        ImGui::SameLine();
        if (ImGui::Button("Clear log")) {
            ClearFlagLog();
        }
    }

    static bool sHideLocked = false;
    static bool sOnlySupported = false;
    ImGui::Checkbox("ซ่อนที่ยังไม่ปลดล็อก", &sHideLocked);
    ImGui::SameLine();
    ImGui::Checkbox("เฉพาะที่ใช้งานได้", &sOnlySupported);
    ImGui::Separator();

    const float iconSize = ImGui::GetFontSize() * 2.8f;

    for (size_t ci = 0; ci < categories.size(); ci++) {
        int catEarned = 0;
        int catTotal = 0;
        for (const auto& d : GetDefs()) {
            if (categories[ci] == d.category) {
                catTotal++;
                if (IsUnlocked(d.num)) {
                    catEarned++;
                }
            }
        }
        char header[200];
        snprintf(header, sizeof(header), "%s  (%d/%d)###achcat%d", categories[ci].c_str(), catEarned, catTotal,
                 static_cast<int>(ci));
        if (!ImGui::CollapsingHeader(header, ImGuiTreeNodeFlags_DefaultOpen)) {
            continue;
        }

        for (const auto& d : GetDefs()) {
            if (categories[ci] != d.category) {
                continue;
            }
            bool unlocked = IsUnlocked(d.num);
            bool supportedNow = IsSupported(d.num);
            if ((sHideLocked && !unlocked) || (sOnlySupported && !supportedNow)) {
                continue;
            }

            ImGui::PushID(d.num);
            ImGui::Dummy(ImVec2(iconSize, iconSize));
            DrawIcon(ImGui::GetWindowDrawList(), d, unlocked, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), 1.0f);
            ImGui::SameLine();
            ImGui::BeginGroup();
            ImVec4 titleColor = unlocked ? ImVec4(1.0f, 0.8f, 0.2f, 1.0f) : ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
            ImGui::TextColored(titleColor, "%s (%d)", d.name, d.points);
            ImGui::TextWrapped("%s", d.desc);
            if (unlocked) {
                time_t t = static_cast<time_t>(CVarGetInteger(CvarName(d.num).c_str(), 0));
                char buf[32] = "";
                std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", std::localtime(&t));
                ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "%s", buf);
            } else if (!supportedNow) {
                ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.2f, 1.0f), "(ยังใช้ไม่ได้)");
            }
            ImGui::EndGroup();
            ImGui::Separator();
            ImGui::PopID();
        }
    }

    if (ImGui::Button("รีเซ็ตความสำเร็จทั้งหมด")) {
        ImGui::OpenPopup("ResetAchievementsConfirm");
    }
    if (ImGui::BeginPopupModal("ResetAchievementsConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("รีเซ็ตความสำเร็จทั้งหมดจริง ๆ ใช่ไหม?");
        if (ImGui::Button("ใช่")) {
            ResetAll();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("ยกเลิก")) {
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
    const float border = std::max(1.5f, unit * 0.16f);
        const float pad = unit * 0.9f;
    const float iconSize = unit * 3.8f;
    const float legendSize = unit * 0.85f;
    const float titleSize = unit * 1.5f;
    const float descSize = unit * 0.9f;
    const float margin = border + 2.0f; // room around the card so the border is not clipped
    const float screenMargin = unit * 1.0f;

    char title[160];
    snprintf(title, sizeof(title), "%s (%d)", def->name, def->points);
    const char* legend = "ปลดล็อคความสำเร็จ";

    const ImVec2 legendSz = font->CalcTextSizeA(legendSize, FLT_MAX, 0.0f, legend);
    const ImVec2 titleSz = font->CalcTextSizeA(titleSize, FLT_MAX, 0.0f, title);
    const ImVec2 descFull = font->CalcTextSizeA(descSize, FLT_MAX, 0.0f, def->desc);

    const float textLeft = pad + iconSize + pad;
    const float maxCardW = std::min(vp->Size.x * 0.85f, unit * 48.0f);
    float textW = std::max({ unit * 14.0f, titleSz.x, std::min(descFull.x, unit * 26.0f) });
    textW = std::min(textW, maxCardW - textLeft - pad);
    const ImVec2 descSz = font->CalcTextSizeA(descSize, FLT_MAX, textW, def->desc);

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
    dl->AddRectFilled(p0, p1, bg);
    dl->AddRect(p0, p1, gold, 0.0f, 0, border);

    // Label sitting on the top border (the border is cut behind it)
    const float lx = p0.x + (cardW - legendSz.x) * 0.5f;
    const float ly = p0.y - legendSz.y * 0.5f;
    dl->AddRectFilled(ImVec2(lx - pad * 0.6f, ly), ImVec2(lx + legendSz.x + pad * 0.6f, ly + legendSz.y), bg);
    dl->AddText(font, legendSize, ImVec2(lx, ly), gold, legend);

    // Icon in a black frame, vertically centered
    const ImVec2 i0(p0.x + pad, p0.y + (cardH - iconSize) * 0.5f);
    const ImVec2 i1(i0.x + iconSize, i0.y + iconSize);
    dl->AddRectFilled(i0, i1, black);
    DrawIcon(dl, *def, true, i0, i1, ease);
    dl->AddRect(i0, i1, black, 0.0f, 0, 2.0f);

    // Title (big) and description (small, wrapped)
    const float tx = p0.x + textLeft;
    const float ty = p0.y + textTop;
    dl->AddText(font, titleSize, ImVec2(tx, ty), col(1.0f, 1.0f, 1.0f, 1.0f), title);
    dl->AddText(font, descSize, ImVec2(tx, ty + titleSz.y + gap), col(0.8f, 0.8f, 0.8f, 1.0f), def->desc, nullptr,
                textW);

    ImGui::End();
    ImGui::PopStyleColor(1);
    ImGui::PopStyleVar(2);
}


// ---------------------------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------------------------

// ตรวจการต่อสู้กับบอส: ขณะอยู่ในห้องบอส ดูพลังชีวิตทุกเฟรม (ลด = ถูกโจมตี)
// แล้วตัดสินตอนบอสตาย
static struct {
    bool active = false;
    bool damaged = false;
    int lastHealth = 0;
} sBoss;

static bool IsBossScene(int16_t scene) {
    static const int16_t scenes[] = {
        SCENE_DEKU_TREE_BOSS,    SCENE_DODONGOS_CAVERN_BOSS, SCENE_JABU_JABU_BOSS,
        SCENE_FOREST_TEMPLE_BOSS, SCENE_FIRE_TEMPLE_BOSS,    SCENE_WATER_TEMPLE_BOSS,
        SCENE_SHADOW_TEMPLE_BOSS, SCENE_SPIRIT_TEMPLE_BOSS,  SCENE_GANONDORF_BOSS,
    };
    for (int16_t s : scenes) {
        if (s == scene) {
            return true;
        }
    }
    return false;
}

// เรียกทุกเฟรม
static void TrackBossFight() {
    if (!InGame() || !IsBossScene(gPlayState->sceneNum)) {
        sBoss.active = false;
        return;
    }
    if (!sBoss.active) {
        sBoss = {};
        sBoss.active = true;
        sBoss.lastHealth = gSaveContext.health;
    }
    if (gSaveContext.health < sBoss.lastHealth) {
        sBoss.damaged = true;
    }
    sBoss.lastHealth = gSaveContext.health;
}

// ศัตรูที่ชนะติดต่อกันโดยไม่เสียพลังชีวิต (เควส 63)
static int sKillStreak = 0;

static void PollAchievements() {
    TrackBossFight();
    UpdateFlagWatcher();

    static int frameCounter = 0;
    if (!InGame()) {
        return;
    }
    // ตรวจประมาณ 4 ครั้งต่อวินาที
    if (++frameCounter < 5) {
        return;
    }
    frameCounter = 0;

    for (const auto& [num, check] : GetPolls()) {
        if (!IsUnlocked(num) && check()) {
            Unlock(num);
        }
    }
}

// ฉากที่ปลดล็อกเควสเมื่อเข้าไป: { ฉาก, เลขเควส }
static const std::vector<std::pair<int, int>>& GetSceneAchievements() {
    static const std::vector<std::pair<int, int>> list = {
        { SCENE_KOKIRI_FOREST, 11 },
        { SCENE_LOST_WOODS, 12 },
        { SCENE_HAUNTED_WASTELAND, 13 },
        { SCENE_DEATH_MOUNTAIN_CRATER, 14 },
        { SCENE_LAKE_HYLIA, 15 },
        { SCENE_ZORAS_DOMAIN, 16 },
        { SCENE_KAKARIKO_VILLAGE, 17 },
        { SCENE_INSIDE_GANONS_CASTLE, 18 },
        { SCENE_GREAT_FAIRYS_FOUNTAIN_MAGIC, 49 },
        { SCENE_GREAT_FAIRYS_FOUNTAIN_SPELLS, 49 },
        { SCENE_GROTTOS, 51 },
    };
    return list;
}

static void OnEnemyKilled(void* refActor) {
    if (!InGame()) {
        return;
    }
    Actor* actor = static_cast<Actor*>(refActor);

    int kills = CVarGetInteger(kKillsCvar, 0) + 1;
    CVarSetInteger(kKillsCvar, kills);
    if (kills % 5 == 0) {
        SaveCVars();
    }
    Unlock(20);
    if (kills >= 100) {
        Unlock(21);
    }
    if (kills >= 500) {
        Unlock(22);
    }

    if (actor->id == ACTOR_EN_DH) {
        Unlock(23); // Dead Hand
    } else if (actor->id == ACTOR_EN_TORCH2) {
        Unlock(27); // Dark Link
    } else if (actor->id == ACTOR_EN_TEST) {
        int stalfos = CVarGetInteger(kStalfosCvar, 0) + 1;
        CVarSetInteger(kStalfosCvar, stalfos);
        if (stalfos >= 10) {
            Unlock(24);
        }
    }

    sKillStreak++;
    if (sKillStreak >= 10) {
        Unlock(63);
    }
}

static void OnBossDefeated(void* refActor) {
    if (!InGame()) {
        return;
    }
    int actorId = static_cast<Actor*>(refActor)->id;
    bool trackedFight = sBoss.active;
    bool noDamage = trackedFight && !sBoss.damaged;

    for (const auto& b : GetBossDefs()) {
        if (b.actor != actorId) {
            continue;
        }
        Unlock(b.defeatA);
        if (b.defeatB != 0) {
            Unlock(b.defeatB);
        }
        if (noDamage && b.noDamage != 0) {
            Unlock(b.noDamage);
        }
        CVarSetInteger(BossCvarName(b.actor).c_str(), 1);
    }

    // เอาชนะบอสโดยไม่ถูกโจมตีเลย (บอสตัวใดก็ได้)
    if (noDamage) {
        Unlock(55);
    }
    // เอาชนะบอสตอนพลังชีวิตเหลือน้อย (หน่วยเป็น 1/16 หัวใจ)
    if (gSaveContext.health <= 16) {
        Unlock(74); // เหลือ 1 หัวใจ
    }
    if (gSaveContext.health <= 32) {
        Unlock(77); // เหลือไม่เกิน 2 หัวใจ
    }

    // เอาชนะบอสหลักครบทุกตัว
    bool all = true;
    for (const auto& b : GetBossDefs()) {
        if (CVarGetInteger(BossCvarName(b.actor).c_str(), 0) == 0) {
            all = false;
            break;
        }
    }
    if (all) {
        Unlock(28);
    }
    SaveCVars();
}

static void RegisterAchievementHooks() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(PollAchievements);

    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneInit>([](int16_t sceneNum) {
        sBoss.active = false; // เริ่มติดตามบอสใหม่ทุกครั้งที่เข้าฉากใหม่
        if (gSaveContext.fileNum < 0 || gSaveContext.fileNum >= 3) {
            return;
        }
        for (const auto& [scene, num] : GetSceneAchievements()) {
            if (scene == sceneNum) {
                Unlock(num);
            }
        }
    });

    // ศัตรูทั่วไป
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnEnemyDefeat>(OnEnemyKilled);

    // เสียพลังชีวิต = ตัดสายการกำจัดศัตรูต่อเนื่อง
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerHealthChange>([](int16_t amount) {
        if (amount < 0) {
            sKillStreak = 0;
        }
    });

    // ได้ Heart Piece ครั้งแรก
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnItemReceive>([](GetItemEntry entry) {
        if (entry.itemId == ITEM_HEART_PIECE || entry.itemId == ITEM_HEART_PIECE_2) {
            Unlock(30);
        }
    });

    // บอสทุกตัว
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnBossDefeat>(OnBossDefeated);

    // Ganon (ตัวสุดท้าย): จบเกม
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnBossDefeat>(ACTOR_BOSS_GANON2,
                                                                                  [](void* refActor) {
        Unlock(10);
        if (gSaveContext.healthCapacity <= 3 * 16) {
            Unlock(93); // จบเกมโดยมีหัวใจสูงสุดเพียง 3 ดวง
        }
    });
}

// จับปลาได้ (เรียกจาก z_fishing.c ตอนกด "เก็บปลา" -- ต้องรัน achievements_fishing.py เพื่อต่อสายนี้)
// น้ำหนักปอนด์ = ความยาว^2 * 0.0036 + 0.5 (สูตรเดียวกับที่เกมใช้ชั่งปลา)
static void OnFishCaught(int16_t isLoach, float length) {
    if (!InGame()) {
        return;
    }
    Unlock(38);
    if (isLoach == 0) {
        const int len = static_cast<int>(length);
        const float weight = static_cast<float>(len) * static_cast<float>(len) * 0.0036f + 0.5f;
        if (weight >= 10.0f) {
            Unlock(39);
        }
        if (weight >= 20.0f) {
            Unlock(40);
        }
    }
}

static RegisterShipInitFunc initFunc(RegisterAchievementHooks);

} // namespace Achievements

extern "C" void Achievements_OnFishCaught(int16_t isLoach, float length) {
    Achievements::OnFishCaught(isLoach, length);
}
