#include "global.h"
#include "vt.h"
#include "objects/gameplay_keep/gameplay_keep.h"
#include "textures/parameter_static/parameter_static.h"
#include "textures/map_i_static/map_i_static.h"
#include "textures/map_grand_static/map_grand_static.h"
#include "textures/icon_item_24_static/icon_item_24_static.h"
#include <assert.h>
#include <libultraship/bridge/resourcebridge.h>
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/cosmetics/cosmeticsTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/savestate_serialize.h"
#include "soh/Enhancements/controls/TouchHud.h"
#include <libultraship/bridge/consolevariablebridge.h>

// Android touch: tap the minimap to open the full map (see TouchActions.cpp / z_kaleido_setup.c)
void TouchActions_SetMinimapRect(float x, float y, float w, float h);
void TouchActions_MinimapShown(void);
// THAI: big minimap (tap the round minimap)
int TouchActions_MinimapBigOpen(void);
void TouchActions_MinimapBigClose(void);
void TouchActions_MinimapBigDrawn(void);
void TouchMenu_MarkActive(void);
bool TouchMenu_ConsumeTap(float* hx, float* hy);

MapData* gMapData;

static s16 sPlayerInitialPosX = 0;
static s16 sPlayerInitialPosZ = 0;
static s16 sPlayerInitialDirection = 0;

s16 sEntranceIconMapIndex = 0;

#define MAP_EXP_SHIP_SAVESTATE_FIELDS(F) \
    F(sPlayerInitialPosX)                \
    F(sPlayerInitialPosZ)                \
    F(sPlayerInitialDirection)
SHIP_SAVESTATE_DEFINE(MapExp, MAP_EXP_SHIP_SAVESTATE_FIELDS)

s16 Top_MM_Margin = 0;
s16 Left_MM_Margin = 0;
s16 Right_MM_Margin = 0;
s16 Bottom_MM_Margin = 0;

void Map_SavePlayerInitialInfo(PlayState* play) {
    Player* player = GET_PLAYER(play);

    sPlayerInitialPosX = player->actor.world.pos.x;
    sPlayerInitialPosZ = player->actor.world.pos.z;
    sPlayerInitialDirection = (s16)((0x7FFF - player->actor.shape.rot.y) / 0x400);
}

void Map_SetPaletteData(PlayState* play, s16 room) {
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s16 paletteIndex = gMapData->roomPalette[mapIndex][room];

    if (interfaceCtx->mapRoomNum == room) {
        interfaceCtx->mapPaletteIndex = paletteIndex;
    }

    osSyncPrintf(VT_FGCOL(YELLOW));
    // "PALETE Set"
    osSyncPrintf("ＰＡＬＥＴＥセット 【 i=%x : room=%x 】Room_Inf[%d][4]=%x  ( map_palete_no = %d )\n", paletteIndex,
                 room, mapIndex, gSaveContext.sceneFlags[mapIndex].rooms, interfaceCtx->mapPaletteIndex);
    osSyncPrintf(VT_RST);

    interfaceCtx->mapPalette[paletteIndex * 2] = 2;
    interfaceCtx->mapPalette[paletteIndex * 2 + 1] = 0xBF;
}

void Map_SetFloorPalettesData(PlayState* play, s16 floor) {
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s16 room;
    s16 i;

    for (i = 0; i < 16; i++) {
        interfaceCtx->mapPalette[i] = 0;
        interfaceCtx->mapPalette[i + 16] = 0;
    }

    if (CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex)) {
        interfaceCtx->mapPalette[30] = 0;
        interfaceCtx->mapPalette[31] = 1;
    }

    switch (play->sceneNum) {
        case SCENE_DEKU_TREE:
        case SCENE_DODONGOS_CAVERN:
        case SCENE_JABU_JABU:
        case SCENE_FOREST_TEMPLE:
        case SCENE_FIRE_TEMPLE:
        case SCENE_WATER_TEMPLE:
        case SCENE_SPIRIT_TEMPLE:
        case SCENE_SHADOW_TEMPLE:
        case SCENE_BOTTOM_OF_THE_WELL:
        case SCENE_ICE_CAVERN:
        case SCENE_DEKU_TREE_BOSS:
        case SCENE_DODONGOS_CAVERN_BOSS:
        case SCENE_JABU_JABU_BOSS:
        case SCENE_FOREST_TEMPLE_BOSS:
        case SCENE_FIRE_TEMPLE_BOSS:
        case SCENE_WATER_TEMPLE_BOSS:
        case SCENE_SPIRIT_TEMPLE_BOSS:
        case SCENE_SHADOW_TEMPLE_BOSS:
            for (i = 0; i < gMapData->maxPaletteCount[mapIndex]; i++) {
                room = gMapData->paletteRoom[mapIndex][floor][i];
                if ((room != 0xFF) && (gSaveContext.sceneFlags[mapIndex].rooms & gBitFlags[room])) {
                    Map_SetPaletteData(play, room);
                }
            }
            break;
    }
}

const char* minimapTableOW[] = {
    gHyruleFieldMinimapTex,
    gKakarikoVillageMinimapTex,
    gGraveyardMinimapTex,
    gZorasRiverMinimapTex,
    gKokiriForestMinimapTex,
    gSacredMeadowMinimapTex,
    gLakeHyliaMinimapTex,
    gZorasDomainMinimapTex,
    gZorasFountainMinimapTex,
    gGerudoValleyMinimapTex,
    gHauntedWastelandMinimapTex,
    gDesertColossusMinimapTex,
    gGerudosFortessMinimapTex,
    gLostWoodsMinimapTex,
    gHyruleCastleAreaMinimapTex,
    gDeathMountainTrailMinimapTex,
    gDeathMountainCraterMinimapTex,
    gGoronCityMinimapTex,
    gLonLonRanchMinimapTex,
    gOutsideGanonsCastleMinimapTex,
    gExploredShadowGraveyardMinimapTex,
    gDrainedLakeHyliaMinimapTex,
    gGerudoValleyWithBrokenBridgeMinimapTex,
    gGerudosFortressMinimapTex,
};

const char* minimapTableDangeon[] = {
    gDekuTreeRoom0Floor1MinimapTex,
    gDekuTreeRoom1MinimapTex,
    gDekuTreeRoom2MinimapTex,
    gDekuTreeRoom3MinimapTex,
    gDekuTreeRoom4MinimapTex,
    gDekuTreeRoom5MinimapTex,
    gDekuTreeRoom6MinimapTex,
    gDekuTreeRoom7MinimapTex,
    gDekuTreeRoom8MinimapTex,
    gDekuTreeRoom9MinimapTex,
    gDekuTreeRoom10MinimapTex,
    gDekuTreeRoom0Floor2MinimapTex,
    gDekuTreeRoom0Floor3MinimapTex,
    gDodongosCavernRoom0MinimapTex,
    gDodongosCavernRoom1MinimapTex,
    gDodongosCavernRoom2MinimapTex,
    gDodongosCavernRoom3MinimapTex,
    gDodongosCavernRoom4MinimapTex,
    gDodongosCavernRoom5MinimapTex,
    gDodongosCavernRoom6MinimapTex,
    gDodongosCavernRoom7MinimapTex,
    gDodongosCavernRoom8MinimapTex,
    gDodongosCavernRoom9MinimapTex,
    gDodongosCavernRoom10MinimapTex,
    gDodongosCavernRoom11MinimapTex,
    gDodongosCavernRoom12MinimapTex,
    gDodongosCavernRoom13MinimapTex,
    gDodongosCavernRoom14MinimapTex,
    gDodongosCavernRoom15MinimapTex,
    gDodongosCavernRoom0Floor3MinimapTex,
    gDodongosCavernRoom2Floor3MinimapTex,
    gDodongosCavernRoom3Floor3MinimapTex,
    gJabuRoom0MinimapTex,
    gJabuRoom1MinimapTex,
    gJabuRoom2MinimapTex,
    gJabuRoom3MinimapTex,
    gJabuRoom4MinimapTex,
    gJabuRoom5MinimapTex,
    gJabuRoom6MinimapTex,
    gJabuRoom7MinimapTex,
    gJabuRoom8MinimapTex,
    gJabuRoom9MinimapTex,
    gJabuRoom10MinimapTex,
    gJabuRoom11MinimapTex,
    gJabuRoom12MinimapTex,
    gJabuRoom13MinimapTex,
    gJabuRoom14MinimapTex,
    gJabuRoom1Basement1MinimapTex,
    gJabuRoom6Basement1MinimapTex,
    gForestTempleRoom0Floor1MinimapTex,
    gForestTempleRoom1MinimapTex,
    gForestTempleRoom2MinimapTex,
    gForestTempleRoom3MinimapTex,
    gForestTempleRoom4MinimapTex,
    gForestTempleRoom5MinimapTex,
    gForestTempleRoom6Floor1MinimapTex,
    gForestTempleRoom7Floor1MinimapTex,
    gForestTempleRoom8Floor1MinimapTex,
    gForestTempleRoom9MinimapTex,
    gForestTempleRoom10MinimapTex,
    gForestTempleRoom11Floor1MinimapTex,
    gForestTempleRoom12MinimapTex,
    gForestTempleRoom13MinimapTex,
    gForestTempleRoom14MinimapTex,
    gForestTempleRoom15MinimapTex,
    gForestTempleRoom16MinimapTex,
    gForestTempleRoom17MinimapTex,
    gForestTempleRoom18MinimapTex,
    gForestTempleRoom19MinimapTex,
    gForestTempleRoom20MinimapTex,
    gForestTempleRoom21MinimapTex,
    gForestTempleRoom0Floor3MinimapTex,
    gForestTempleRoom6Floor3MinimapTex,
    gForestTempleRoom7Floor3MinimapTex,
    gForestTempleRoom8Floor3MinimapTex,
    gForestTempleRoom11Floor3MinimapTex,
    gFireTempleRoom0MinimapTex,
    gFireTempleRoom1MinimapTex,
    gFireTempleRoom2MinimapTex,
    gFireTempleRoom3MinimapTex,
    gFireTempleRoom4Floor1MinimapTex,
    gFireTempleRoom5Floor1MinimapTex,
    gFireTempleRoom6Floor1MinimapTex,
    gFireTempleRoom7Floor1MinimapTex,
    gFireTempleRoom8MinimapTex,
    gFireTempleRoom9MinimapTex,
    gFireTempleRoom10Floor1MinimapTex,
    gFireTempleRoom11Floor1MinimapTex,
    gFireTempleRoom12Floor1MinimapTex,
    gFireTempleRoom13Floor1MinimapTex,
    gFireTempleRoom14MinimapTex,
    gFireTempleRoom15MinimapTex,
    gFireTempleRoom16MinimapTex,
    gFireTempleRoom17MinimapTex,
    gFireTempleRoom18MinimapTex,
    gFireTempleRoom19MinimapTex,
    gFireTempleRoom20MinimapTex,
    gFireTempleRoom21Floor1MinimapTex,
    gFireTempleRoom22MinimapTex,
    gFireTempleRoom23MinimapTex,
    gFireTempleRoom24Floor1MinimapTex,
    gFireTempleRoom25MinimapTex,
    gFireTempleRoom4Floor3MinimapTex,
    gFireTempleRoom5Floor3MinimapTex,
    gFireTempleRoom6Floor2MinimapTex,
    gFireTempleRoom6Floor3MinimapTex,
    gFireTempleRoom7Floor3MinimapTex,
    gFireTempleRoom10Floor2MinimapTex,
    gFireTempleRoom10Floor3MinimapTex,
    gFireTempleRoom11Floor3MinimapTex,
    gFireTempleRoom12Floor3MinimapTex,
    gFireTempleRoom13Floor3MinimapTex,
    gFireTempleRoom21Floor3MinimapTex,
    gFireTempleRoom24Floor3MinimapTex,
    gWaterTempleRoom0Floor3MinimapTex,
    gWaterTempleRoom1Floor3MinimapTex,
    gWaterTempleRoom2MinimapTex,
    gWaterTempleRoom3Floor3MinimapTex,
    gWaterTempleRoom4Floor3MinimapTex,
    gWaterTempleRoom5Floor3MinimapTex,
    gWaterTempleRoom6MinimapTex,
    gWaterTempleRoom7MinimapTex,
    gWaterTempleRoom8Floor3MinimapTex,
    gWaterTempleRoom9Floor3MinimapTex,
    gWaterTempleRoom10Floor3MinimapTex,
    gWaterTempleRoom11MinimapTex,
    gWaterTempleRoom12Floor3MinimapTex,
    gWaterTempleRoom13MinimapTex,
    gWaterTempleRoom14Floor3MinimapTex,
    gWaterTempleRoom15Floor3MinimapTex,
    gWaterTempleRoom16MinimapTex,
    gWaterTempleRoom17Floor3MinimapTex,
    gWaterTempleRoom18MinimapTex,
    gWaterTempleRoom19MinimapTex,
    gWaterTempleRoom20Floor3MinimapTex,
    gWaterTempleRoom21Floor3MinimapTex,
    gWaterTempleRoom0Floor2MinimapTex,
    gWaterTempleRoom0Floor1MinimapTex,
    gWaterTempleRoom0Basement1MinimapTex,
    gWaterTempleRoom1Floor2MinimapTex,
    gWaterTempleRoom1Floor1MinimapTex,
    gWaterTempleRoom1Basement1MinimapTex,
    gWaterTempleRoom3Basement1MinimapTex,
    gWaterTempleRoom4Floor2MinimapTex,
    gWaterTempleRoom5Floor2MinimapTex,
    gWaterTempleRoom5Floor1MinimapTex,
    gWaterTempleRoom6Floor2MinimapTex,
    gWaterTempleRoom8Basement1MinimapTex,
    gWaterTempleRoom9Basement1MinimapTex,
    gWaterTempleRoom10Floor2MinimapTex,
    gWaterTempleRoom12Basement1MinimapTex,
    gWaterTempleRoom14Basement1MinimapTex,
    gWaterTempleRoom15Basement1MinimapTex,
    gWaterTempleRoom17Floor2MinimapTex,
    gWaterTempleRoom17Floor1MinimapTex,
    gWaterTempleRoom20Floor2MinimapTex,
    gWaterTempleRoom21Floor1MinimapTex,
    gWaterTempleRoom5Basement1MinimapTex,
    gSpiritTempleRoom0MinimapTex,
    gSpiritTempleRoom1MinimapTex,
    gSpiritTempleRoom2MinimapTex,
    gSpiritTempleRoom3MinimapTex,
    gSpiritTempleRoom4Floor1MinimapTex,
    gSpiritTempleRoom5Floor2MinimapTex,
    gSpiritTempleRoom6MinimapTex,
    gSpiritTempleRoom7MinimapTex,
    gSpiritTempleRoom8MinimapTex,
    gSpiritTempleRoom9MinimapTex,
    gSpiritTempleRoom10MinimapTex,
    gBlankSpiritTempleRoom11MinimapTex,
    gSpiritTempleRoom12MinimapTex,
    gSpiritTempleRoom13MinimapTex,
    gSpiritTempleRoom14MinimapTex,
    gSpiritTempleRoom15Floor1MinimapTex,
    gSpiritTempleRoom16MinimapTex,
    gSpiritTempleRoom17MinimapTex,
    gSpiritTempleRoom18MinimapTex,
    gSpiritTempleRoom19MinimapTex,
    gSpiritTempleRoom20MinimapTex,
    gSpiritTempleRoom21MinimapTex,
    gSpiritTempleRoom22MinimapTex,
    gSpiritTempleRoom23Floor3MinimapTex,
    gSpiritTempleRoom24MinimapTex,
    gSpiritTempleRoom25MinimapTex,
    gSpiritTempleRoom26MinimapTex,
    gSpiritTempleRoom27MinimapTex,
    gSpiritTempleRoom4Floor2MinimapTex,
    gSpiritTempleRoom5Floor3MinimapTex,
    gSpiritTempleRoom15Floor2MinimapTex,
    gSpiritTempleRoom23Floor4MinimapTex,
    gShadowTempleRoom0MinimapTex,
    gShadowTempleRoom1MinimapTex,
    gShadowTempleRoom2MinimapTex,
    gShadowTempleRoom3MinimapTex,
    gShadowTempleRoom4MinimapTex,
    gShadowTempleRoom5MinimapTex,
    gShadowTempleRoom6MinimapTex,
    gShadowTempleRoom7MinimapTex,
    gShadowTempleRoom8Basement2MinimapTex,
    gShadowTempleRoom9Basement3MinimapTex,
    gShadowTempleRoom10MinimapTex,
    gShadowTempleRoom11MinimapTex,
    gShadowTempleRoom12Basement3MinimapTex,
    gShadowTempleRoom13MinimapTex,
    gShadowTempleRoom14Basement3MinimapTex,
    gShadowTempleRoom15MinimapTex,
    gShadowTempleRoom16MinimapTex,
    gShadowTempleRoom17MinimapTex,
    gShadowTempleRoom18MinimapTex,
    gShadowTempleRoom19MinimapTex,
    gShadowTempleRoom20MinimapTex,
    gShadowTempleRoom21Basement3MinimapTex,
    gShadowTempleRoom8Basement3MinimapTex,
    gShadowTempleRoom9Basement4MinimapTex,
    gShadowTempleRoom12Basement4MinimapTex,
    gShadowTempleRoom14Basement4MinimapTex,
    gShadowTempleRoom21Basement4MinimapTex,
    gBottomOfTheWellRoom0Basement1MinimapTex,
    gBottomOfTheWellRoom1Basement1MinimapTex,
    gBottomOfTheWellRoom2MinimapTex,
    gBottomOfTheWellRoom3MinimapTex,
    gBottomOfTheWellRoom4MinimapTex,
    gBottomOfTheWellRoom5MinimapTex,
    gBottomOfTheWellRoom6MinimapTex,
    gBottomOfTheWellRoom0Basement2MinimapTex,
    gBottomOfTheWellRoom1Basement2MinimapTex,
    gBottomOfTheWellRoom1Basement3MinimapTex,
    gIceCavernRoom0MinimapTex,
    gIceCavernRoom1MinimapTex,
    gIceCavernRoom2MinimapTex,
    gIceCavernRoom3MinimapTex,
    gIceCavernRoom4MinimapTex,
    gIceCavernRoom5MinimapTex,
    gIceCavernRoom6MinimapTex,
    gIceCavernRoom7MinimapTex,
    gIceCavernRoom8MinimapTex,
    gIceCavernRoom9MinimapTex,
    gIceCavernRoom10MinimapTex,
    gIceCavernRoom11MinimapTex,
};

