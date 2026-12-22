#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"

// Talon's Cucco minigame (find the 3 super Cuccos in the Lon Lon Ranch house within 30 seconds).

#define CVAR_TALON_CUCCO_CUSTOMIZE_NAME CVAR_ENHANCEMENT("CustomizeTalonCuccoGame")
#define CVAR_TALON_CUCCO_CUSTOMIZE_VALUE CVarGetInteger(CVAR_TALON_CUCCO_CUSTOMIZE_NAME, 0)

static constexpr int32_t TALON_CUCCO_TIME_DEFAULT = 30;
#define CVAR_TALON_CUCCO_TIME_NAME CVAR_ENHANCEMENT("TalonCuccoGameTime")
#define CVAR_TALON_CUCCO_TIME_VALUE CVarGetInteger(CVAR_TALON_CUCCO_TIME_NAME, TALON_CUCCO_TIME_DEFAULT)

static constexpr int32_t TALON_CUCCO_COUNT_DEFAULT = 3;
#define CVAR_TALON_CUCCO_COUNT_NAME CVAR_ENHANCEMENT("TalonCuccoGameCount")
#define CVAR_TALON_CUCCO_COUNT_VALUE CVarGetInteger(CVAR_TALON_CUCCO_COUNT_NAME, TALON_CUCCO_COUNT_DEFAULT)

static void RegisterTalonCuccoGameTime() {
    COND_VB_SHOULD(VB_SET_TALON_CUCCO_GAME_TIME,
                   CVAR_TALON_CUCCO_CUSTOMIZE_VALUE && (CVAR_TALON_CUCCO_TIME_VALUE != TALON_CUCCO_TIME_DEFAULT), {
                       va_arg(args, void*); // EnTa*
                       int32_t* time = va_arg(args, int32_t*);
                       *time = CVAR_TALON_CUCCO_TIME_VALUE;
                   });
}

static void RegisterTalonCuccoGameCount() {
    COND_VB_SHOULD(VB_SET_TALON_CUCCO_GAME_COUNT,
                   CVAR_TALON_CUCCO_CUSTOMIZE_VALUE && (CVAR_TALON_CUCCO_COUNT_VALUE != TALON_CUCCO_COUNT_DEFAULT), {
                       va_arg(args, void*); // EnTa*
                       int32_t* count = va_arg(args, int32_t*);
                       *count = CVAR_TALON_CUCCO_COUNT_VALUE;
                   });
}

static RegisterShipInitFunc initFunc_Time(RegisterTalonCuccoGameTime,
                                          { CVAR_TALON_CUCCO_CUSTOMIZE_NAME, CVAR_TALON_CUCCO_TIME_NAME });
static RegisterShipInitFunc initFunc_Count(RegisterTalonCuccoGameCount,
                                           { CVAR_TALON_CUCCO_CUSTOMIZE_NAME, CVAR_TALON_CUCCO_COUNT_NAME });
