#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"

extern "C" {
#include "z64.h"
#include "macros.h"
}

#define CVAR_ENEMY_HEALTH_MULT_NAME CVAR_ENHANCEMENT("EnemyHealthMult")
#define CVAR_BOSS_HEALTH_MULT_NAME CVAR_ENHANCEMENT("BossHealthMult")
#define CVAR_ENEMY_HEALTH_MULT_VALUE CVarGetInteger(CVAR_ENEMY_HEALTH_MULT_NAME, 1)
#define CVAR_BOSS_HEALTH_MULT_VALUE CVarGetInteger(CVAR_BOSS_HEALTH_MULT_NAME, 1)

// Actor health is stored in a u8, so it can never go above 255.
static void ScaleActorHealth(Actor* actor, int32_t multiplier) {
    if (multiplier <= 1 || actor->colChkInfo.health == 0) {
        return;
    }
    int32_t scaled = static_cast<int32_t>(actor->colChkInfo.health) * multiplier;
    actor->colChkInfo.health = static_cast<uint8_t>(scaled > 255 ? 255 : scaled);
}

// Runs right after an actor's own Init, so the health it just set is the one that gets scaled.
static void OnActorInitScaleHealth(void* refActor) {
    Actor* actor = static_cast<Actor*>(refActor);

    if (actor->category == ACTORCAT_BOSS) {
        ScaleActorHealth(actor, CVAR_BOSS_HEALTH_MULT_VALUE);
    } else if (actor->category == ACTORCAT_ENEMY) {
        // Not real enemies
        if (actor->id == ACTOR_EN_FIRE_ROCK || actor->id == ACTOR_EN_ENCOUNT2) {
            return;
        }
        ScaleActorHealth(actor, CVAR_ENEMY_HEALTH_MULT_VALUE);
    }
}

static void RegisterEnemyHealthMultiplier() {
    COND_HOOK(OnActorInit, CVAR_ENEMY_HEALTH_MULT_VALUE > 1 || CVAR_BOSS_HEALTH_MULT_VALUE > 1,
              OnActorInitScaleHealth);
}

static RegisterShipInitFunc initFunc(RegisterEnemyHealthMultiplier,
                                     { CVAR_ENEMY_HEALTH_MULT_NAME, CVAR_BOSS_HEALTH_MULT_NAME });