void Map_InitData(PlayState* play, s16 room) {
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s16 extendedMapIndex;

    switch (play->sceneNum) {
        case SCENE_HYRULE_FIELD:
        case SCENE_KAKARIKO_VILLAGE:
        case SCENE_GRAVEYARD:
        case SCENE_ZORAS_RIVER:
        case SCENE_KOKIRI_FOREST:
        case SCENE_SACRED_FOREST_MEADOW:
        case SCENE_LAKE_HYLIA:
        case SCENE_ZORAS_DOMAIN:
        case SCENE_ZORAS_FOUNTAIN:
        case SCENE_GERUDO_VALLEY:
        case SCENE_LOST_WOODS:
        case SCENE_DESERT_COLOSSUS:
        case SCENE_GERUDOS_FORTRESS:
        case SCENE_HAUNTED_WASTELAND:
        case SCENE_HYRULE_CASTLE:
        case SCENE_DEATH_MOUNTAIN_TRAIL:
        case SCENE_DEATH_MOUNTAIN_CRATER:
        case SCENE_GORON_CITY:
        case SCENE_LON_LON_RANCH:
        case SCENE_OUTSIDE_GANONS_CASTLE:
            extendedMapIndex = mapIndex;
            if (play->sceneNum == SCENE_GRAVEYARD) {
                if (CHECK_QUEST_ITEM(QUEST_SONG_NOCTURNE)) {
                    extendedMapIndex = 0x14; // Entrance to Shadow Temple visible
                }
            } else if (play->sceneNum == SCENE_LAKE_HYLIA) {
                if ((LINK_AGE_IN_YEARS == YEARS_ADULT) &&
                    ((!IS_RANDO && !CHECK_QUEST_ITEM(QUEST_MEDALLION_WATER)) ||
                     (IS_RANDO && !Flags_GetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER)))) {
                    extendedMapIndex = 0x15; // Lowered water level
                }
            } else if (play->sceneNum == SCENE_GERUDO_VALLEY) {
                if ((LINK_AGE_IN_YEARS == YEARS_ADULT) && !GET_EVENTCHKINF_CARPENTERS_FREE_ALL()) {
                    extendedMapIndex = 0x16; // Bridge not built
                }
            } else if (play->sceneNum == SCENE_GERUDOS_FORTRESS) {
                if ((!IS_RANDO && GET_EVENTCHKINF_CARPENTERS_FREE_ALL()) ||
                    (IS_RANDO && CHECK_QUEST_ITEM(QUEST_GERUDO_CARD))) {
                    extendedMapIndex = 0x17; // Horseback archery visible
                }
            }
            osSyncPrintf(VT_FGCOL(BLUE));
            osSyncPrintf("ＫＫＫ＝%d\n", extendedMapIndex);
            osSyncPrintf(VT_RST);
            sEntranceIconMapIndex = extendedMapIndex;
            // DmaMgr_SendRequest1(interfaceCtx->mapSegment,
            //(uintptr_t)_map_grand_staticSegmentRomStart + gMapData->owMinimapTexOffset[extendedMapIndex],
            // gMapData->owMinimapTexSize[mapIndex], __FILE__, __LINE__);

            if (sEntranceIconMapIndex < 24) {
                play->interfaceCtx.mapSegment[0] = ResourceGetDataByName(minimapTableOW[sEntranceIconMapIndex]);
                play->interfaceCtx.mapSegmentName[0] = minimapTableOW[sEntranceIconMapIndex];
            }

            interfaceCtx->unk_258 = mapIndex;
            break;
        case SCENE_DEKU_TREE:
        case SCENE_DODONGOS_CAVERN:
        case SCENE_JABU_JABU:
        case SCENE_FOREST_TEMPLE:
        case SCENE_FIRE_TEMPLE:
        case SCENE_WATER_TEMPLE:
        case SCENE_SPIRIT_TEMPLE:
        case SCENE_SHADOW_TEMPLE:
        case SCENE_BOTTOM_OF_THE_WELL:
        case SCENE_ICE_CAVERN:
        case SCENE_DEKU_TREE_BOSS:
        case SCENE_DODONGOS_CAVERN_BOSS:
        case SCENE_JABU_JABU_BOSS:
        case SCENE_FOREST_TEMPLE_BOSS:
        case SCENE_FIRE_TEMPLE_BOSS:
        case SCENE_WATER_TEMPLE_BOSS:
        case SCENE_SPIRIT_TEMPLE_BOSS:
        case SCENE_SHADOW_TEMPLE_BOSS:
            osSyncPrintf(VT_FGCOL(YELLOW));
            // "Deku Tree Dungeon MAP Texture DMA"
            osSyncPrintf("デクの樹ダンジョンＭＡＰ テクスチャＤＭＡ(%x) scene_id_offset=%d  VREG(30)=%d\n", room,
                         mapIndex, VREG(30));
            osSyncPrintf(VT_RST);
            // DmaMgr_SendRequest1(play->interfaceCtx.mapSegment,
            //(uintptr_t)_map_i_staticSegmentRomStart +
            //((gMapData->dgnMinimapTexIndexOffset[mapIndex] + room) * 0xFF0),
            // 0xFF0, __FILE__, __LINE__);

            play->interfaceCtx.mapSegment[0] =
                ResourceGetDataByName(minimapTableDangeon[gMapData->dgnMinimapTexIndexOffset[mapIndex] + room]);
            play->interfaceCtx.mapSegmentName[0] =
                minimapTableDangeon[gMapData->dgnMinimapTexIndexOffset[mapIndex] + room];
            R_COMPASS_OFFSET_X = gMapData->roomCompassOffsetX[mapIndex][room];
            R_COMPASS_OFFSET_Y = gMapData->roomCompassOffsetY[mapIndex][room];
            Map_SetFloorPalettesData(play, VREG(30));
            osSyncPrintf("ＭＡＰ 各階ＯＮチェック\n"); // "MAP Individual Floor ON Check"
            break;
    }
}

void Map_InitRoomData(PlayState* play, s16 room) {
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;

    osSyncPrintf("＊＊＊＊＊＊＊\n＊＊＊＊＊＊＊\nroom_no=%d (%d)(%d)\n＊＊＊＊＊＊＊\n＊＊＊＊＊＊＊\n", room,
                 mapIndex, play->sceneNum);

    if (room >= 0) {
        switch (play->sceneNum) {
            case SCENE_DEKU_TREE:
            case SCENE_DODONGOS_CAVERN:
            case SCENE_JABU_JABU:
            case SCENE_FOREST_TEMPLE:
            case SCENE_FIRE_TEMPLE:
            case SCENE_WATER_TEMPLE:
            case SCENE_SPIRIT_TEMPLE:
            case SCENE_SHADOW_TEMPLE:
            case SCENE_BOTTOM_OF_THE_WELL:
            case SCENE_ICE_CAVERN:
            case SCENE_DEKU_TREE_BOSS:
            case SCENE_DODONGOS_CAVERN_BOSS:
            case SCENE_JABU_JABU_BOSS:
            case SCENE_FOREST_TEMPLE_BOSS:
            case SCENE_FIRE_TEMPLE_BOSS:
            case SCENE_WATER_TEMPLE_BOSS:
            case SCENE_SPIRIT_TEMPLE_BOSS:
            case SCENE_SHADOW_TEMPLE_BOSS:
                gSaveContext.sceneFlags[mapIndex].rooms |= gBitFlags[room];
                osSyncPrintf("ＲＯＯＭ＿ＩＮＦ＝%d\n", gSaveContext.sceneFlags[mapIndex].rooms);
                interfaceCtx->mapRoomNum = room;
                interfaceCtx->unk_25A = mapIndex;
                Map_SetPaletteData(play, room);
                osSyncPrintf(VT_FGCOL(YELLOW));
                osSyncPrintf("部屋部屋＝%d\n", room); // "Room Room = %d"
                osSyncPrintf(VT_RST);
                Map_InitData(play, room);
                break;
        }
    } else {
        interfaceCtx->mapRoomNum = 0;
    }

    if (gSaveContext.sunsSongState != SUNSSONG_SPEED_TIME) {
        gSaveContext.sunsSongState = SUNSSONG_INACTIVE;
    }
}

void Map_Destroy(PlayState* play) {
    MapMark_ClearPointers(play);
    gMapData = NULL;
}

void Map_Init(PlayState* play) {
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;

    gMapData = &gMapDataTable;

    interfaceCtx->unk_258 = -1;
    interfaceCtx->unk_25A = -1;

    interfaceCtx->mapSegment = GAMESTATE_ALLOC_MC(&play->state, 2 * sizeof(char*));
    // "ＭＡＰ texture initialization scene_data_ID=%d mapSegment=%x"
    osSyncPrintf("\n\n\nＭＡＰ テクスチャ初期化   scene_data_ID=%d\nmapSegment=%x\n\n", play->sceneNum,
                 interfaceCtx->mapSegment, play);
    assert(interfaceCtx->mapSegment != NULL);

    switch (play->sceneNum) {
        case SCENE_HYRULE_FIELD:
        case SCENE_KAKARIKO_VILLAGE:
        case SCENE_GRAVEYARD:
        case SCENE_ZORAS_RIVER:
        case SCENE_KOKIRI_FOREST:
        case SCENE_SACRED_FOREST_MEADOW:
        case SCENE_LAKE_HYLIA:
        case SCENE_ZORAS_DOMAIN:
        case SCENE_ZORAS_FOUNTAIN:
        case SCENE_GERUDO_VALLEY:
        case SCENE_LOST_WOODS:
        case SCENE_DESERT_COLOSSUS:
        case SCENE_GERUDOS_FORTRESS:
        case SCENE_HAUNTED_WASTELAND:
        case SCENE_HYRULE_CASTLE:
        case SCENE_DEATH_MOUNTAIN_TRAIL:
        case SCENE_DEATH_MOUNTAIN_CRATER:
        case SCENE_GORON_CITY:
        case SCENE_LON_LON_RANCH:
        case SCENE_OUTSIDE_GANONS_CASTLE:
            mapIndex = play->sceneNum - SCENE_HYRULE_FIELD;
            R_MAP_INDEX = gSaveContext.mapIndex = mapIndex;
            R_COMPASS_SCALE_X = gMapData->owCompassInfo[mapIndex][0];
            R_COMPASS_SCALE_Y = gMapData->owCompassInfo[mapIndex][1];
            R_COMPASS_OFFSET_X = gMapData->owCompassInfo[mapIndex][2];
            R_COMPASS_OFFSET_Y = gMapData->owCompassInfo[mapIndex][3];
            Map_InitData(play, mapIndex);
            R_OW_MINIMAP_X = gMapData->owMinimapPosX[mapIndex];
            R_OW_MINIMAP_Y = gMapData->owMinimapPosY[mapIndex];
            break;
        case SCENE_DEKU_TREE:
        case SCENE_DODONGOS_CAVERN:
        case SCENE_JABU_JABU:
        case SCENE_FOREST_TEMPLE:
        case SCENE_FIRE_TEMPLE:
        case SCENE_WATER_TEMPLE:
        case SCENE_SPIRIT_TEMPLE:
        case SCENE_SHADOW_TEMPLE:
        case SCENE_BOTTOM_OF_THE_WELL:
        case SCENE_ICE_CAVERN:
        case SCENE_GANONS_TOWER:
        case SCENE_GERUDO_TRAINING_GROUND:
        case SCENE_THIEVES_HIDEOUT:
        case SCENE_INSIDE_GANONS_CASTLE:
        case SCENE_GANONS_TOWER_COLLAPSE_INTERIOR:
        case SCENE_INSIDE_GANONS_CASTLE_COLLAPSE:
        case SCENE_TREASURE_BOX_SHOP:
        case SCENE_DEKU_TREE_BOSS:
        case SCENE_DODONGOS_CAVERN_BOSS:
        case SCENE_JABU_JABU_BOSS:
        case SCENE_FOREST_TEMPLE_BOSS:
        case SCENE_FIRE_TEMPLE_BOSS:
        case SCENE_WATER_TEMPLE_BOSS:
        case SCENE_SPIRIT_TEMPLE_BOSS:
        case SCENE_SHADOW_TEMPLE_BOSS:
            mapIndex =
                (play->sceneNum >= SCENE_DEKU_TREE_BOSS) ? play->sceneNum - SCENE_DEKU_TREE_BOSS : play->sceneNum;
            R_MAP_INDEX = gSaveContext.mapIndex = mapIndex;
            if ((play->sceneNum <= SCENE_ICE_CAVERN) || (play->sceneNum >= SCENE_DEKU_TREE_BOSS)) {
                R_COMPASS_SCALE_X = gMapData->dgnCompassInfo[mapIndex][0];
                R_COMPASS_SCALE_Y = gMapData->dgnCompassInfo[mapIndex][1];
                R_COMPASS_OFFSET_X = gMapData->dgnCompassInfo[mapIndex][2];
                R_COMPASS_OFFSET_Y = gMapData->dgnCompassInfo[mapIndex][3];
                R_MAP_TEX_INDEX = R_MAP_TEX_INDEX_BASE = gMapData->dgnMinimapTexIndexBase[mapIndex];
                Map_InitRoomData(play, play->roomCtx.curRoom.num);
                MapMark_Init(play);
            }
            break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// THAI: circular minimap.
// The map is drawn inside a circle that scrolls so the player is always in the middle. Icons that fall outside the
// circle (dungeon entrances, chests, boss room, the spot you came in from) are pinned to the edge of the circle.
// A magic arc (12 o'clock to 3 o'clock) and a life arc (starts just after 3 o'clock, grows with every heart
// container) are drawn around it. Everything is built from textured / flat triangles in 1/10 pixel units.
// ---------------------------------------------------------------------------------------------------------------
static f32 sMMScale = 1.0f; // THAI: size setting (Touch > Circular Minimap Size), 0.5 .. 2.0
// THAI: big minimap. While it is drawn the whole map is shown, so nothing is pinned to a circle edge and the
// player dot sits where the player is instead of in the middle.
static s32 sMMBig = false;
static f32 sMMBigZoom = 2.0f;
static f32 sMMPlayerOx = 0.0f; // player dot, as an offset from the centre (screen units, y down)
static f32 sMMPlayerOy = 0.0f;
#define MM_BIG_BOX_W 210.0f // the big map is fitted inside this box (320x240 screen units)
#define MM_BIG_BOX_H 160.0f
#define MM_RADIUS (sMMBig ? 1000.0f : 33.0f * sMMScale) // radius of the map circle, in 320x240 screen units
#define MM_ZOOM (sMMBig ? sMMBigZoom : 1.5f * sMMScale)  // screen units per map texel (bigger = the map scrolls more)
#define MM_RING_GAP (2.5f * sMMScale)  // gap between the map circle and the magic / life arcs
#define MM_RING_WIDTH (4.0f * sMMScale)
#define MM_OUTER (MM_RADIUS + MM_RING_GAP + MM_RING_WIDTH + 1.0f) // whole widget, used for the tap area
#define MM_SEGS 28                                                // sides of the circle polygon (+4 from clipping <= 32)
#define MM_DEG_PER_HEART 12.0f                                    // arc length of one heart container
#define MM_LIFE_START_DEG 96.0f                                   // degrees clockwise from 12 o'clock
#define MM_LIFE_MAX_DEG 248.0f                                    // the life arc never gets longer than this
#define MM_MAGIC_DEG 90.0f                                        // magic arc: 12 o'clock -> 3 o'clock
#define MM_PI 3.14159265f
#define MM_S16(v) ((s16)(((v) >= 0.0f) ? ((v) + 0.5f) : ((v)-0.5f)))
#define MM_ALPHA(x) ((u8)(((x) * sMM.alpha) / 255))

typedef struct {
    f32 cx, cy;       // centre of the circle on screen (320x240 rect coordinates, y down)
    f32 pTx, pTy;     // the texel of the map that sits in the middle of the circle
    s32 mapStartX;    // where the map texture is drawn on the original N64 screen
    s32 mapStartY;
    s32 mapW, mapH;   // map texture size in texels
    s32 mirror;       // mirrored world
    s32 alpha;        // minimap alpha 0..255
} MinimapCircle;

static MinimapCircle sMM;

// THAI: the part of a map picture that is really drawn, in texels (x1 / y1 are exclusive edges). Used to cut off the
// rectangle frames some room pictures have, see Minimap_FrameCrop.
typedef struct {
    f32 x0, y0, x1, y1;
} MinimapCrop;

static void Minimap_CalcCenter(f32* outX, f32* outY) {
    s32 posType = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0);
    s32 useMargins = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0;
    f32 posX = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
    f32 posY = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0);
    f32 edge = MM_OUTER + 4.0f;
    f32 x;
    f32 y = SCREEN_HEIGHT - edge + (useMargins ? Bottom_MM_Margin : 0);

    if (posType == ANCHOR_LEFT) {
        x = OTRGetDimensionFromLeftEdge(edge + posX + (useMargins ? Left_MM_Margin : 0));
        y += posY;
    } else if (posType == ANCHOR_RIGHT) {
        x = OTRGetDimensionFromRightEdge(SCREEN_WIDTH - edge + posX + (useMargins ? Right_MM_Margin : 0));
        y += posY;
    } else if (posType == ANCHOR_NONE) {
        x = posX + edge;
        y += posY;
    } else {
        x = OTRGetDimensionFromRightEdge(SCREEN_WIDTH - edge + (useMargins ? Right_MM_Margin : 0));
    }
    *outX = x;
    *outY = y;
}

// World position -> texel of the minimap texture (same maths the old minimap used for its arrow).
static void Minimap_WorldToTexel(f32 wx, f32 wz, f32* tx, f32* ty) {
    f32 scaleX = (R_COMPASS_SCALE_X != 0) ? (f32)R_COMPASS_SCALE_X : 1.0f;
    f32 scaleY = (R_COMPASS_SCALE_Y != 0) ? (f32)R_COMPASS_SCALE_Y : 1.0f;
    f32 offX = R_COMPASS_OFFSET_X / 10.0f - (sMM.mapStartX - SCREEN_WIDTH / 2);

    *tx = offX + wx / (scaleX * 10.0f);
    *ty = SCREEN_HEIGHT / 2 - R_COMPASS_OFFSET_Y / 10.0f + wz / (scaleY * 10.0f) - sMM.mapStartY;
}

// Texel -> offset from the middle of the circle, in screen units (y down).
static void Minimap_TexelToOffset(f32 tx, f32 ty, f32* ox, f32* oy) {
    *ox = (sMM.mirror ? -1.0f : 1.0f) * (tx - sMM.pTx) * MM_ZOOM;
    *oy = (ty - sMM.pTy) * MM_ZOOM;
}

// Pulls a point that is outside the circle back onto the edge.
static void Minimap_ClampOffset(f32* ox, f32* oy, f32 limit) {
    f32 d2 = (*ox) * (*ox) + (*oy) * (*oy);

    if (d2 > limit * limit) {
        f32 k = limit / sqrtf(d2);
        *ox *= k;
        *oy *= k;
    }
}

// Where an 8x8 icon standing on texel (tx, ty) goes, as the top-left corner in quarter pixels (the unit
// gSPWideTextureRectangle takes). Icons outside the circle sit on its edge.
void Minimap_GetCircleIconRect(f32 tx, f32 ty, s32* left4, s32* top4) {
    f32 ox, oy;

    Minimap_TexelToOffset(tx, ty, &ox, &oy);
    Minimap_ClampOffset(&ox, &oy, MM_RADIUS - 4.5f);
    *left4 = (s32)((sMM.cx + ox - 4.0f) * 4.0f);
    *top4 = (s32)((sMM.cy + oy - 4.0f) * 4.0f);
}

static void Minimap_SetMatrix(PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);

    Matrix_Translate(sMM.cx - SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f - sMM.cy, 0.0f, MTXMODE_NEW);
    Matrix_Scale(0.1f, 0.1f, 0.1f, MTXMODE_APPLY);
    gSPMatrix(OVERLAY_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_SetFlatMode(PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);

    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_SetColor(PlayState* play, u8 r, u8 g, u8 b, u8 a) {
    OPEN_DISPS(play->state.gfxCtx);

    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, r, g, b, a);

    CLOSE_DISPS(play->state.gfxCtx);
}

// Draws a convex polygon as a triangle fan. Points are offsets from the centre of the circle (screen units,
// y down). tu / tv are texel coordinates, or NULL for a flat colour.
static void Minimap_EmitFan(PlayState* play, const f32* ox, const f32* oy, const f32* tu, const f32* tv, s32 n) {
    Vtx* vtx;
    s32 i;

    if (n < 3 || n > 32) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    vtx = Graph_Alloc(play->state.gfxCtx, n * sizeof(Vtx));
    for (i = 0; i < n; i++) {
        f32 px = ox[i] * 10.0f;
        f32 py = -oy[i] * 10.0f;

        vtx[i].v.ob[0] = MM_S16(px);
        vtx[i].v.ob[1] = MM_S16(py);
        vtx[i].v.ob[2] = 0;
        vtx[i].v.flag = 0;
        vtx[i].v.tc[0] = (tu != NULL) ? MM_S16(tu[i] * 32.0f) : 0;
        vtx[i].v.tc[1] = (tv != NULL) ? MM_S16(tv[i] * 32.0f) : 0;
        vtx[i].v.cn[0] = 255;
        vtx[i].v.cn[1] = 255;
        vtx[i].v.cn[2] = 255;
        vtx[i].v.cn[3] = 255;
    }
    gSPVertex(OVERLAY_DISP++, vtx, n, 0);
    for (i = 1; i < n - 1; i++) {
        gSP1Triangle(OVERLAY_DISP++, 0, i, i + 1, 0);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_DrawDisc(PlayState* play, f32 cx, f32 cy, f32 r, s32 segs, u8 cr, u8 cg, u8 cb, u8 ca) {
    f32 x[32];
    f32 y[32];
    s32 i;

    if (segs > 32) {
        segs = 32;
    }
    for (i = 0; i < segs; i++) {
        f32 a = (2.0f * MM_PI * i) / segs;

        x[i] = cx + r * sinf(a);
        y[i] = cy - r * cosf(a);
    }
    Minimap_SetColor(play, cr, cg, cb, ca);
    Minimap_EmitFan(play, x, y, NULL, NULL, segs);
}

// A ring segment. Angles are in degrees, clockwise from 12 o'clock.
static void Minimap_DrawArc(PlayState* play, f32 a0, f32 a1, f32 r0, f32 r1) {
    s32 total;
    s32 done = 0;
    f32 step;

    if (a1 <= a0) {
        return;
    }
    total = (s32)((a1 - a0) / 5.0f) + 1;
    if (total < 1) {
        total = 1;
    }
    step = (a1 - a0) / total;

    OPEN_DISPS(play->state.gfxCtx);

    while (done < total) {
        s32 n = MIN(total - done, 14);
        Vtx* vtx = Graph_Alloc(play->state.gfxCtx, (n + 1) * 2 * sizeof(Vtx));
        s32 i;

        for (i = 0; i <= n; i++) {
            f32 a = (a0 + (done + i) * step) * (MM_PI / 180.0f);
            f32 s = sinf(a);
            f32 c = cosf(a);
            s32 k;

            for (k = 0; k < 2; k++) {
                f32 r = (k == 0) ? r0 : r1;
                Vtx* v = &vtx[i * 2 + k];

                v->v.ob[0] = MM_S16(s * r * 10.0f);
                v->v.ob[1] = MM_S16(c * r * 10.0f);
                v->v.ob[2] = 0;
                v->v.flag = 0;
                v->v.tc[0] = 0;
                v->v.tc[1] = 0;
                v->v.cn[0] = 255;
                v->v.cn[1] = 255;
                v->v.cn[2] = 255;
                v->v.cn[3] = 255;
            }
        }
        gSPVertex(OVERLAY_DISP++, vtx, (n + 1) * 2, 0);
        for (i = 0; i < n; i++) {
            gSP2Triangles(OVERLAY_DISP++, i * 2, i * 2 + 1, i * 2 + 3, 0, i * 2, i * 2 + 3, i * 2 + 2, 0);
        }
        done += n;
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

// One pass of Sutherland-Hodgman clipping against a single map edge.
static s32 Minimap_ClipEdge(const f32* inX, const f32* inY, s32 n, f32* outX, f32* outY, s32 axis, f32 limit,
                            s32 keepGreater) {
    s32 m = 0;
    s32 i;
    s32 prev = n - 1;

    for (i = 0; i < n; i++) {
        f32 cc = (axis == 0) ? inX[i] : inY[i];
        f32 pc = (axis == 0) ? inX[prev] : inY[prev];
        s32 curIn = keepGreater ? (cc >= limit) : (cc <= limit);
        s32 prevIn = keepGreater ? (pc >= limit) : (pc <= limit);

        if (curIn != prevIn && m < 38) {
            f32 t = (limit - pc) / (cc - pc);

            outX[m] = inX[prev] + (inX[i] - inX[prev]) * t;
            outY[m] = inY[prev] + (inY[i] - inY[prev]) * t;
            if (axis == 0) {
                outX[m] = limit;
            } else {
                outY[m] = limit;
            }
            m++;
        }
        if (curIn && m < 38) {
            outX[m] = inX[i];
            outY[m] = inY[i];
            m++;
        }
        prev = i;
    }
    return m;
}

// The part of the map texture that is inside the circle, drawn as one polygon.
static void Minimap_DrawMapPolygonAt(PlayState* play, f32 rdx, f32 rdy, const MinimapCrop* crop) {
    f32 ax[40], ay[40], bx[40], by[40];
    f32 ox[40], oy[40];
    f32 m = sMM.mirror ? -1.0f : 1.0f;
    s32 n = MM_SEGS;
    s32 i;

    for (i = 0; i < n; i++) {
        f32 a = (2.0f * MM_PI * i) / n;
        f32 sx = MM_RADIUS * sinf(a);
        f32 sy = -MM_RADIUS * cosf(a);

        ax[i] = sMM.pTx + m * sx / MM_ZOOM - rdx;
        ay[i] = sMM.pTy + sy / MM_ZOOM - rdy;
    }

    n = Minimap_ClipEdge(ax, ay, n, bx, by, 0, crop->x0, 1);
    if (n < 3) {
        return;
    }
    n = Minimap_ClipEdge(bx, by, n, ax, ay, 0, crop->x1, 0);
    if (n < 3) {
        return;
    }
    n = Minimap_ClipEdge(ax, ay, n, bx, by, 1, crop->y0, 1);
    if (n < 3) {
        return;
    }
    n = Minimap_ClipEdge(bx, by, n, ax, ay, 1, crop->y1, 0);
    if (n < 3 || n > 32) {
        return;
    }

    for (i = 0; i < n; i++) {
        Minimap_TexelToOffset(ax[i] + rdx, ay[i] + rdy, &ox[i], &oy[i]);
    }
    Minimap_EmitFan(play, ox, oy, ax, ay, n);
}

static void Minimap_DrawMapPolygon(PlayState* play) {
    MinimapCrop full = { 0.0f, 0.0f, (f32)sMM.mapW, (f32)sMM.mapH };

    Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f, &full);
}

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

// THAI: many dungeon room pictures are drawn inside a rectangle (a frame around the whole room). When the rooms are
// connected those rectangles lie on top of each other and hide the real map lines. The old version only looked at the
// very edge of the 96x85 picture, but the frame can be anywhere in the picture (and be several texels thick), so it
// was never found. Now: take the box around everything that is lit in the picture; if all 4 sides of that box are
// (nearly) solid lines it is a frame, so it is peeled off, one ring at a time (thick and double frames too), as long as
// something is left inside. The picture is then drawn only inside what is left, half a texel further in so the
// smoothing of the texture does not pull a faint line of the frame back in.
// Pictures without such a frame (or in another format) are drawn whole. CVar enhancements.TouchMinimapCropFrames = 0
// turns this off.
#define MM_FRAME_CACHE 192
#define MM_PX(d, x, y) ((((d)[(y) * 48 + ((x) >> 1)]) >> (((x) & 1) ? 0 : 4)) & 0xF)
#define MM_TEX_W 96
#define MM_TEX_H 85
#define MM_FRAME_SOLID 75  // a side counts as a frame line when at least this many percent of it is lit
#define MM_FRAME_MIN_LEFT 12 // never peel a frame when fewer lit texels than this would be left inside

static s32 Minimap_CountLit(const u8* d, s32 x0, s32 y0, s32 x1, s32 y1) {
    s32 n = 0;
    s32 x, y;

    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            n += (MM_PX(d, x, y) != 0);
        }
    }
    return n;
}

// r[] = x0, y0, x1, y1 (inclusive texel numbers) of what is left after peeling the frames.
static void Minimap_PeelFrames(const u8* d, s32* r) {
    s32 x0 = 0, y0 = 0, x1 = MM_TEX_W - 1, y1 = MM_TEX_H - 1;
    s32 iter;

    for (iter = 0; iter < 10; iter++) {
        s32 minX = 1000, minY = 1000, maxX = -1, maxY = -1;
        s32 x, y, w, h;
        s32 top = 0, bottom = 0, left = 0, right = 0;

        for (y = y0; y <= y1; y++) {
            for (x = x0; x <= x1; x++) {
                if (MM_PX(d, x, y) != 0) {
                    minX = MIN(minX, x);
                    maxX = MAX(maxX, x);
                    minY = MIN(minY, y);
                    maxY = MAX(maxY, y);
                }
            }
        }
        if (maxX < 0) {
            break;
        }
        w = maxX - minX + 1;
        h = maxY - minY + 1;
        if (w < 10 || h < 10) {
            break; // too small to be a frame
        }
        for (x = minX; x <= maxX; x++) {
            top += (MM_PX(d, x, minY) != 0);
            bottom += (MM_PX(d, x, maxY) != 0);
        }
        for (y = minY; y <= maxY; y++) {
            left += (MM_PX(d, minX, y) != 0);
            right += (MM_PX(d, maxX, y) != 0);
        }
        if (top * 100 < w * MM_FRAME_SOLID || bottom * 100 < w * MM_FRAME_SOLID ||
            left * 100 < h * MM_FRAME_SOLID || right * 100 < h * MM_FRAME_SOLID) {
            break; // the outline of what is left is not a frame
        }
        if (Minimap_CountLit(d, minX + 1, minY + 1, maxX - 1, maxY - 1) < MM_FRAME_MIN_LEFT) {
            break; // only the frame is there: keep it, the room would be empty otherwise
        }
        x0 = minX + 1;
        y0 = minY + 1;
        x1 = maxX - 1;
        y1 = maxY - 1;
    }
    r[0] = x0;
    r[1] = y0;
    r[2] = x1;
    r[3] = y1;
}

static MinimapCrop Minimap_FrameCrop(const char* tex) {
    static const char* sTex[MM_FRAME_CACHE];
    static MinimapCrop sCrop[MM_FRAME_CACHE];
    static s32 sCount = 0;
    MinimapCrop full = { 0.0f, 0.0f, (f32)MM_TEX_W, (f32)MM_TEX_H };
    MinimapCrop out;
    const u8* data;
    s32 r[4];
    s32 i;

    if (tex == NULL || !CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapCropFrames"), 1)) {
        return full;
    }
    for (i = 0; i < sCount; i++) {
        if (sTex[i] == tex) {
            return sCrop[i];
        }
    }
    data = (const u8*)ResourceGetDataByName(tex);
    if (data == NULL) {
        return full;
    }
    Minimap_PeelFrames(data, r);
    if (r[0] == 0 && r[1] == 0 && r[2] == MM_TEX_W - 1 && r[3] == MM_TEX_H - 1) {
        out = full; // nothing was peeled
    } else {
        out.x0 = r[0] + 0.5f;
        out.y0 = r[1] + 0.5f;
        out.x1 = r[2] + 0.5f;
        out.y1 = r[3] + 0.5f;
    }
    if (sCount < MM_FRAME_CACHE) {
        sTex[sCount] = tex;
        sCrop[sCount] = out;
        sCount++;
    }
    return out;
}

// One room picture, moved by (rdx, rdy) texels. Small map: the part inside the circle. Big map: the whole picture.
static void Minimap_DrawRoomTex(PlayState* play, const char* tex, f32 rdx, f32 rdy, Color_RGB8 color, s32 alpha) {
    f32 x[4], y[4], u[4], v[4];
    MinimapCrop c = Minimap_FrameCrop(tex);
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
        u[0] = c.x0; v[0] = c.y0;
        u[1] = c.x1; v[1] = c.y0;
        u[2] = c.x1; v[2] = c.y1;
        u[3] = c.x0; v[3] = c.y1;
        for (i = 0; i < 4; i++) {
            Minimap_TexelToOffset(u[i] + rdx, v[i] + rdy, &x[i], &y[i]);
        }
        Minimap_EmitFan(play, x, y, u, v, 4);
    } else {
        Minimap_DrawMapPolygonAt(play, rdx, rdy, &c);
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

// Magic arc (top right) and life arc (starts after the magic arc, one segment per heart container).
static void Minimap_DrawRings(PlayState* play) {
    f32 r0 = MM_RADIUS + MM_RING_GAP;
    f32 r1 = r0 + MM_RING_WIDTH;
    s32 hearts = gSaveContext.healthCapacity / 0x10;
    f32 perHeart;
    f32 total;
    f32 fill;
    s32 i;

    // thin outline around the map circle
    Minimap_SetColor(play, 0, 0, 0, MM_ALPHA(200));
    Minimap_DrawArc(play, 0.0f, 360.0f, MM_RADIUS, MM_RADIUS + 1.0f);

    // magic
    if (gSaveContext.magicLevel != 0) {
        f32 cap = (gSaveContext.magicCapacity > 0) ? (f32)gSaveContext.magicCapacity
                                                   : (f32)(MAGIC_NORMAL_METER * gSaveContext.magicLevel);
        f32 frac = CLAMP(gSaveContext.magic / cap, 0.0f, 1.0f);

        Minimap_SetColor(play, 20, 40, 20, MM_ALPHA(170));
        Minimap_DrawArc(play, 0.0f, MM_MAGIC_DEG, r0, r1);
        Minimap_SetColor(play, 30, 215, 70, MM_ALPHA(255));
        Minimap_DrawArc(play, 0.0f, MM_MAGIC_DEG * frac, r0, r1);
    }

    // life
    if (hearts < 1) {
        hearts = 1;
    }
    perHeart = MIN(MM_DEG_PER_HEART, MM_LIFE_MAX_DEG / hearts);
    total = perHeart * hearts;
    fill = CLAMP((f32)gSaveContext.health / (f32)gSaveContext.healthCapacity, 0.0f, 1.0f);
    if (gSaveContext.healthCapacity <= 0) {
        fill = 0.0f;
    }

    Minimap_SetColor(play, 50, 10, 10, MM_ALPHA(170));
    Minimap_DrawArc(play, MM_LIFE_START_DEG, MM_LIFE_START_DEG + total, r0, r1);
    Minimap_SetColor(play, 230, 40, 40, MM_ALPHA(255));
    Minimap_DrawArc(play, MM_LIFE_START_DEG, MM_LIFE_START_DEG + total * fill, r0, r1);

    // a thin divider between hearts
    Minimap_SetColor(play, 0, 0, 0, MM_ALPHA(220));
    for (i = 1; i < hearts; i++) {
        f32 a = MM_LIFE_START_DEG + perHeart * i;

        Minimap_DrawArc(play, a - 0.45f, a + 0.45f, r0, r1);
    }
}

static void Minimap_DrawIconTex(PlayState* play, void* tex, f32 tx, f32 ty) {
    s32 left4, top4;

    Minimap_GetCircleIconRect(tx, ty, &left4, &top4);

    OPEN_DISPS(play->state.gfxCtx);

    gDPLoadTextureBlock(OVERLAY_DISP++, tex, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 8, 0, G_TX_NOMIRROR | G_TX_WRAP,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle(OVERLAY_DISP++, left4, top4, left4 + 32, top4 + 32, G_TX_RENDERTILE, 0, 0, 1 << 10,
                            1 << 10);

    CLOSE_DISPS(play->state.gfxCtx);
}

// Dungeon entrance icons on the overworld maps.
static void Minimap_DrawEntranceIcons(PlayState* play, Color_RGB8 minimapColor) {
    s32 mapIndex = gSaveContext.mapIndex;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b,
                    play->interfaceCtx.minimapAlpha);

    if (((play->sceneNum != SCENE_KAKARIKO_VILLAGE) && (play->sceneNum != SCENE_KOKIRI_FOREST) &&
         (play->sceneNum != SCENE_ZORAS_FOUNTAIN)) ||
        (LINK_AGE_IN_YEARS != YEARS_ADULT)) {
        s16 origX = gMapData->owEntranceIconPosX[sEntranceIconMapIndex];
        s16 origY = gMapData->owEntranceIconPosY[sEntranceIconMapIndex];

        //! @bug UB: sEntranceIconMapIndex can be up to 23 and is accessing owEntranceFlag which is size 20
        if ((origY != 0) && ((gMapData->owEntranceFlag[sEntranceIconMapIndex] == 0xFFFF) ||
                             ((gSaveContext.infTable[26] & gBitFlags[gMapData->owEntranceFlag[mapIndex]]) ||
                              CVarGetInteger(CVAR_ENHANCEMENT("AlwaysShowDungeonMinimapIcon"), 0)))) {
            // The game stores the Y of these icons as a large negative number, only the low 10 bits are the position
            Minimap_DrawIconTex(play, gMapDungeonEntranceIconTex, origX - sMM.mapStartX + 4.0f,
                                (origY & 0x3FF) - sMM.mapStartY + 4.0f);
        }
    }

    // Ice Cavern entrance icon
    if ((play->sceneNum == SCENE_ZORAS_FOUNTAIN) &&
        ((gSaveContext.infTable[26] & gBitFlags[9]) || CVarGetInteger(CVAR_ENHANCEMENT("AlwaysShowDungeonMinimapIcon"), 0))) {
        Minimap_DrawIconTex(play, gMapDungeonEntranceIconTex, 270 - sMM.mapStartX + 4.0f, 154 - sMM.mapStartY + 4.0f);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

// THAI: Gold Skulltulas and Pieces of Heart on the round / big minimap, drawn as little pictures (the quest status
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

// Player (dot in the middle) and the bar for the spot you came in from.
void Minimap_DrawCompassIcons(PlayState* play) {
    Player* player = GET_PLAYER(play);
    Color_RGB8 lastEntranceColor = { 200, 0, 0 };
    Color_RGB8 currentPositionColor = { 200, 255, 0 };

    if (CVarGetInteger(CVAR_COSMETIC("HUD.MinimapEntrance.Changed"), 0)) {
        lastEntranceColor = CVarGetColor24(CVAR_COSMETIC("HUD.MinimapEntrance.Value"), lastEntranceColor);
    }
    if (CVarGetInteger(CVAR_COSMETIC("HUD.MinimapPosition.Changed"), 0)) {
        currentPositionColor = CVarGetColor24(CVAR_COSMETIC("HUD.MinimapPosition.Value"), currentPositionColor);
    }

    if (play->interfaceCtx.minimapAlpha >= 0xAA) {
        f32 tx, ty, ox, oy;
        f32 angle;
        f32 ax, ay;
        f32 bx[4], by[4];
        s32 k;

        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        Minimap_SetFlatMode(play);
        Minimap_SetMatrix(play);

        // The spot you came in from: a short bar across the direction you came in, pinned to the edge when far away
        Minimap_WorldToTexel(sPlayerInitialPosX, sPlayerInitialPosZ, &tx, &ty);
        Minimap_TexelToOffset(tx, ty, &ox, &oy);
        Minimap_ClampOffset(&ox, &oy, MM_RADIUS - 3.5f);
        angle = (sPlayerInitialDirection * (sMM.mirror ? -1 : 1)) / 10.0f;
        ax = cosf(angle);
        ay = sinf(angle); // axis of the bar on screen is (cos, -sin) with y up, so (cos, sin) with y down
        for (k = 0; k < 4; k++) {
            f32 lx = (k == 0 || k == 3) ? -3.5f : 3.5f;
            f32 lz = (k < 2) ? -0.8f : 0.8f;

            bx[k] = ox + lx * ax - lz * ay;
            by[k] = oy + lx * ay + lz * ax;
        }
        Minimap_SetColor(play, lastEntranceColor.r, lastEntranceColor.g, lastEntranceColor.b, 255);
        Minimap_EmitFan(play, bx, by, NULL, NULL, 4);

        Minimap_DrawGoldSkulltulas(play);
        Minimap_DrawHeartPieces(play);

        // the pictures use texture mode, go back to flat colours for the player dot
        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        Minimap_SetFlatMode(play);
        Minimap_SetMatrix(play);

        // Player: a dot with a thin dark outline, in the middle (on the big map: where the player is)
        Minimap_DrawDisc(play, sMMPlayerOx, sMMPlayerOy, sMMBig ? 4.2f : 3.3f, 14, 0, 0, 0, 255);
        Minimap_DrawDisc(play, sMMPlayerOx, sMMPlayerOy, sMMBig ? 3.2f : 2.4f, 14, currentPositionColor.r,
                         currentPositionColor.g, currentPositionColor.b, 255);

        (void)player;
    }

    GameInteractor_ExecuteOnMinimapDrawCompassIcons();
}

static void Minimap_DrawCircle(PlayState* play, s32 isDungeon, Color_RGB8 minimapColor) {
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s32 mapIndex = gSaveContext.mapIndex;
    s32 hasMap = !isDungeon || CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex);
    s32 hasCompass = !isDungeon || CHECK_DUNGEON_ITEM(DUNGEON_COMPASS, mapIndex);
    Player* player = GET_PLAYER(play);

    sMMBig = false;
    sMMPlayerOx = 0.0f;
    sMMPlayerOy = 0.0f;
    sMMScale = CLAMP(CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapSize"), 100), 50, 200) / 100.0f;
    sMM.alpha = CLAMP(interfaceCtx->minimapAlpha, 0, 255);
    sMM.mirror = CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) != 0;
    sMMBigStep = 0;
    Minimap_CalcCenter(&sMM.cx, &sMM.cy);
    if (isDungeon) {
        sMM.mapW = 96;
        sMM.mapH = 85;
        sMM.mapStartX = R_DGN_MINIMAP_X;
        sMM.mapStartY = R_DGN_MINIMAP_Y;
    } else {
        sMM.mapW = gMapData->owMinimapWidth[mapIndex];
        sMM.mapH = gMapData->owMinimapHeight[mapIndex];
        sMM.mapStartX = R_OW_MINIMAP_X;
        sMM.mapStartY = R_OW_MINIMAP_Y;
    }
    if (hasCompass) {
        Minimap_WorldToTexel(player->actor.world.pos.x, player->actor.world.pos.z, &sMM.pTx, &sMM.pTy);
    } else {
        // without the compass the position is not known, so the map just stays still
        sMM.pTx = sMM.mapW / 2.0f;
        sMM.pTy = sMM.mapH / 2.0f;
    }

    // The whole widget can be tapped to open the full map (see TouchActions.cpp / z_kaleido_setup.c)
    TouchActions_MinimapShown();
    TouchActions_SetMinimapRect(sMM.cx - MM_OUTER, sMM.cy - MM_OUTER, MM_OUTER * 2.0f, MM_OUTER * 2.0f);

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Minimap_SetFlatMode(play);
    Minimap_SetMatrix(play);

    // dark disc behind the map
    Minimap_DrawDisc(play, 0.0f, 0.0f, MM_RADIUS, MM_SEGS, 0, 0, 0, MM_ALPHA(140));

    if (hasMap && sMM.mapW > 0 && sMM.mapH > 0) {
        if (isDungeon) {
            Minimap_DrawNeighborRooms(play, minimapColor, interfaceCtx->minimapAlpha);
        }
        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        if (isDungeon) {
            gDPSetCombineLERP(OVERLAY_DISP++, 1, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, 1, 0, PRIMITIVE, 0, TEXEL0,
                              0, PRIMITIVE, 0);
        } else {
            gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        }
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b,
                        interfaceCtx->minimapAlpha);
        gDPLoadTextureBlock_4b(OVERLAY_DISP++, interfaceCtx->mapSegmentName[0], isDungeon ? G_IM_FMT_I : G_IM_FMT_IA,
                               sMM.mapW, sMM.mapH, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                               G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        Minimap_SetMatrix(play);
        {
            MinimapCrop crop = { 0.0f, 0.0f, (f32)sMM.mapW, (f32)sMM.mapH };

            if (isDungeon) {
                crop = Minimap_FrameCrop(interfaceCtx->mapSegmentName[0]);
            }
            Minimap_DrawMapPolygonAt(play, 0.0f, 0.0f, &crop);
        }
    }

    // magic + life arcs
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Minimap_SetFlatMode(play);
    Minimap_SetMatrix(play);
    Minimap_DrawRings(play);

    if (!isDungeon) {
        Minimap_DrawEntranceIcons(play, minimapColor);
    }
    if (hasCompass && interfaceCtx->minimapAlpha >= 0xAA) {
        if (isDungeon) {
            Gfx_SetupDL_39Overlay(play->state.gfxCtx);
            MapMark_Draw(play); // chests and the boss room
        }
    }
    if (hasCompass) {
        Minimap_DrawCompassIcons(play);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

// THAI: big minimap. The whole map, large, in the middle of the screen over a dimmed game (the game is paused, see
// z_play.c). Any tap, B or L closes it.
static void Minimap_DrawBig(PlayState* play, s32 isDungeon, Color_RGB8 minimapColor) {
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s32 mapIndex = gSaveContext.mapIndex;
    s32 hasMap = !isDungeon || CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex);
    s32 hasCompass = !isDungeon || CHECK_DUNGEON_ITEM(DUNGEON_COMPASS, mapIndex);
    Player* player = GET_PLAYER(play);
    f32 hx, hy;
    f32 x[4], y[4], u[4], v[4];
    f32 halfW, halfH, left, right;
    s32 i;
    MinimapRoom rooms[MM_MAX_ROOMS];
    s32 nRooms;
    s32 tapped;

    TouchActions_MinimapBigDrawn();
    TouchMenu_MarkActive(); // taps go to the game (and close the map) instead of moving the stick / camera
    nRooms = (hasMap && isDungeon) ? Minimap_GetStitchedRooms(play, rooms, MM_MAX_ROOMS) : 0;
    tapped = TouchMenu_ConsumeTap(&hx, &hy);
    if (tapped && nRooms > 0) {
        // THAI: the + / - buttons zoom the big map, they do not close it
        s32 btn = Minimap_BigButtonAt(SCREEN_WIDTH / 2.0f + hx * 240.0f, hy * 240.0f);

        if (btn != 0) {
            sMMBigStep = CLAMP(sMMBigStep - btn, 0, MM_BIG_STEPS);
            Audio_PlaySfxGeneral(NA_SE_SY_CURSOR, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,
                                 &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
            tapped = false;
        }
    }
    if (tapped || CHECK_BTN_ANY(play->state.input[0].press.button, BTN_B | BTN_L)) {
        sMMBigStep = 0;
        TouchActions_MinimapBigClose();
        Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_DOWN, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,
                             &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
        return;
    }

    sMMBig = true;
    sMM.alpha = 255;
    sMM.mirror = CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) != 0;
    sMM.cx = SCREEN_WIDTH / 2.0f;
    sMM.cy = SCREEN_HEIGHT / 2.0f - 4.0f;
    if (isDungeon) {
        sMM.mapW = 96;
        sMM.mapH = 85;
        sMM.mapStartX = R_DGN_MINIMAP_X;
        sMM.mapStartY = R_DGN_MINIMAP_Y;
    } else {
        sMM.mapW = gMapData->owMinimapWidth[mapIndex];
        sMM.mapH = gMapData->owMinimapHeight[mapIndex];
        sMM.mapStartX = R_OW_MINIMAP_X;
        sMM.mapStartY = R_OW_MINIMAP_Y;
    }
    if (sMM.mapW <= 0 || sMM.mapH <= 0) {
        sMM.mapW = 96;
        sMM.mapH = 85;
    }
    sMMBigZoom = MIN(MM_BIG_BOX_W / sMM.mapW, MM_BIG_BOX_H / sMM.mapH);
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
    if (hasCompass) {
        f32 tx, ty;

        Minimap_WorldToTexel(player->actor.world.pos.x, player->actor.world.pos.z, &tx, &ty);
        Minimap_TexelToOffset(tx, ty, &sMMPlayerOx, &sMMPlayerOy);
    } else {
        sMMPlayerOx = 0.0f;
        sMMPlayerOy = 0.0f;
    }
    halfW = sMM.mapW * sMMBigZoom / 2.0f;
    halfH = sMM.mapH * sMMBigZoom / 2.0f;
    if (nRooms > 0) {
        halfW = MM_BIG_BOX_W / 2.0f;
        halfH = MM_BIG_BOX_H / 2.0f;
    }

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Minimap_SetFlatMode(play);
    Minimap_SetMatrix(play);

    // THAI: by default the big map has a see-through background (no dimming, no panel, no frame), so the game stays
    // visible behind it. CVar enhancements.TouchMinimapBigTransparent = 0 brings the old dark panel back.
    if (CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapBigTransparent"), 1) == 0) {
        // dim the paused game behind the map
        left = OTRGetDimensionFromLeftEdge(0.0f) - sMM.cx;
        right = OTRGetDimensionFromRightEdge(SCREEN_WIDTH) - sMM.cx;
        x[0] = left;  y[0] = -sMM.cy;
        x[1] = right; y[1] = -sMM.cy;
        x[2] = right; y[2] = SCREEN_HEIGHT - sMM.cy;
        x[3] = left;  y[3] = SCREEN_HEIGHT - sMM.cy;
        Minimap_SetColor(play, 0, 0, 0, 110);
        Minimap_EmitFan(play, x, y, NULL, NULL, 4);

        // dark panel with a thin frame in the minimap colour
        for (i = 0; i < 2; i++) {
            f32 pad = (i == 0) ? 7.0f : 6.0f;

            x[0] = -halfW - pad; y[0] = -halfH - pad;
            x[1] = halfW + pad;  y[1] = -halfH - pad;
            x[2] = halfW + pad;  y[2] = halfH + pad;
            x[3] = -halfW - pad; y[3] = halfH + pad;
            if (i == 0) {
                Minimap_SetColor(play, minimapColor.r, minimapColor.g, minimapColor.b, 200);
            } else {
                Minimap_SetColor(play, 0, 0, 0, 190);
            }
            Minimap_EmitFan(play, x, y, NULL, NULL, 4);
        }
    }

    // the map texture, whole
    if (hasMap) {
        if (isDungeon) {
            Minimap_DrawNeighborRooms(play, minimapColor, 255);
        }
        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        if (isDungeon) {
            gDPSetCombineLERP(OVERLAY_DISP++, 1, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, 1, 0, PRIMITIVE, 0, TEXEL0,
                              0, PRIMITIVE, 0);
        } else {
            gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        }
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b, 255);
        gDPLoadTextureBlock_4b(OVERLAY_DISP++, interfaceCtx->mapSegmentName[0], isDungeon ? G_IM_FMT_I : G_IM_FMT_IA,
                               sMM.mapW, sMM.mapH, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                               G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        Minimap_SetMatrix(play);
        {
            MinimapCrop c = { 0.0f, 0.0f, (f32)sMM.mapW, (f32)sMM.mapH };

            if (isDungeon) {
                c = Minimap_FrameCrop(interfaceCtx->mapSegmentName[0]);
            }
            u[0] = c.x0; v[0] = c.y0;
            u[1] = c.x1; v[1] = c.y0;
            u[2] = c.x1; v[2] = c.y1;
            u[3] = c.x0; v[3] = c.y1;
        }
        for (i = 0; i < 4; i++) {
            Minimap_TexelToOffset(u[i], v[i], &x[i], &y[i]);
        }
        Minimap_EmitFan(play, x, y, u, v, 4);
    }

    if (!isDungeon) {
        Minimap_DrawEntranceIcons(play, minimapColor);
    }
    if (hasCompass && isDungeon && interfaceCtx->minimapAlpha >= 0xAA) {
        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        MapMark_Draw(play); // chests and the boss room
    }
    if (hasCompass) {
        Minimap_DrawCompassIcons(play);
    }

    if (nRooms > 0) {
        Minimap_DrawBigButtons(play);
    }

    CLOSE_DISPS(play->state.gfxCtx);

    sMMBig = false;
    sMMPlayerOx = 0.0f;
    sMMPlayerOy = 0.0f;
}

// THAI: scenes that have no map (boss rooms, towns, shops, houses...) still get the magic / life arcs, so the
// health is always visible. Only the rings are drawn: no map, no icons, and it is not tappable (there is no map
// to open).
static void Minimap_DrawRingOnly(PlayState* play) {
    InterfaceContext* interfaceCtx = &play->interfaceCtx;

    sMMBig = false;
    sMMPlayerOx = 0.0f;
    sMMPlayerOy = 0.0f;
    sMMScale = CLAMP(CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapSize"), 100), 50, 200) / 100.0f;
    sMM.alpha = CLAMP(interfaceCtx->minimapAlpha, 0, 255);
    sMM.mirror = CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) != 0;
    Minimap_CalcCenter(&sMM.cx, &sMM.cy);

    if (sMM.alpha == 0) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Minimap_SetFlatMode(play);
    Minimap_SetMatrix(play);
    Minimap_DrawRings(play);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Minimap_DrawCircleMode(PlayState* play) {
    Color_RGB8 minimapColor = { 0, 255, 255 };
    s32 isDungeon = false;
    s32 isOverworld = false;

    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.Changed"), 0)) {
        minimapColor = CVarGetColor24(CVAR_COSMETIC("HUD.Minimap.Value"), minimapColor);
    }

    // If any of these CVars are enabled, disable toggling the minimap with L, unless gEnableMapToggle is set
    bool enableMapToggle =
        !(CVarGetInteger(CVAR_DEVELOPER_TOOLS("DebugEnabled"), 0) || CVarGetInteger(CVAR_CHEAT("MoonJumpOnL"), 0)) ||
        CVarGetInteger(CVAR_DEVELOPER_TOOLS("EnableMapToggle"), 0);

    if (play->pauseCtx.state >= 4) {
        TouchActions_MinimapBigClose();
        return;
    }

    switch (play->sceneNum) {
        case SCENE_DEKU_TREE:
        case SCENE_DODONGOS_CAVERN:
        case SCENE_JABU_JABU:
        case SCENE_FOREST_TEMPLE:
        case SCENE_FIRE_TEMPLE:
        case SCENE_WATER_TEMPLE:
        case SCENE_SPIRIT_TEMPLE:
        case SCENE_SHADOW_TEMPLE:
        case SCENE_BOTTOM_OF_THE_WELL:
        case SCENE_ICE_CAVERN:
            isDungeon = true;
            break;
        case SCENE_HYRULE_FIELD:
        case SCENE_KAKARIKO_VILLAGE:
        case SCENE_GRAVEYARD:
        case SCENE_ZORAS_RIVER:
        case SCENE_KOKIRI_FOREST:
        case SCENE_SACRED_FOREST_MEADOW:
        case SCENE_LAKE_HYLIA:
        case SCENE_ZORAS_DOMAIN:
        case SCENE_ZORAS_FOUNTAIN:
        case SCENE_GERUDO_VALLEY:
        case SCENE_LOST_WOODS:
        case SCENE_DESERT_COLOSSUS:
        case SCENE_GERUDOS_FORTRESS:
        case SCENE_HAUNTED_WASTELAND:
        case SCENE_HYRULE_CASTLE:
        case SCENE_DEATH_MOUNTAIN_TRAIL:
        case SCENE_DEATH_MOUNTAIN_CRATER:
        case SCENE_GORON_CITY:
        case SCENE_LON_LON_RANCH:
        case SCENE_OUTSIDE_GANONS_CASTLE:
            isOverworld = true;
            break;
        default:
            // THAI: no map in this scene (boss room, town, house...): only the life / magic arcs are drawn
            TouchActions_MinimapBigClose();
            if (!R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != HIDDEN) {
                Minimap_DrawRingOnly(play);
            }
            return;
    }

    // THAI: the big minimap (tap the round minimap) is drawn instead of the small one while it is open
    if (TouchActions_MinimapBigOpen()) {
        Minimap_DrawBig(play, isDungeon, minimapColor);
        return;
    }

    if (!R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != HIDDEN) {
        Minimap_DrawCircle(play, isDungeon, minimapColor);
    }

    // L still hides / shows the minimap. Tapping it on the touch screen now opens the full map instead.
    if (CHECK_BTN_ALL(play->state.input[0].press.button, BTN_L) && !Play_InCsMode(play) && enableMapToggle) {
        if (!R_MINIMAP_DISABLED) {
            Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_UP, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,
                                 &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
        } else {
            Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_DOWN, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale,
                                 &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
        }
        R_MINIMAP_DISABLED ^= 1;
    }
    (void)isOverworld;
}



// THAI: Touch > "Circular Minimap" turns the round minimap on / off. Off brings back the original square minimap.
s32 Minimap_IsCircular(void) {
    return CVarGetInteger(CVAR_ENHANCEMENT("TouchMinimapCircle"), 1) != 0;
}

// ---- the original square minimap (kept as it was, only renamed) ----
// THAI: minimap markers. The player is a round dot (no facing arrow) and the entrance is a short bar across the
// direction you came in, instead of the two compass arrows. Sizes are in tenths of a screen pixel (the marker
// matrix is scaled by 0.1); the colour comes from the primitive colour, so the HUD colour options still work.
static Vtx sMinimapDotVtx[] = {
    VTX(0, 0, 0, 0, 0, 255, 255, 255, 255),     VTX(20, 0, 0, 0, 0, 255, 255, 255, 255),
    VTX(14, 0, 14, 0, 0, 255, 255, 255, 255),   VTX(0, 0, 20, 0, 0, 255, 255, 255, 255),
    VTX(-14, 0, 14, 0, 0, 255, 255, 255, 255),  VTX(-20, 0, 0, 0, 0, 255, 255, 255, 255),
    VTX(-14, 0, -14, 0, 0, 255, 255, 255, 255), VTX(0, 0, -20, 0, 0, 255, 255, 255, 255),
    VTX(14, 0, -14, 0, 0, 255, 255, 255, 255),
};
// THAI: each overworld map has its own N64 x position (OWMinimapPosX), made for the bottom-right corner. When the
// minimap is anchored to the left those differences made some maps sit far right and others run off the left edge.
// With the left anchor, every overworld map (and its icons) is shifted so its left edge lands at the same spot.
#define MINIMAP_LEFT_ALIGN_X 238 // the default R_OW_MINIMAP_X, so an existing PosX keeps roughly the same place
static s16 Minimap_LeftAnchorShiftX(PlayState* play) {
    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ANCHOR_LEFT) {
        return 0;
    }
    if (play->sceneNum < SCENE_HYRULE_FIELD || play->sceneNum > SCENE_OUTSIDE_GANONS_CASTLE) {
        return 0; // dungeon maps already share one position
    }
    return MINIMAP_LEFT_ALIGN_X - R_OW_MINIMAP_X;
}

static Vtx sMinimapBarVtx[] = {
    VTX(-35, 0, -8, 0, 0, 255, 255, 255, 255),
    VTX(35, 0, -8, 0, 0, 255, 255, 255, 255),
    VTX(35, 0, 8, 0, 0, 255, 255, 255, 255),
    VTX(-35, 0, 8, 0, 0, 255, 255, 255, 255),
};
static void Minimap_DrawCompassIconsRect(PlayState* play) {
    s32 pad;
    Player* player = GET_PLAYER(play);
    s16 tempX, tempZ;
    Color_RGB8 lastEntranceColor = { 200, 0, 0 };
    if (CVarGetInteger(CVAR_COSMETIC("HUD.MinimapEntrance.Changed"), 0)) {
        lastEntranceColor = CVarGetColor24(CVAR_COSMETIC("HUD.MinimapEntrance.Value"), lastEntranceColor);
    }
    Color_RGB8 currentPositionColor = { 200, 255, 0 };
    if (CVarGetInteger(CVAR_COSMETIC("HUD.MinimapPosition.Changed"), 0)) {
        currentPositionColor = CVarGetColor24(CVAR_COSMETIC("HUD.MinimapPosition.Value"), currentPositionColor);
    }
    s16 X_Margins_Minimap;
    s16 Y_Margins_Minimap;
    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ORIGINAL_LOCATION) {
            X_Margins_Minimap = Right_MM_Margin;
        };
        Y_Margins_Minimap = Bottom_MM_Margin;
    } else {
        X_Margins_Minimap = 0;
        Y_Margins_Minimap = 0;
    }

    OPEN_DISPS(play->state.gfxCtx);

    if (play->interfaceCtx.minimapAlpha >= 0xAA) {
        Gfx_SetupDL_42Overlay(play->state.gfxCtx);

        // Player current position (yellow arrow)
        gSPMatrix(OVERLAY_DISP++, &gMtxClear, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetCombineLERP(OVERLAY_DISP++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0,
                          PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0);
        gDPSetEnvColor(OVERLAY_DISP++, 0, 0, 0, 255);
        gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);

        s16 mapWidth = 0;
        s16 mapStartPosX = 0;
        if (play->sceneNum >= SCENE_HYRULE_FIELD && play->sceneNum <= SCENE_OUTSIDE_GANONS_CASTLE) { // Overworld
            mapStartPosX = R_OW_MINIMAP_X;
            mapWidth = gMapData->owMinimapWidth[R_MAP_INDEX];
        } else if (play->sceneNum >= SCENE_DEKU_TREE && play->sceneNum <= SCENE_ICE_CAVERN) { // Dungeons
            mapStartPosX = R_DGN_MINIMAP_X;
            mapWidth = 96;
        }

        // The compass offset value is a factor of 10 compared to N64 screen pixels and originates in the center of the
        // screen Compute the additional mirror offset value by normalizing the original offset position and taking it's
        // distance to the center of the map, duplicating that result and casting back to a factor of 10
        s16 mirrorOffset = ((mapWidth / 2) - ((R_COMPASS_OFFSET_X / 10) - (mapStartPosX - SCREEN_WIDTH / 2))) * 2 * 10;

        tempX = player->actor.world.pos.x;
        tempZ = player->actor.world.pos.z;
        tempX /= R_COMPASS_SCALE_X * (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? -1 : 1);
        tempZ /= R_COMPASS_SCALE_Y;

        s16 tempXOffset =
            R_COMPASS_OFFSET_X + (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? mirrorOffset : 0);
        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                    X_Margins_Minimap = Left_MM_Margin;
                };
                Matrix_Translate(
                    OTRGetDimensionFromLeftEdge((tempXOffset + Minimap_LeftAnchorShiftX(play) * 10 + (X_Margins_Minimap * 10) + tempX +
                                                 (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10)) /
                                                10.0f),
                    (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ +
                     ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                    X_Margins_Minimap = Right_MM_Margin;
                };
                Matrix_Translate(
                    OTRGetDimensionFromRightEdge((tempXOffset + (X_Margins_Minimap * 10) + tempX +
                                                  (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10)) /
                                                 10.0f),
                    (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ +
                     ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                Matrix_Translate(
                    (tempXOffset + tempX + (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10) / 10.0f),
                    (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ +
                     ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            }
        } else {
            Matrix_Translate(OTRGetDimensionFromRightEdge((tempXOffset + (X_Margins_Minimap * 10) + tempX) / 10.0f),
                             (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ) / 10.0f, 0.0f, MTXMODE_NEW);
        }
        Matrix_Scale(0.1f, 0.1f, 0.1f, MTXMODE_APPLY);
        Matrix_RotateX(-1.6f, MTXMODE_APPLY);
        tempX = ((0x7FFF - player->actor.shape.rot.y) / 0x400) *
                (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? -1 : 1);
        Matrix_RotateY(tempX / 10.0f, MTXMODE_APPLY);
        gSPMatrix(OVERLAY_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

        gDPSetPrimColor(OVERLAY_DISP++, 0, 0xFF, currentPositionColor.r, currentPositionColor.g, currentPositionColor.b,
                        255);
        // THAI: a dot instead of the arrow
        gSPClearGeometryMode(OVERLAY_DISP++, G_CULL_BOTH);
        gSPVertex(OVERLAY_DISP++, sMinimapDotVtx, 9, 0);
        gSP2Triangles(OVERLAY_DISP++, 0, 1, 2, 0, 0, 2, 3, 0);
        gSP2Triangles(OVERLAY_DISP++, 0, 3, 4, 0, 0, 4, 5, 0);
        gSP2Triangles(OVERLAY_DISP++, 0, 5, 6, 0, 0, 6, 7, 0);
        gSP2Triangles(OVERLAY_DISP++, 0, 7, 8, 0, 0, 8, 1, 0);

        // Player map entry (red arrow)
        tempX = sPlayerInitialPosX;
        tempZ = sPlayerInitialPosZ;
        tempX /= R_COMPASS_SCALE_X * (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? -1 : 1);
        tempZ /= R_COMPASS_SCALE_Y;
        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                    X_Margins_Minimap = Left_MM_Margin;
                };
                Matrix_Translate(
                    OTRGetDimensionFromLeftEdge((tempXOffset + Minimap_LeftAnchorShiftX(play) * 10 + (X_Margins_Minimap * 10) + tempX +
                                                 (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10)) /
                                                10.0f),
                    (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ +
                     ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                    X_Margins_Minimap = Right_MM_Margin;
                };
                Matrix_Translate(
                    OTRGetDimensionFromRightEdge((tempXOffset + (X_Margins_Minimap * 10) + tempX +
                                                  (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10)) /
                                                 10.0f),
                    (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ +
                     ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                Matrix_Translate(
                    (tempXOffset + tempX + (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) * 10) / 10.0f),
                    (R_COMPASS_OFFSET_Y - tempZ + ((CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) * 10) * -1)) /
                        10.0f,
                    0.0f, MTXMODE_NEW);
            }
        } else {
            Matrix_Translate(OTRGetDimensionFromRightEdge((tempXOffset + (X_Margins_Minimap * 10) + tempX) / 10.0f),
                             (R_COMPASS_OFFSET_Y + ((Y_Margins_Minimap * 10) * -1) - tempZ) / 10.0f, 0.0f, MTXMODE_NEW);
        }
        Matrix_Scale(0.1f, 0.1f, 0.1f, MTXMODE_APPLY);
        Matrix_RotateX(VREG(52) / 10.0f, MTXMODE_APPLY);
        Matrix_RotateY((sPlayerInitialDirection * (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? -1 : 1)) /
                           10.0f,
                       MTXMODE_APPLY);
        gSPMatrix(OVERLAY_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

        gDPSetPrimColor(OVERLAY_DISP++, 0, 0xFF, lastEntranceColor.r, lastEntranceColor.g, lastEntranceColor.b, 255);
        // THAI: a short bar across the entrance direction instead of the arrow
        gSPClearGeometryMode(OVERLAY_DISP++, G_CULL_BOTH);
        gSPVertex(OVERLAY_DISP++, sMinimapBarVtx, 4, 0);
        gSP2Triangles(OVERLAY_DISP++, 0, 1, 2, 0, 0, 2, 3, 0);
    }

    CLOSE_DISPS(play->state.gfxCtx);

    if (play->interfaceCtx.minimapAlpha >= 0xAA) {
        GameInteractor_ExecuteOnMinimapDrawCompassIcons();
    }
}

// Android touch: where the minimap sits (or would sit) on screen, so it can be tapped to show it again even
// when it is hidden and therefore not drawn (Minimal UI starts every scene with it hidden).
static void Minimap_UpdateTouchRect(s16 baseX, s16 baseY, s16 w, s16 h, s16 xMargin, s16 yMargin) {
    s32 posType = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0);
    s16 x = OTRGetRectDimensionFromRightEdge(baseX + xMargin);
    s16 y = baseY + yMargin;
    if (posType != ORIGINAL_LOCATION) {
        s32 posX = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
        y = baseY + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) + yMargin;
        if (posType == ANCHOR_LEFT) {
            s16 m = (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) ? Left_MM_Margin : xMargin;
            x = OTRGetDimensionFromLeftEdge(baseX + posX + m);
        } else if (posType == ANCHOR_RIGHT) {
            s16 m = (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) ? Right_MM_Margin : xMargin;
            x = OTRGetDimensionFromRightEdge(baseX + posX + m);
        } else if (posType == ANCHOR_NONE) {
            x = posX;
        }
    }
    TouchActions_SetMinimapRect(x, y, w, h);
}

// THAI: 1 = dungeon map, 0 = overworld map, -1 = this scene has no minimap (same scene lists as the minimaps).
static s32 Minimap_BigMapKind(PlayState* play) {
    switch (play->sceneNum) {
        case SCENE_DEKU_TREE:
        case SCENE_DODONGOS_CAVERN:
        case SCENE_JABU_JABU:
        case SCENE_FOREST_TEMPLE:
        case SCENE_FIRE_TEMPLE:
        case SCENE_WATER_TEMPLE:
        case SCENE_SPIRIT_TEMPLE:
        case SCENE_SHADOW_TEMPLE:
        case SCENE_BOTTOM_OF_THE_WELL:
        case SCENE_ICE_CAVERN:
            return 1;
        case SCENE_HYRULE_FIELD:
        case SCENE_KAKARIKO_VILLAGE:
        case SCENE_GRAVEYARD:
        case SCENE_ZORAS_RIVER:
        case SCENE_KOKIRI_FOREST:
        case SCENE_SACRED_FOREST_MEADOW:
        case SCENE_LAKE_HYLIA:
        case SCENE_ZORAS_DOMAIN:
        case SCENE_ZORAS_FOUNTAIN:
        case SCENE_GERUDO_VALLEY:
        case SCENE_LOST_WOODS:
        case SCENE_DESERT_COLOSSUS:
        case SCENE_GERUDOS_FORTRESS:
        case SCENE_HAUNTED_WASTELAND:
        case SCENE_HYRULE_CASTLE:
        case SCENE_DEATH_MOUNTAIN_TRAIL:
        case SCENE_DEATH_MOUNTAIN_CRATER:
        case SCENE_GORON_CITY:
        case SCENE_LON_LON_RANCH:
        case SCENE_OUTSIDE_GANONS_CASTLE:
            return 0;
        default:
            return -1;
    }
}

static void Minimap_DrawRect(PlayState* play) {
    s32 pad[2];
    const int touchMapPressed = TouchHud_MapPressed();
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s32 mapIndex = gSaveContext.mapIndex;
    Color_RGB8 minimapColor = { 0, 255, 255 };
    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.Changed"), 0)) {
        minimapColor = CVarGetColor24(CVAR_COSMETIC("HUD.Minimap.Value"), minimapColor);
    }

    // THAI: the big minimap (tap the square minimap) is drawn in the middle of the screen instead of the small one
    // while it is open, the same as with the round minimap.
    if (play->pauseCtx.state >= 4) {
        TouchActions_MinimapBigClose();
    } else if (TouchActions_MinimapBigOpen()) {
        s32 kind = Minimap_BigMapKind(play);

        if (kind >= 0) {
            Minimap_DrawBig(play, kind == 1, minimapColor);
            return;
        }
        TouchActions_MinimapBigClose();
    }

    OPEN_DISPS(play->state.gfxCtx);

    // If any of these CVars are enabled, disable toggling the minimap with L, unless gEnableMapToggle is set
    bool enableMapToggle =
        !(CVarGetInteger(CVAR_DEVELOPER_TOOLS("DebugEnabled"), 0) || CVarGetInteger(CVAR_CHEAT("MoonJumpOnL"), 0)) ||
        CVarGetInteger(CVAR_DEVELOPER_TOOLS("EnableMapToggle"), 0);

    if (play->pauseCtx.state < 4) {
        // Minimap margins
        s16 X_Margins_Minimap;
        s16 Y_Margins_Minimap;
        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ORIGINAL_LOCATION) {
                X_Margins_Minimap = Right_MM_Margin;
            };
            Y_Margins_Minimap = Bottom_MM_Margin;
        } else {
            X_Margins_Minimap = 0;
            Y_Margins_Minimap = 0;
        }

        switch (play->sceneNum) {
            case SCENE_DEKU_TREE:
            case SCENE_DODONGOS_CAVERN:
            case SCENE_JABU_JABU:
            case SCENE_FOREST_TEMPLE:
            case SCENE_FIRE_TEMPLE:
            case SCENE_WATER_TEMPLE:
            case SCENE_SPIRIT_TEMPLE:
            case SCENE_SHADOW_TEMPLE:
            case SCENE_BOTTOM_OF_THE_WELL:
            case SCENE_ICE_CAVERN:
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != HIDDEN &&
                    CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex)) {
                    TouchActions_MinimapShown();
                }
                if (!R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != HIDDEN) {
                    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
                    gDPSetCombineLERP(OVERLAY_DISP++, 1, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, 1, 0, PRIMITIVE, 0,
                                      TEXEL0, 0, PRIMITIVE, 0);

                    if (CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex)) {
                        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b,
                                        interfaceCtx->minimapAlpha);

                        u8 mirrorMode =
                            CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? G_TX_MIRROR : G_TX_NOMIRROR;
                        gDPLoadTextureBlock_4b(OVERLAY_DISP++, interfaceCtx->mapSegmentName[0], G_IM_FMT_I, 96, 85, 0,
                                               mirrorMode | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK,
                                               G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);

                        s16 dgnMiniMapX = OTRGetRectDimensionFromRightEdge(R_DGN_MINIMAP_X + X_Margins_Minimap);
                        s16 dgnMiniMapY = R_DGN_MINIMAP_Y + Y_Margins_Minimap;
                        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
                            dgnMiniMapY = R_DGN_MINIMAP_Y + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) +
                                          Y_Margins_Minimap;
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                    X_Margins_Minimap = Left_MM_Margin;
                                };
                                dgnMiniMapX = OTRGetDimensionFromLeftEdge(
                                    R_DGN_MINIMAP_X + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) +
                                    X_Margins_Minimap);
                            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                    X_Margins_Minimap = Right_MM_Margin;
                                };
                                dgnMiniMapX = OTRGetDimensionFromRightEdge(
                                    R_DGN_MINIMAP_X + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) +
                                    X_Margins_Minimap);
                            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                                dgnMiniMapX = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
                            }
                        }

                        TouchActions_SetMinimapRect(dgnMiniMapX, dgnMiniMapY, 96, 85);

                        s32 sValue = 0;
                        if (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0)) {
                            // Flip the minimap on the x-axis (s-axis) by setting s to the textures mirror boundary
                            sValue = 96 << 5;
                        }

                        gSPWideTextureRectangle(OVERLAY_DISP++, dgnMiniMapX << 2, dgnMiniMapY << 2,
                                                (dgnMiniMapX + 96) << 2, (dgnMiniMapY + 85) << 2, G_TX_RENDERTILE,
                                                sValue, 0, 1 << 10, 1 << 10);
                    }

                    if (CHECK_DUNGEON_ITEM(DUNGEON_COMPASS, mapIndex)) {
                        Minimap_DrawCompassIconsRect(play); // Draw icons for the player spawn and current position
                        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
                        MapMark_Draw(play);
                    }
                }

                if (R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != HIDDEN &&
                    CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex)) {
                    Minimap_UpdateTouchRect(R_DGN_MINIMAP_X, R_DGN_MINIMAP_Y, 96, 85, X_Margins_Minimap,
                                            Y_Margins_Minimap);
                }

                if ((touchMapPressed || (enableMapToggle && CHECK_BTN_ALL(play->state.input[0].press.button, BTN_L))) && !Play_InCsMode(play)) {
                    osSyncPrintf("Game_play_demo_mode_check=%d\n", Play_InCsMode(play));
                    // clang-format off
                    if (!R_MINIMAP_DISABLED) { Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_UP, &gSfxDefaultPos, 4,
                                                                      &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb); }
                    else { Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_DOWN, &gSfxDefaultPos, 4,
                                                  &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb); }
                    // clang-format on
                    R_MINIMAP_DISABLED ^= 1;
                }

                break;
            case SCENE_HYRULE_FIELD:
            case SCENE_KAKARIKO_VILLAGE:
            case SCENE_GRAVEYARD:
            case SCENE_ZORAS_RIVER:
            case SCENE_KOKIRI_FOREST:
            case SCENE_SACRED_FOREST_MEADOW:
            case SCENE_LAKE_HYLIA:
            case SCENE_ZORAS_DOMAIN:
            case SCENE_ZORAS_FOUNTAIN:
            case SCENE_GERUDO_VALLEY:
            case SCENE_LOST_WOODS:
            case SCENE_DESERT_COLOSSUS:
            case SCENE_GERUDOS_FORTRESS:
            case SCENE_HAUNTED_WASTELAND:
            case SCENE_HYRULE_CASTLE:
            case SCENE_DEATH_MOUNTAIN_TRAIL:
            case SCENE_DEATH_MOUNTAIN_CRATER:
            case SCENE_GORON_CITY:
            case SCENE_LON_LON_RANCH:
            case SCENE_OUTSIDE_GANONS_CASTLE:
                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != 4) { // Not Hidden
                    TouchActions_MinimapShown();
                }
                if (!R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != 4) { // Not Hidden
                    Gfx_SetupDL_39Overlay(play->state.gfxCtx);

                    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
                    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b,
                                    interfaceCtx->minimapAlpha);

                    u8 mirrorMode = CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? G_TX_MIRROR : G_TX_NOMIRROR;
                    gDPLoadTextureBlock_4b(OVERLAY_DISP++, interfaceCtx->mapSegmentName[0], G_IM_FMT_IA,
                                           gMapData->owMinimapWidth[mapIndex], gMapData->owMinimapHeight[mapIndex], 0,
                                           mirrorMode | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK,
                                           G_TX_NOLOD, G_TX_NOLOD);

                    s16 oWMiniMapX = OTRGetRectDimensionFromRightEdge(R_OW_MINIMAP_X + X_Margins_Minimap);
                    s16 oWMiniMapY = R_OW_MINIMAP_Y + Y_Margins_Minimap;
                    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
                        oWMiniMapY =
                            R_OW_MINIMAP_Y + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) + Y_Margins_Minimap;
                        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                X_Margins_Minimap = Left_MM_Margin;
                            };
                            oWMiniMapX = OTRGetDimensionFromLeftEdge(
                                R_OW_MINIMAP_X + Minimap_LeftAnchorShiftX(play) + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) +
                                X_Margins_Minimap);
                        } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                X_Margins_Minimap = Right_MM_Margin;
                            };
                            oWMiniMapX = OTRGetDimensionFromRightEdge(
                                R_OW_MINIMAP_X + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0) +
                                X_Margins_Minimap);
                        } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                            oWMiniMapX = CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
                        }
                    }

                    TouchActions_SetMinimapRect(oWMiniMapX, oWMiniMapY, gMapData->owMinimapWidth[mapIndex],
                                                gMapData->owMinimapHeight[mapIndex]);

                    s32 sValue = 0;
                    if (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0)) {
                        // Flip the minimap on the x-axis (s-axis) by setting s to the textures mirror boundary
                        sValue = gMapData->owMinimapWidth[mapIndex] << 5;
                    }

                    gSPWideTextureRectangle(OVERLAY_DISP++, oWMiniMapX << 2, oWMiniMapY << 2,
                                            (oWMiniMapX + gMapData->owMinimapWidth[mapIndex]) << 2,
                                            (oWMiniMapY + gMapData->owMinimapHeight[mapIndex]) << 2, G_TX_RENDERTILE,
                                            sValue, 0, 1 << 10, 1 << 10);

                    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, minimapColor.r, minimapColor.g, minimapColor.b,
                                    interfaceCtx->minimapAlpha);

                    s16 iconSize = 8;

                    if (((play->sceneNum != SCENE_KAKARIKO_VILLAGE) && (play->sceneNum != SCENE_KOKIRI_FOREST) &&
                         (play->sceneNum != SCENE_ZORAS_FOUNTAIN)) ||
                        (LINK_AGE_IN_YEARS != YEARS_ADULT)) {
                        s16 origX = gMapData->owEntranceIconPosX[sEntranceIconMapIndex];

                        // Compute the distance of the center of the original texture location to the center of the map
                        // Then duplicate that and right-align the texture (extra 2 pixels are due to the texture being
                        // a 6px left-aligned in a 8px tex)
                        s16 distFromCenter =
                            (R_OW_MINIMAP_X + (gMapData->owMinimapWidth[mapIndex] / 2)) - (origX + (iconSize / 2));
                        s16 mirrorOffset = distFromCenter * 2 + (iconSize / 2) - 2;
                        s16 newX = origX + (CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? mirrorOffset : 0);

                        // The game authentically uses larger negative values for the entrance icon Y pos value.
                        // Normally only the first 12 bits would be read when the final value is passed into
                        // `gSPTextureRectangle`, but our cosmetic hud placements requires using
                        // `gSPWideTextureRectangle` which reads the first 24 bits instead. This caused the icon to be
                        // placed off screen. To address this, we take only the first 10 bits (which are later
                        // left-shifted by 2 to get our final 12 bits) to fix the entrance icon position when used with
                        // `gSPWideTextureRectangle`
                        s16 newY = gMapData->owEntranceIconPosY[sEntranceIconMapIndex] & 0x3FF;

                        s16 entranceX = OTRGetRectDimensionFromRightEdge(newX + X_Margins_Minimap);
                        s16 entranceY = newY + Y_Margins_Minimap;
                        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
                            entranceY = newY + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0) + Y_Margins_Minimap;
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                    X_Margins_Minimap = Left_MM_Margin;
                                };
                                entranceX = OTRGetRectDimensionFromLeftEdge(
                                    newX + Minimap_LeftAnchorShiftX(play) + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0));
                            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                                if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                    X_Margins_Minimap = Right_MM_Margin;
                                };
                                entranceX = OTRGetRectDimensionFromRightEdge(
                                    newX + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0));
                            } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                                entranceX =
                                    newX + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
                            }
                        }

                        // For icons that normally would be placed in 0,0 leave them there based on the left edge
                        // dimension or hide them entirely if the fix is applied
                        if (gMapData->owEntranceIconPosY[sEntranceIconMapIndex] == 0) {
                            entranceY = 0;
                            entranceX = CVarGetInteger(CVAR_ENHANCEMENT("FixDungeonMinimapIcon"), 0)
                                            ? -9999
                                            : OTRGetRectDimensionFromLeftEdge(0);
                        }

                        //! @bug UB: sEntranceIconMapIndex can be up to 23 and is accessing owEntranceFlag which is size
                        //! 20
                        if ((gMapData->owEntranceFlag[sEntranceIconMapIndex] == 0xFFFF) ||
                            ((gMapData->owEntranceFlag[sEntranceIconMapIndex] != 0xFFFF) &&
                             ((gSaveContext.infTable[26] & gBitFlags[gMapData->owEntranceFlag[mapIndex]]) ||
                              CVarGetInteger(CVAR_ENHANCEMENT("AlwaysShowDungeonMinimapIcon"), 0)))) {
                            gDPLoadTextureBlock(OVERLAY_DISP++, gMapDungeonEntranceIconTex, G_IM_FMT_RGBA, G_IM_SIZ_16b,
                                                iconSize, iconSize, 0, G_TX_NOMIRROR | G_TX_WRAP,
                                                G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                                                G_TX_NOLOD);
                            gSPWideTextureRectangle(OVERLAY_DISP++, entranceX << 2, entranceY << 2,
                                                    (entranceX + iconSize) << 2, (entranceY + iconSize) << 2,
                                                    G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
                        }
                    }

                    s16 origX = CVarGetInteger(CVAR_ENHANCEMENT("MirroredWorld"), 0) ? 256 : 270;
                    s16 entranceX = OTRGetRectDimensionFromRightEdge(origX + X_Margins_Minimap);
                    s16 entranceY = 154 + Y_Margins_Minimap;
                    if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != ORIGINAL_LOCATION) {
                        entranceY = 154 + Y_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosY"), 0);
                        if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_LEFT) {
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                X_Margins_Minimap = Left_MM_Margin;
                            };
                            entranceX = OTRGetRectDimensionFromLeftEdge(
                                origX + Minimap_LeftAnchorShiftX(play) + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0));
                        } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_RIGHT) {
                            if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.UseMargins"), 0) != 0) {
                                X_Margins_Minimap = Right_MM_Margin;
                            };
                            entranceX = OTRGetRectDimensionFromRightEdge(
                                origX + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0));
                        } else if (CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) == ANCHOR_NONE) {
                            entranceX =
                                origX + X_Margins_Minimap + CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosX"), 0);
                        }
                    }

                    // Ice Cavern entrance icon
                    if ((play->sceneNum == SCENE_ZORAS_FOUNTAIN) &&
                        ((gSaveContext.infTable[26] & gBitFlags[9]) ||
                         CVarGetInteger(CVAR_ENHANCEMENT("AlwaysShowDungeonMinimapIcon"), 0))) {
                        gDPLoadTextureBlock(OVERLAY_DISP++, gMapDungeonEntranceIconTex, G_IM_FMT_RGBA, G_IM_SIZ_16b,
                                            iconSize, iconSize, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP,
                                            G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                        gSPWideTextureRectangle(OVERLAY_DISP++, entranceX << 2, entranceY << 2,
                                                (entranceX + iconSize) << 2, (entranceY + iconSize) << 2,
                                                G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
                    }

                    Minimap_DrawCompassIconsRect(play); // Draw icons for the player spawn and current position
                }

                if (R_MINIMAP_DISABLED && CVarGetInteger(CVAR_COSMETIC("HUD.Minimap.PosType"), 0) != 4) {
                    Minimap_UpdateTouchRect(R_OW_MINIMAP_X, R_OW_MINIMAP_Y, gMapData->owMinimapWidth[mapIndex],
                                            gMapData->owMinimapHeight[mapIndex], X_Margins_Minimap, Y_Margins_Minimap);
                }

                if ((touchMapPressed || (enableMapToggle && CHECK_BTN_ALL(play->state.input[0].press.button, BTN_L))) && !Play_InCsMode(play)) {
                    // clang-format off
                    if (!R_MINIMAP_DISABLED) { Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_UP, &gSfxDefaultPos, 4,
                                                                      &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb); }
                    else { Audio_PlaySfxGeneral(NA_SE_SY_CAMERA_ZOOM_DOWN, &gSfxDefaultPos, 4,
                                                  &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb); }
                    // clang-format on
                    R_MINIMAP_DISABLED ^= 1;
                }

                break;
        }
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

void Minimap_Draw(PlayState* play) {
    if (Minimap_IsCircular()) {
        Minimap_DrawCircleMode(play);
    } else {
        Minimap_DrawRect(play);
    }
}

s16 Map_GetFloorTextIndexOffset(s32 mapIndex, s32 floor) {
    return gMapData->floorTexIndexOffset[mapIndex][floor];
}

void Map_Update(PlayState* play) {
    static s16 sLastRoomNum = 99;
    Player* player = GET_PLAYER(play);
    s32 mapIndex = gSaveContext.mapIndex;
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s16 floor;
    s16 i;

    Top_MM_Margin = CVarGetInteger(CVAR_COSMETIC("HUD.Margin.T"), 0);
    Left_MM_Margin = CVarGetInteger(CVAR_COSMETIC("HUD.Margin.L"), 0);
    Right_MM_Margin = CVarGetInteger(CVAR_COSMETIC("HUD.Margin.R"), 0);
    Bottom_MM_Margin = CVarGetInteger(CVAR_COSMETIC("HUD.Margin.B"), 0);

    if ((play->pauseCtx.state == 0) && (play->pauseCtx.debugState == 0)) {
        switch (play->sceneNum) {
            case SCENE_DEKU_TREE:
            case SCENE_DODONGOS_CAVERN:
            case SCENE_JABU_JABU:
            case SCENE_FOREST_TEMPLE:
            case SCENE_FIRE_TEMPLE:
            case SCENE_WATER_TEMPLE:
            case SCENE_SPIRIT_TEMPLE:
            case SCENE_SHADOW_TEMPLE:
            case SCENE_BOTTOM_OF_THE_WELL:
            case SCENE_ICE_CAVERN:
                interfaceCtx->mapPalette[30] = 0;
                if (CHECK_DUNGEON_ITEM(DUNGEON_MAP, mapIndex)) {
                    interfaceCtx->mapPalette[31] = 1;
                } else {
                    interfaceCtx->mapPalette[31] = 0;
                }

                for (floor = 0; floor < 8; floor++) {
                    if (player->actor.world.pos.y > gMapData->floorCoordY[mapIndex][floor]) {
                        break;
                    }
                }

                gSaveContext.sceneFlags[mapIndex].floors |= gBitFlags[floor];
                VREG(30) = floor;
                if (R_MAP_TEX_INDEX != (R_MAP_TEX_INDEX_BASE + Map_GetFloorTextIndexOffset(mapIndex, floor))) {
                    R_MAP_TEX_INDEX = R_MAP_TEX_INDEX_BASE + Map_GetFloorTextIndexOffset(mapIndex, floor);
                }

                if (interfaceCtx->mapRoomNum != sLastRoomNum) {
                    // "Current floor = %d Current room = %x Number of rooms = %d"
                    osSyncPrintf("現在階＝%d  現在部屋＝%x  部屋数＝%d\n", floor, interfaceCtx->mapRoomNum,
                                 gMapData->switchEntryCount[mapIndex]);
                    sLastRoomNum = interfaceCtx->mapRoomNum;
                }

                for (i = 0; i < gMapData->switchEntryCount[mapIndex]; i++) {
                    if ((interfaceCtx->mapRoomNum == gMapData->switchFromRoom[mapIndex][i]) &&
                        (floor == gMapData->switchFromFloor[mapIndex][i])) {
                        interfaceCtx->mapRoomNum = gMapData->switchToRoom[mapIndex][i];
                        osSyncPrintf(VT_FGCOL(YELLOW));
                        // "Layer switching = %x"
                        osSyncPrintf("階層切替＝%x\n", interfaceCtx->mapRoomNum);
                        osSyncPrintf(VT_RST);
                        Map_InitData(play, interfaceCtx->mapRoomNum);
                        gSaveContext.sunsSongState = SUNSSONG_INACTIVE;
                        Map_SavePlayerInitialInfo(play);
                    }
                }

                VREG(10) = interfaceCtx->mapRoomNum;
                break;
            case SCENE_DEKU_TREE_BOSS:
            case SCENE_DODONGOS_CAVERN_BOSS:
            case SCENE_JABU_JABU_BOSS:
            case SCENE_FOREST_TEMPLE_BOSS:
            case SCENE_FIRE_TEMPLE_BOSS:
            case SCENE_WATER_TEMPLE_BOSS:
            case SCENE_SPIRIT_TEMPLE_BOSS:
            case SCENE_SHADOW_TEMPLE_BOSS:
                VREG(30) = gMapData->bossFloor[play->sceneNum - SCENE_DEKU_TREE_BOSS];
                R_MAP_TEX_INDEX = R_MAP_TEX_INDEX_BASE +
                                  gMapData->floorTexIndexOffset[play->sceneNum - SCENE_DEKU_TREE_BOSS][VREG(30)];
                break;
        }
    }
}
