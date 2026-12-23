// Android touch extras: a dedicated Roll button (separate from A) and a Sprint button with stamina.
#include <libultraship/bridge.h>
#include <ship/Context.h>
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/OTRGlobals.h"
#include "soh/ShipInit.hpp"
#include "soh/Enhancements/BunnyHood.h"
#include "soh/Enhancements/enhancementTypes.h"
#include <SDL.h>
#include <atomic>
#include <mutex>
#include <cmath>
#ifdef __ANDROID__
#include <jni.h>
#endif

extern "C" {
#include "functions.h"
#include "variables.h"
#include "macros.h"
#include "sfx.h"
extern PlayState* gPlayState;

float OTRGetDimensionFromLeftEdge(float v);
float OTRGetDimensionFromRightEdge(float v);
bool TouchMenu_ConsumeTap(float* hx, float* hy);

void Player_Action_80842180(Player* player, PlayState* play); // untargeted walking/running
void Player_Action_Roll(Player* player, PlayState* play);
void Player_PlayVoiceSfx(Player* player, u16 sfxId);
bool AudioOcarina_IsInputEnabled(void);

// Item helpers from z_player.c
void Player_UseItem(PlayState* play, Player* player, s32 item);
s32 Player_GetItemOnButton(PlayState* play, s32 index);
s32 Player_ItemIsInUse(Player* player, s32 item);
void Player_TouchHoldItem(PlayState* play, Player* player, s32 item);
s32 Player_TouchHoldBomb(PlayState* play, Player* player);
s32 Player_TouchHoldingBomb(void);
void Player_TouchClearBomb(void);
u32 Attention_ActorIsInRange(Actor* actor, f32 arg1);
}

#define CVAR_SEPARATE_ROLL CVAR_ENHANCEMENT("SeparateRollButton")
#define CVAR_TOUCH_SPRINT CVAR_ENHANCEMENT("TouchSprint")
#define CVAR_TOUCH_ITEM_SELECT CVAR_ENHANCEMENT("TouchItemSelect")
#define CVAR_TOUCH_TAP_LOCKON CVAR_ENHANCEMENT("TouchTapLockOn")
#define CVAR_TOUCH_TAP_LOCKON_RADIUS CVAR_ENHANCEMENT("TouchTapLockOnRadius")
#define CVAR_TOUCH_TAP_LOCKON_HAPTIC CVAR_ENHANCEMENT("TouchTapLockOnHaptic")
#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")
#define CVAR_TOUCH_TAP_INTERACT CVAR_ENHANCEMENT("TouchTapInteract")
#define CVAR_TOUCH_SWIPE_SWITCH CVAR_ENHANCEMENT("TouchSwipeSwitch")
// When ON, Z with no target swings the camera behind the player like vanilla. Default OFF: it does not,
// and a double-tap on the right side of the screen does that instead.
#define CVAR_Z_RECENTERS_CAMERA CVAR_ENHANCEMENT("TouchZRecentersCamera")

// The Java UI calls into this file while the app is starting, before the game (Ship::Context) exists.
// Reading a CVar then would crash, so every check goes through this first.
static bool ContextReady() {
    return Ship::Context::GetRawInstance() != nullptr;
}

static bool ChangesAllowed() {
    return ContextReady() && !CVarGetInteger(CVAR_SETTING("DisableChanges"), 0);
}

static bool SeparateRollEnabled() {
    return ChangesAllowed() && CVarGetInteger(CVAR_SEPARATE_ROLL, 0);
}

static bool SprintEnabled() {
    return ChangesAllowed() && CVarGetInteger(CVAR_TOUCH_SPRINT, 0);
}

static bool TouchRecenterEnabled() {
    return ChangesAllowed() && !CVarGetInteger(CVAR_Z_RECENTERS_CAMERA, 0);
}

// Boss Rush runs in file 0xFE, which GameInteractor::IsSaveLoaded() does not count as a loaded save, so the item box
// would never turn on there. Treat a running Boss Rush file as loaded too.
static bool SaveLoadedForTouch() {
    if (GameInteractor::IsSaveLoaded()) {
        return true;
    }
    return gPlayState != nullptr && gSaveContext.gameMode == GAMEMODE_NORMAL && gSaveContext.fileNum == 0xFE;
}

// THAI: item box. One big item icon: tap its left / right side to switch item, tap the middle to open the item list
// page (the game pauses). It uses the single item slot HUD, and turns "Tap Item Icons, A Uses Item" on by itself.
static bool ItemBoxEnabled() {
    return ChangesAllowed() && CVarGetInteger(CVAR_ENHANCEMENT("TouchItemBox"), 0);
}

static bool ItemSelectEnabled() {
    return ChangesAllowed() && (CVarGetInteger(CVAR_TOUCH_ITEM_SELECT, 0) || ItemBoxEnabled());
}

// Separate "Use Item" button: the selected item is used by that on-screen button and A always stays A.
#define CVAR_TOUCH_USE_ITEM_BUTTON CVAR_ENHANCEMENT("TouchUseItemButton")
static std::atomic<bool> sUseItemHeld{ false };
// THAI: long press on the item box while an item is selected = use that item (works without the Use Item button)
static std::atomic<bool> sBoxUseHeld{ false };

// Toggle mode: tapping the Use button switches A between "uses the selected item only" and "normal A" (open, talk, roll...).
#define CVAR_TOUCH_USE_ITEM_TOGGLE CVAR_ENHANCEMENT("TouchUseItemToggle")
static std::atomic<bool> sUseItemToggleOn{ false };

static bool UseItemButtonEnabled();
static bool UseItemToggleEnabled() {
    return UseItemButtonEnabled() && CVarGetInteger(CVAR_TOUCH_USE_ITEM_TOGGLE, 0);
}

static bool UseItemButtonEnabled() {
    return ItemSelectEnabled() && CVarGetInteger(CVAR_TOUCH_USE_ITEM_BUTTON, 0);
}

static bool TapLockOnEnabled() {
    return ChangesAllowed() && CVarGetInteger(CVAR_TOUCH_TAP_LOCKON, 0);
}

// ---------------------------------------------------------------------------------------------
// Tap an item icon to select it, then A uses it (hold to aim, release to fire for ranged items).
// -1 = nothing selected (A behaves normally). 0-2 = C-left / C-down / C-right,
// 3-6 = D-pad up / down / left / right (needs the "D-pad equips" enhancement), 7 = B (the sword).
// ---------------------------------------------------------------------------------------------
static std::atomic<int> sSelectedItem{ -1 };

// THAI: single item slot mode. The HUD shows only one item icon (at the C-down spot); swiping on it cycles through the
// items on C-left / C-down / C-right and the D-pad (empty slots are skipped). sBrowseSlot is the slot being shown.
static std::atomic<int> sBrowseSlot{ -1 };

static bool SingleItemEnabled() {
    return ItemSelectEnabled() && (CVarGetInteger(CVAR_ENHANCEMENT("TouchSingleItemSlot"), 0) || ItemBoxEnabled());
}

// slot 0-2 = C-left / C-down / C-right, 3-6 = D-pad up / down / left / right (only with "D-pad equips")
static bool SingleSlotFilled(int slot) {
    if (slot < 0 || slot > 6) {
        return false;
    }
    if (slot >= 3 && !CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"), 0)) {
        return false;
    }
    return gSaveContext.equips.buttonItems[slot + 1] < 0xF0;
}

static int SingleSlotCurrent() {
    const int sel = sSelectedItem.load();
    if (SingleSlotFilled(sel)) {
        sBrowseSlot.store(sel);
        return sel;
    }
    const int b = sBrowseSlot.load();
    if (SingleSlotFilled(b)) {
        return b;
    }
    for (int i = 0; i < 7; i++) {
        if (SingleSlotFilled(i)) {
            sBrowseSlot.store(i);
            return i;
        }
    }
    sBrowseSlot.store(-1);
    return -1;
}

// ---------------------------------------------------------------------------------------------
// THAI: item box list page. Tapping the middle of the item box opens a page (drawn by the game in z_parameter.c) with
// one slot for every item that is equipped, and the game pauses (z_play.c) until a slot or the outside is tapped.
// The choice goes to the Java UI (nativeConsumeItemPageChoice) so its selection ring follows.
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sItemPageOpen{ false };
static std::atomic<int> sItemPageChoice{ -2 }; // -2 nothing new, -1 deselect, 0-6 the slot that was picked

static int ItemPageFilledCount() {
    int n = 0;
    for (int i = 0; i < 7; i++) {
        if (SingleSlotFilled(i)) {
            n++;
        }
    }
    return n;
}

static bool ItemPageSituationOk(PlayState* play) {
    return play != nullptr && play->pauseCtx.state == 0 && play->pauseCtx.debugState == 0 &&
           play->msgCtx.msgMode == MSGMODE_NONE && play->gameOverCtx.state == GAMEOVER_INACTIVE &&
           gSaveContext.gameMode == GAMEMODE_NORMAL && play->transitionTrigger == TRANS_TRIGGER_OFF &&
           !Play_InCsMode(play);
}

extern "C" int TouchActions_ItemPageOpen(void) {
    if (!sItemPageOpen.load()) {
        return 0;
    }
    PlayState* play = gPlayState;
    // closes by itself if something else takes over the screen (pause menu, a cutscene, the option turned off)
    if (!ItemBoxEnabled() || play == nullptr || play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0 ||
        play->gameOverCtx.state != GAMEOVER_INACTIVE || play->transitionTrigger != TRANS_TRIGGER_OFF ||
        Play_InCsMode(play)) {
        sItemPageOpen.store(false);
        return 0;
    }
    return 1;
}

// Fills out[] with the equipped slots (0-6) in order and returns how many there are.
extern "C" int TouchActions_ItemPageSlots(int* out) {
    int n = 0;
    for (int i = 0; i < 7; i++) {
        if (SingleSlotFilled(i)) {
            out[n++] = i;
        }
    }
    return n;
}

// The slot the item box shows right now (-1: none).
extern "C" int TouchActions_ItemPageCurrent(void) {
    return SingleSlotCurrent();
}

// The slot A uses right now (-1: none selected).
extern "C" int TouchActions_ItemPageSelected(void) {
    const int sel = sSelectedItem.load();
    return SingleSlotFilled(sel) ? sel : -1;
}

// choice 0-6: use that item, -1: deselect, -3: just close.
extern "C" void TouchActions_ItemPageFinish(int choice) {
    if (choice >= 0 && choice <= 6) {
        sSelectedItem.store(choice);
        sBrowseSlot.store(choice);
        sItemPageChoice.store(choice);
    } else if (choice == -1) {
        sSelectedItem.store(-1);
        sItemPageChoice.store(-1);
    }
    sItemPageOpen.store(false);
}

// ---------------------------------------------------------------------------------------------
// THAI: item box rect. The box is the Java tap area (moved / resized in the touch layout editor); Java sends where
// it is on screen and the HUD draws the item icon inside it, sized to the box. Stored in 320x240 game units.
// ---------------------------------------------------------------------------------------------
static std::atomic<float> sItemBoxCx{ 0.0f };
static std::atomic<float> sItemBoxCy{ 0.0f };
static std::atomic<float> sItemBoxSize{ 0.0f };
static std::atomic<bool> sItemBoxRectSet{ false };

// For the HUD: 1 and the box (centre x, centre y, side length, in 320x240 units) while the item box is shown,
// 0 otherwise (mode off, pause menu open, no item, or Java has not sent the box yet).
extern "C" int TouchActions_ItemBoxRect(float* cx, float* cy, float* size) {
    if (!ItemBoxEnabled() || !SingleItemEnabled() || !sItemBoxRectSet.load() || gPlayState == nullptr ||
        gPlayState->pauseCtx.state != 0) {
        return 0;
    }
    float s = sItemBoxSize.load();
    if (s < 4.0f) {
        return 0;
    }
    *cx = sItemBoxCx.load();
    *cy = sItemBoxCy.load();
    *size = s;
    return 1;
}

// True while the item box mode is on (used to hide the C button circles even before the box rect arrives).
extern "C" int TouchActions_ItemBoxMode(void) {
    return (SaveLoadedForTouch() && gPlayState != nullptr && gPlayState->pauseCtx.state == 0 && ItemBoxEnabled() && SingleItemEnabled()) ? 1 : 0;
}

// Used by the HUD (z_parameter.c): the slot whose item the single icon shows, or -1 for the normal HUD
// (mode off, pause menu open, or no item equipped at all).
extern "C" int TouchActions_SingleItemSlot(void) {
    if (!SingleItemEnabled() || gPlayState == nullptr || gPlayState->pauseCtx.state != 0) {
        return -1;
    }
    return SingleSlotCurrent();
}

// Called at the start of the player's update with the player's own copy of the input, so menus,
// textboxes and everything else still see the real A button. While an item is selected, A is
// turned into the matching C button (pressed / held / released all follow A).
// ---------------------------------------------------------------------------------------------
// Finger-drag camera: Java adds how far the finger moved; the game consumes it once per update,
// so the view turns exactly as far as the finger dragged and stops when the finger stops.
// ---------------------------------------------------------------------------------------------
static std::mutex sCamMutex;
static float sCamDeltaX = 0.0f;
static float sCamDeltaY = 0.0f;

extern "C" void TouchActions_ConsumeCameraDelta(f32* camX, f32* camY) {
    std::lock_guard<std::mutex> lock(sCamMutex);
    *camX = sCamDeltaX;
    *camY = sCamDeltaY;
    sCamDeltaX = 0.0f;
    sCamDeltaY = 0.0f;
}

// Items that are simply taken out when their button is pressed (and used by pressing again). Selecting
// one of these takes it out right away; the others (ocarina, bottles, magic, nuts, masks...) would be
// used on the spot, so for them selecting only chooses what A will do.
static bool IsTakeOutItem(s32 item) {
    switch (item) {
        case ITEM_STICK:
        case ITEM_BOW:
        case ITEM_BOW_ARROW_FIRE:
        case ITEM_BOW_ARROW_ICE:
        case ITEM_BOW_ARROW_LIGHT:
        case ITEM_SLINGSHOT:
        case ITEM_BOOMERANG:
        case ITEM_HOOKSHOT:
        case ITEM_LONGSHOT:
        case ITEM_HAMMER:
        // THAI: ระเบิด/บอมบ์ชูไม่อยู่ในรายการนี้ เพราะหยิบออกมาแล้วจุดทันที ต้องกด A ก่อนถึงจะใช้
        case ITEM_BOTTLE:  // empty bottle: held like any other tool (A swings it / scoops)
        case ITEM_SWORD_KOKIRI:
        case ITEM_SWORD_MASTER:
        case ITEM_SWORD_BGS:
        case ITEM_SWORD_KNIFE:
            return true;
        default:
            return false;
    }
}

// Items vanilla uses at once instead of holding: the ocarinas and bottles with something inside. They do have a
// real held pose in the game (ocarina in hand, bottle with its contents colour), we just have to take them out
// without "using" them. Player_TouchHoldItem does that; A then uses them as usual.
static bool IsHoldOnlyItem(s32 item) {
    switch (item) {
        // No held model in vanilla: Link takes a pose and z_player_lib.c draws the item's model in his hand
        case ITEM_BEAN: // magic bean: only held when selected, A plants it
        case ITEM_NUT:
        case ITEM_LENS:
        case ITEM_DINS_FIRE:
        case ITEM_FARORES_WIND:
        case ITEM_NAYRUS_LOVE:
        case ITEM_MASK_KEATON:
        case ITEM_MASK_SKULL:
        case ITEM_MASK_SPOOKY:
        case ITEM_MASK_BUNNY:
        case ITEM_MASK_GORON:
        case ITEM_MASK_ZORA:
        case ITEM_MASK_GERUDO:
        case ITEM_MASK_TRUTH:
        case ITEM_LETTER_ZELDA:
        case ITEM_WEIRD_EGG:
        case ITEM_CHICKEN:
        case ITEM_POCKET_EGG:
        case ITEM_POCKET_CUCCO:
        case ITEM_COJIRO:
        case ITEM_ODD_MUSHROOM:
        case ITEM_ODD_POTION:
        case ITEM_SAW:
        case ITEM_SWORD_BROKEN:
        case ITEM_PRESCRIPTION:
        case ITEM_FROG:
        case ITEM_EYEDROPS:
        case ITEM_CLAIM_CHECK:
        case ITEM_OCARINA_FAIRY:
        case ITEM_OCARINA_TIME:
        case ITEM_POTION_RED:
        case ITEM_POTION_GREEN:
        case ITEM_POTION_BLUE:
        case ITEM_FAIRY:
        case ITEM_FISH:
        case ITEM_MILK_BOTTLE:
        case ITEM_MILK_HALF:
        case ITEM_LETTER_RUTO:
        case ITEM_BLUE_FIRE:
        case ITEM_BUG:
        case ITEM_POE:
        case ITEM_BIG_POE:
            return true;
        default:
            return false;
    }
}

// Slots 0-6 are C-left, C-down, C-right, D-pad up/down/left/right (item button 1-7); slot 7 is B (button 0).
static s32 SlotToButtonIndex(int slot) {
    return slot == 7 ? 0 : slot + 1;
}

// THAI: a bomb / bombchu cannot be "held" without lighting it (taking one out spawns a lit bomb), so while one is
// selected and Link's hands are free, z_player.c just draws the bomb model in his hand. A spawns the real bomb.
// Returns the GID_* to draw, or -1.
extern "C" int TouchActions_SelectedExplosiveGid(void) {
    if (!ItemSelectEnabled() || gPlayState == nullptr) {
        return -1;
    }
    const int slot = sSelectedItem.load();
    if (slot < 0 || slot > 6) {
        return -1;
    }
    const s32 item = Player_GetItemOnButton(gPlayState, SlotToButtonIndex(slot));
    if (item == ITEM_BOMB && AMMO(ITEM_BOMB) > 0) {
        return GID_BOMB;
    }
    if (item == ITEM_BOMBCHU && AMMO(ITEM_BOMBCHU) > 0) {
        return GID_BOMBCHU;
    }
    return -1;
}

// Slot whose item we have taken out because it was selected (-1 = none)
static int sAppliedSlot = -1;

// In vanilla, once a swap to a new item finishes the game uses it straight away (a slingshot starts aiming).
// While this counts down after we took an item out by selecting it, that automatic use is skipped so the item
// is only held; A then aims / fires it.
static std::atomic<int> sTakeOutFrames{ 0 };
static constexpr int TAKE_OUT_WINDOW_FRAMES = 40;

// THAI: updates spent putting the previous item away before a selected bomb can be shown in the empty hand.
static int sPutAwayFrames = 0;
static constexpr int PUT_AWAY_RETRY_FRAMES = 6;
static constexpr int PUT_AWAY_MAX_FRAMES = 60;

// Runs from the player's item handling every update. Selecting an icon takes the item out (like the first
// press of its C button); selecting nothing puts it away again. Using it is still A (see the remap above).
extern "C" void TouchActions_ProcessItemSelection(Player* player, PlayState* play) {
    if (player == nullptr || play == nullptr) {
        return;
    }
    const int wanted = sSelectedItem.load();
    if (wanted == sAppliedSlot) {
        return;
    }

    if (wanted < 0) {
        // Deselected: put away what we took out, if it is still in hand
        const s32 previous = Player_GetItemOnButton(play, SlotToButtonIndex(sAppliedSlot));
        if (Player_TouchHoldingBomb()) {
            // a bomb shown in the hand: put it back behind the back the same way it came out
            Player_TouchClearBomb();
            Player_UseItem(play, player, ITEM_NONE);
            player->heldItemButton = 0;
        } else if (previous < ITEM_NONE_FE && Player_ItemIsInUse(player, previous)) {
            Player_UseItem(play, player, ITEM_NONE); // puts it away (the sword too)
            // Forget which button the item was on, so nothing keeps re-using it afterwards
            player->heldItemButton = 0;
        }
        sTakeOutFrames.store(0);
        sPutAwayFrames = 0;
        sAppliedSlot = -1;
        return;
    }

    if (!ItemSelectEnabled()) {
        return;
    }
    const s32 buttonIndex = SlotToButtonIndex(wanted);
    const s32 item = Player_GetItemOnButton(play, buttonIndex);

    // THAI: a bomb / bombchu is "held" by drawing its model in Link's empty hand (TouchActions_SelectedExplosiveGid),
    // so whatever he still holds from the previous selection (ocarina, sword, bow...) is put away first. A then
    // lights it (Link lifts the real bomb) and A again throws / sets it down, the same as its C button.
    if (item == ITEM_BOMB || item == ITEM_BOMBCHU) {
        player->heldItemButton = (s8)buttonIndex;
        if (!(player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR)) {
            // Link reaches behind his back for it (the Deku Nut pose). He may be busy: ask again every update
            if (!Player_TouchHoldBomb(play, player) && sPutAwayFrames < PUT_AWAY_MAX_FRAMES) {
                sPutAwayFrames++;
                return; // sAppliedSlot stays as it was, so this runs again next update
            }
        }
        sPutAwayFrames = 0;
        sTakeOutFrames.store(0);
        sAppliedSlot = wanted;
        return;
    }
    Player_TouchClearBomb();
    sPutAwayFrames = 0;

    if (item < ITEM_NONE_FE && IsTakeOutItem(item)) {
        player->heldItemButton = (s8)buttonIndex;
        if (!Player_ItemIsInUse(player, item)) {
            sTakeOutFrames.store(TAKE_OUT_WINDOW_FRAMES);
            Player_UseItem(play, player, item); // takes it out, does not use it
        }
    }
    if (item < ITEM_NONE_FE && IsHoldOnlyItem(item)) {
        player->heldItemButton = (s8)buttonIndex;
        if (!Player_ItemIsInUse(player, item)) {
            sTakeOutFrames.store(TAKE_OUT_WINDOW_FRAMES);
            Player_TouchHoldItem(play, player, item); // holds it, does not use it
        }
    }
    sAppliedSlot = wanted;
}

// Touch "Navi" button = C-up (talk to Navi / first-person look). Injected into the player's input copy.
static std::atomic<bool> sCUpHeld{ false };
static bool sCUpPrev = false;

// Roll with A, keep A held after the roll and Link runs (the sprint) until A is let go.
static bool sRollWatch = false;       // A was pressed: waiting to see whether it starts a roll
static bool sRollSeen = false;        // the roll has started
static int sRollWatchFrames = 0;      // updates spent waiting for the roll to start
static std::atomic<bool> sHoldSprint{ false }; // A is still held after a roll: sprint
static constexpr int ROLL_START_WAIT_FRAMES = 6;

static void UpdateHoldSprintAfterRoll(Input* input) {
    Player* player = (gPlayState != nullptr) ? GET_PLAYER(gPlayState) : nullptr;
    // While an item is selected A is turned into a C button below, so it is not the roll button then
    const bool aRemapped = ItemSelectEnabled() && sSelectedItem.load() >= 0 && sSelectedItem.load() <= 6;
    const bool aHeld = !aRemapped && (input->cur.button & BTN_A) != 0;

    if (!SprintEnabled() || player == nullptr || !aHeld) {
        sRollWatch = false;
        sRollSeen = false;
        sHoldSprint.store(false);
        return;
    }

    if (!aRemapped && (input->press.button & BTN_A)) {
        sRollWatch = true;
        sRollSeen = false;
        sRollWatchFrames = 0;
        sHoldSprint.store(false);
    }
    if (!sRollWatch) {
        return;
    }

    if (player->actionFunc == Player_Action_Roll) {
        sRollSeen = true;
    } else if (sRollSeen) {
        // The roll is over and A is still held: run until it is released
        sRollWatch = false;
        sRollSeen = false;
        sHoldSprint.store(true);
    } else if (++sRollWatchFrames > ROLL_START_WAIT_FRAMES) {
        sRollWatch = false; // this A press did not roll
    }
}

// Defined further down, next to the re-centre counters it sets
static void StartZPressRecenter();

// Actor locked on by a screen tap (game thread only), and the "a tap just locked on" flag the Java side reads to buzz.
static Actor* sTapLockActor = nullptr;
static std::atomic<int> sTapLockResult{ 0 };

static bool TapLockZReleaseEnabled() {
    return TapLockOnEnabled() && CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_Z_RELEASE, 1);
}

// A Z press while locked on by a tap lets go of the lock (otherwise the game would switch target or start Parallel).
static bool TryZReleaseTapLock(Input* input) {
    if (!TapLockZReleaseEnabled() || gPlayState == nullptr || sTapLockActor == nullptr) {
        return false;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (player == nullptr || player->focusActor != sTapLockActor) {
        return false;
    }
    Player_ReleaseLockOn(player);
    sTapLockActor = nullptr;
    input->press.button &= ~BTN_Z;
    return true;
}

static void TapInteractInject(Input* input);

// THAI: items that are offered to an NPC / object (trade items, masks, letters, filled bottles). Near a person or a
// sign these must be used with A, otherwise A would only talk / check and the item could never be given.
static bool IsExchangeItem(s32 item) {
    switch (item) {
        case ITEM_BEAN:
        case ITEM_MASK_KEATON:
        case ITEM_MASK_SKULL:
        case ITEM_MASK_SPOOKY:
        case ITEM_MASK_BUNNY:
        case ITEM_MASK_GORON:
        case ITEM_MASK_ZORA:
        case ITEM_MASK_GERUDO:
        case ITEM_MASK_TRUTH:
        case ITEM_LETTER_ZELDA:
        case ITEM_WEIRD_EGG:
        case ITEM_CHICKEN:
        case ITEM_POCKET_EGG:
        case ITEM_POCKET_CUCCO:
        case ITEM_COJIRO:
        case ITEM_ODD_MUSHROOM:
        case ITEM_ODD_POTION:
        case ITEM_SAW:
        case ITEM_SWORD_BROKEN:
        case ITEM_PRESCRIPTION:
        case ITEM_FROG:
        case ITEM_EYEDROPS:
        case ITEM_CLAIM_CHECK:
        case ITEM_POTION_RED:
        case ITEM_POTION_GREEN:
        case ITEM_POTION_BLUE:
        case ITEM_FAIRY:
        case ITEM_FISH:
        case ITEM_MILK_BOTTLE:
        case ITEM_MILK_HALF:
        case ITEM_LETTER_RUTO:
        case ITEM_BLUE_FIRE:
        case ITEM_BUG:
        case ITEM_POE:
        case ITEM_BIG_POE:
            return true;
        default:
            return false;
    }
}

// A keeps its own job while the game offers something to do with it, so a selected item is not used instead
// (e.g. a lit Deku Stick being swung at a door and going out).
//  - door / climb / grab etc.: A always does the game's action.
//  - talk / check (NPCs, signs): the selected item wins when it is something you hand over (IsExchangeItem) or a tool
//    that is already out in Link's hand (bow, slingshot, a lit bomb...), so it can be used near people.
//    The Deku Stick and the sword still let A talk. Tap the item box to deselect when you just want to talk.
static bool AHasContextAction(int slot) {
    if (gPlayState == nullptr) {
        return false;
    }
    switch (gPlayState->interfaceCtx.unk_1F0) {
        case DO_ACTION_OPEN:
        case DO_ACTION_ENTER:
        case DO_ACTION_CLIMB:
        case DO_ACTION_DOWN:
        case DO_ACTION_GRAB:
            return true;
        case DO_ACTION_CHECK:
        case DO_ACTION_SPEAK: {
            Player* player = GET_PLAYER(gPlayState);
            if (player == nullptr || slot < 0 || slot > 6) {
                return true;
            }
            const s32 item = Player_GetItemOnButton(gPlayState, SlotToButtonIndex(slot));
            if (item >= ITEM_NONE_FE) {
                return true;
            }
            if (IsExchangeItem(item)) {
                return false;
            }
            if (item != ITEM_STICK && IsTakeOutItem(item) && Player_ItemIsInUse(player, item)) {
                return false;
            }
            if (item == ITEM_BOMB || item == ITEM_BOMBCHU) {
                return !Player_ItemIsInUse(player, item); // bomb already in hand: A throws it
            }
            return true;
        }
        default:
            return false;
    }
}

extern "C" void TouchActions_RemapPlayerInput(Input* input) {
    if (input == nullptr) {
        return;
    }

    UpdateHoldSprintAfterRoll(input);

    // Pressing Z (ZL) turns the camera behind Link, the same way and at the same speed as the double-tap
    if ((input->press.button & BTN_Z) && !TryZReleaseTapLock(input)) {
        StartZPressRecenter();
    }

    const bool cUp = sCUpHeld.load();
    if (cUp) {
        input->cur.button |= BTN_CUP;
        if (!sCUpPrev) {
            input->press.button |= BTN_CUP;
        }
    } else if (sCUpPrev) {
        input->rel.button |= BTN_CUP;
    }
    sCUpPrev = cUp;

    static u16 sUseItemPrevButton = 0;
    if (UseItemToggleEnabled()) {
        sUseItemPrevButton = 0;
        const int slot = sSelectedItem.load();
        // Toggle ON: A only uses the selected item (hold to aim, release to fire). Toggle OFF: A is a normal A.
        if (sUseItemToggleOn.load() && slot >= 0 && slot <= 6) {
            static const u16 toggleButtons[7] = { BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_DUP,
                                                  BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT };
            OSContPad* pads[] = { &input->cur, &input->prev, &input->press, &input->rel };
            for (OSContPad* pad : pads) {
                if (pad->button & BTN_A) {
                    pad->button = (pad->button & ~BTN_A) | toggleButtons[slot];
                }
            }
        }
    } else if (UseItemButtonEnabled() || sBoxUseHeld.load() || sUseItemPrevButton != 0) {
        // A stays A. The Use Item button presses the selected item's button instead (sword: B = attack);
        // held / pressed / released follow the button, so aiming (hold) and firing (release) still work.
        static const u16 useButtons[8] = { BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_DUP,
                                           BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT, BTN_B };
        const int slot = sSelectedItem.load();
        const u16 btn = ((sUseItemHeld.load() || sBoxUseHeld.load()) && slot >= 0 && slot <= 7) ? useButtons[slot] : 0;
        if (btn != 0) {
            input->cur.button |= btn;
            if (sUseItemPrevButton == btn) {
                input->prev.button |= btn;
            } else {
                input->press.button |= btn;
            }
        }
        if (sUseItemPrevButton != 0 && sUseItemPrevButton != btn) {
            input->rel.button |= sUseItemPrevButton;
        }
        sUseItemPrevButton = btn;
    } else if (ItemSelectEnabled()) {
        sUseItemPrevButton = 0;
        const int slot = sSelectedItem.load();
        // Slot 7 (the sword) only draws it: A stays A (roll), it must not become B (attack)
        if (slot >= 0 && slot <= 6 && !AHasContextAction(slot)) {
            static const u16 cButtons[8] = { BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_DUP,
                                             BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT, BTN_B };
            OSContPad* pads[] = { &input->cur, &input->prev, &input->press, &input->rel };
            for (OSContPad* pad : pads) {
                if (pad->button & BTN_A) {
                    pad->button = (pad->button & ~BTN_A) | cButtons[slot];
                }
            }
        }
    }

    TapInteractInject(input);
}

// ---------------------------------------------------------------------------------------------
// Tap the minimap to open the full map (the pause menu on its map page, see z_kaleido_setup.c). The game reports
// where the round minimap is drawn (it follows the Minimap Position cosmetics), as fractions of the screen, and the
// Java UI puts a transparent tap area there.
// ---------------------------------------------------------------------------------------------
static std::atomic<float> sMapFracX{ 0.0f };
static std::atomic<float> sMapFracY{ 0.0f };
static std::atomic<float> sMapFracW{ 0.0f };
static std::atomic<float> sMapFracH{ 0.0f };
static std::atomic<bool> sMapHaveRect{ false };
static std::atomic<uint32_t> sMapShownTime{ 0 };
static std::atomic<bool> sMapTapPending{ false };
static std::atomic<uint32_t> sMapTapTime{ 0 };
static constexpr uint32_t MAP_SHOWN_MAX_MS = 400; // the minimap code runs every frame while it is on screen
static constexpr uint32_t MAP_TAP_MAX_MS = 500;

// Called by the minimap code with the rectangle it draws, in game (320x240-based) units.
extern "C" void TouchActions_SetMinimapRect(float x, float y, float w, float h) {
    const float left = OTRGetDimensionFromLeftEdge(0.0f);
    const float width = OTRGetDimensionFromRightEdge(320.0f) - left;
    if (width <= 0.0f) {
        return;
    }
    sMapFracX.store((x - left) / width);
    sMapFracY.store(y / 240.0f);
    sMapFracW.store(w / width);
    sMapFracH.store(h / 240.0f);
    sMapHaveRect.store(true);
}

// Called every frame by the minimap code while the minimap is actually drawn (not hidden by L).
extern "C" void TouchActions_MinimapShown(void) {
    sMapShownTime.store(SDL_GetTicks());
}

// THAI: big minimap. Tapping the round minimap shows the whole map large in the middle of the screen and pauses the
// game (z_play.c) until the screen is tapped again. The map is drawn by z_map_exp.c (Minimap_DrawBig).
static std::atomic<bool> sMapBigOpen{ false };
static std::atomic<uint32_t> sMapBigDrawTime{ 0 };
static constexpr uint32_t MAP_BIG_DRAW_MAX_MS = 500; // closes by itself if the game stops drawing it

extern "C" void TouchActions_MinimapBigClose(void) {
    sMapBigOpen.store(false);
}

// Called by Minimap_DrawBig every frame it draws the big map.
extern "C" void TouchActions_MinimapBigDrawn(void) {
    sMapBigDrawTime.store(SDL_GetTicks());
}

extern "C" void TouchActions_MinimapBigOpenNow(void) {
    float ignoredX, ignoredY;
    while (TouchMenu_ConsumeTap(&ignoredX, &ignoredY)) {
        // drop taps left over from before the map opened
    }
    sMapBigDrawTime.store(SDL_GetTicks());
    sMapBigOpen.store(true);
}

extern "C" int TouchActions_MinimapBigOpen(void) {
    if (!sMapBigOpen.load()) {
        return 0;
    }
    PlayState* play = gPlayState;
    // closes by itself if something else takes over the screen (pause menu, a cutscene, a text box, a scene change)
    if (play == nullptr || play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0 ||
        play->msgCtx.msgMode != MSGMODE_NONE || play->gameOverCtx.state != GAMEOVER_INACTIVE ||
        play->transitionTrigger != TRANS_TRIGGER_OFF || Play_InCsMode(play) ||
        uint32_t(SDL_GetTicks() - sMapBigDrawTime.load()) > MAP_BIG_DRAW_MAX_MS) {
        sMapBigOpen.store(false);
        return 0;
    }
    return 1;
}

// True once per tap on the minimap (a stale tap is dropped).
extern "C" int TouchActions_ConsumeMinimapTap(void) {
    if (!sMapTapPending.exchange(false)) {
        return 0;
    }
    return uint32_t(SDL_GetTicks() - sMapTapTime.load()) <= MAP_TAP_MAX_MS ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------
// Separate roll button
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sRollPending{ false };
static std::atomic<uint32_t> sRollPendingTime{ 0 };

// Double-tap on the right side: how many more player updates the camera is asked to swing behind the player.
static std::atomic<int> sRecenterFrames{ 0 };
// Keeps the black bars suppressed a few updates longer than the re-centre itself, because the camera switches
// back to its normal mode one update late.
static std::atomic<int> sNoBarsFrames{ 0 };
// After a double-tap re-centre the stick keeps moving Link the way he faces for this many updates (20 per
// second, counted from the double-tap) before it follows the new camera view. Raise it for a longer pause, lower it for a shorter one.
static std::atomic<int> sMoveHoldFrames{ 0 };
static constexpr int MOVE_HOLD_FRAMES = 6;
// About as long as a quick tap on Z plus its short release delay, so the black bars flash as briefly as in vanilla.
// How long (in game updates, 20 per second) the camera is asked to turn behind Link on a double-tap, and how much of
// the remaining turn it covers each update. Smaller RECENTER_YAW_LERP = slower, smoother turn; raise
// RECENTER_FRAMES with it so the turn still has time to finish (about 0.8^RECENTER_FRAMES of it is left over).
static constexpr int RECENTER_FRAMES = 16;

// Same as the double-tap re-centre but without hiding the black bars: Z shows them like vanilla.
static void StartZPressRecenter() {
    if (!TouchRecenterEnabled()) {
        return; // "Z recenters camera (vanilla)" is on: the game does it by itself
    }
    sRecenterFrames.store(RECENTER_FRAMES);
    sMoveHoldFrames.store(MOVE_HOLD_FRAMES);
}
static constexpr float RECENTER_YAW_LERP = 0.2f;

// Called by the camera: the turn speed while the double-tap re-centre runs, 0 when it is not running.
extern "C" float TouchActions_RecenterYawLerp(void) {
    return (sRecenterFrames.load() > 0 && TouchRecenterEnabled()) ? RECENTER_YAW_LERP : 0.0f;
}
static bool sRollThisFrame = false;
static constexpr uint32_t ROLL_PENDING_MAX_MS = 250;

// ---------------------------------------------------------------------------------------------
// Sprint + stamina (one game update = one tick, the game runs at 20 updates per second)
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sSprintHeld{ false };
static std::atomic<int> sStaminaUi{ -1 }; // 0-100, +1000 while tired, -1 when sprint is disabled
static float sStamina = 1.0f;
static bool sTired = false;
static bool sSprintedThisFrame = false;

// THAI: run speed and stamina can be tuned in Enhancements > Cheats. The defaults are the original values.
static float SprintSpeedMult() {
    return CLAMP(CVarGetFloat(CVAR_CHEAT("Sprint.SpeedMult"), 1.5f), 1.0f, 3.0f);
}
static float TiredSpeedMult() {
    return CLAMP(CVarGetFloat(CVAR_CHEAT("Sprint.TiredSpeedMult"), 0.8f), 0.3f, 1.0f);
}
static bool InfiniteStamina() {
    return CVarGetInteger(CVAR_CHEAT("Sprint.InfiniteStamina"), 0) != 0;
}
static float DrainPerFrame() { // 20 updates per second
    return 1.0f / (CLAMP(CVarGetInteger(CVAR_CHEAT("Sprint.DrainSeconds"), 5), 1, 60) * 20);
}
static float RegenPerFrame() { // while moving; twice as fast standing still
    return 1.0f / (CLAMP(CVarGetInteger(CVAR_CHEAT("Sprint.RecoverSeconds"), 10), 1, 60) * 20);
}
static float RecoverThreshold() { // tired until stamina is back above this
    return CLAMP(CVarGetInteger(CVAR_CHEAT("Sprint.TiredUntilPercent"), 30), 0, 100) / 100.0f;
}

static void PublishStamina() {
    if (!SprintEnabled()) {
        sStaminaUi.store(-1);
        return;
    }
    int pct = (int)std::lround(sStamina * 100.0f);
    sStaminaUi.store(pct + (sTired ? 1000 : 0));
}

static void TickStamina() {
    if (!SprintEnabled() || InfiniteStamina()) {
        sStamina = 1.0f;
        sTired = false;
        sSprintedThisFrame = false;
        PublishStamina();
        return;
    }

    if (sSprintedThisFrame) {
        sStamina -= DrainPerFrame();
        if (sStamina <= 0.0f) {
            sStamina = 0.0f;
            if (!sTired) {
                sTired = true;
                Player* player = (gPlayState != nullptr) ? GET_PLAYER(gPlayState) : nullptr;
                if (player != nullptr) {
                    Player_PlayVoiceSfx(player, NA_SE_VO_LI_BREATH_REST);
                }
            }
        }
    } else {
        Player* player = (gPlayState != nullptr) ? GET_PLAYER(gPlayState) : nullptr;
        bool standingStill = player != nullptr && std::fabs(player->linearVelocity) < 1.0f;
        sStamina += RegenPerFrame() * (standingStill ? 2.0f : 1.0f);
        if (sStamina > 1.0f) {
            sStamina = 1.0f;
        }
    }

    if (sTired && sStamina >= RecoverThreshold()) {
        sTired = false;
    }
    sSprintedThisFrame = false;
    PublishStamina();
}

// Runs at the end of every player update (not while paused).
// ---------------------------------------------------------------------------------------------
// Tap a target on the screen to lock on to it (the same as pointing Navi at it and pressing Z).
// The Java UI sends the tap as fractions of the screen; the game thread picks the targetable actor whose
// on-screen position is closest to the finger. Tapping the locked actor again lets go (not right after locking,
// so a double-tap does not undo the lock).
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sLockTapPending{ false };
static std::atomic<bool> sRecenterDeferred{ false }; // a double-tap re-centre waits for the lock-on result
static std::atomic<uint32_t> sLockTapTime{ 0 };
static std::atomic<float> sLockTapX{ 0.5f };
static std::atomic<float> sLockTapY{ 0.5f };
static std::atomic<float> sLockTapAspect{ 16.0f / 9.0f };
static uint32_t sLastLockTicks = 0;
static constexpr uint32_t LOCK_TAP_MAX_MS = 700;          // older taps are ignored (THAI: was 300)
static constexpr uint32_t LOCK_RELEASE_MIN_MS = 400;      // tapping the locked actor again lets go after this long
static constexpr float LOCK_HOSTILE_BIAS = 0.6f;         // enemies count as this much closer to the finger

static void StartTouchRecenter() {
    sRecenterFrames.store(RECENTER_FRAMES);
    sNoBarsFrames.store(RECENTER_FRAMES + 4);
    sMoveHoldFrames.store(MOVE_HOLD_FRAMES);
}

static bool TryLockOnAt(PlayState* play, float nx, float ny, float aspect) {
    Player* player = GET_PLAYER(play);
    if (player == nullptr || play->pauseCtx.state != 0 || play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE)) ||
        (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT)) {
        return false;
    }

    // The game projects into a 4:3 picture (320 x 240 units). On a wider screen that picture is stretched
    // sideways, so turn a 320-unit x position into a screen fraction with the same helpers the minimap uses.
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
    Actor* best = nullptr;
    // How far from the finger a target may be, in screen heights (menu slider, percent).
    const float radius = CLAMP(CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_RADIUS, 14), 5, 30) / 100.0f;
    float bestScore = 1000.0f;

    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* actor = play->actorCtx.actorLists[cat].head; actor != nullptr; actor = actor->next) {
            if (actor->update == nullptr || actor == &player->actor) {
                continue;
            }
            if (!(actor->flags & ACTOR_FLAG_ATTENTION_ENABLED) || (actor->flags & ACTOR_FLAG_LOCK_ON_DISABLED)) {
                continue;
            }
            if (!Attention_ActorIsInRange(actor, actor->xyzDistToPlayerSq)) {
                continue;
            }
            // THAI: test 4 points from the feet (world.pos) up to the focus point, so tapping the body of an
            // actor counts, not only its head. The closest point decides.
            float dist = 1000.0f;
            for (int i = 0; i < 4; i++) {
                const float t = i / 3.0f;
                Vec3f at;
                at.x = actor->world.pos.x + (actor->focus.pos.x - actor->world.pos.x) * t;
                at.y = actor->world.pos.y + (actor->focus.pos.y - actor->world.pos.y) * t;
                at.z = actor->world.pos.z + (actor->focus.pos.z - actor->world.pos.z) * t;
                Vec3f pos;
                f32 w;
                Actor_ProjectPos(play, &at, &pos, &w);
                if (pos.z <= 0.0f) {
                    continue; // behind the camera
                }
                const float screenX = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left, 1 = right
                const float screenY = (1.0f - pos.y * w) * 0.5f;                            // 0 = top, 1 = bottom
                if (screenX < -0.1f || screenX > 1.1f || screenY < -0.1f || screenY > 1.1f) {
                    continue; // off screen
                }
                const float dx = (screenX - nx) * aspect;
                const float dy = screenY - ny;
                dist = fminf(dist, sqrtf(dx * dx + dy * dy));
            }
            if (dist > radius) {
                continue;
            }
            // Enemies win over friendly actors that are about as close to the finger.
            const float score = (actor->flags & ACTOR_FLAG_HOSTILE) ? dist * LOCK_HOSTILE_BIAS : dist;
            if (score < bestScore) {
                best = actor;
                bestScore = score;
            }
        }
    }

    if (best == nullptr) {
        return false;
    }

    const uint32_t now = SDL_GetTicks();
    if (best == player->focusActor) {
        if (now - sLastLockTicks >= LOCK_RELEASE_MIN_MS) {
            Player_ReleaseLockOn(player);
            sTapLockActor = nullptr;
        }
        return true;
    }

    // Same state the game sets for a Z press with Switch targeting (see Player_UpdateZTargeting).
    player->focusActor = best;
    player->stateFlags1 |= PLAYER_STATE1_Z_TARGETING;
    player->stateFlags2 |= PLAYER_STATE2_LOCK_ON_WITH_SWITCH;
    player->stateFlags2 &= ~(PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER | PLAYER_STATE2_NAVI_ALERT);
    player->zTargetActiveTimer = 15;
    sLastLockTicks = now;
    sTapLockActor = best;
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
    return true;
}

static void ResolveTapLockOn() {
    if (sTapLockActor != nullptr && (gPlayState == nullptr || GET_PLAYER(gPlayState)->focusActor != sTapLockActor)) {
        sTapLockActor = nullptr; // the lock ended or was replaced
    }
    if (!sLockTapPending.exchange(false)) {
        return;
    }
    const bool deferredRecenter = sRecenterDeferred.exchange(false);
    bool hit = false;
    if (TapLockOnEnabled() && gPlayState != nullptr &&
        uint32_t(SDL_GetTicks() - sLockTapTime.load()) <= LOCK_TAP_MAX_MS) {
        hit = TryLockOnAt(gPlayState, sLockTapX.load(), sLockTapY.load(), sLockTapAspect.load());
    }
    if (!hit && deferredRecenter && TouchRecenterEnabled()) {
        StartTouchRecenter();
    }
}

// ---------------------------------------------------------------------------------------------
// Flick on the screen while locked on: switch to the next target in the direction of the flick.
// ---------------------------------------------------------------------------------------------
static std::atomic<bool> sSwitchPending{ false };
static std::atomic<float> sSwitchDirX{ 0.0f };
static std::atomic<float> sSwitchDirY{ 0.0f };
static std::atomic<float> sSwitchAspect{ 16.0f / 9.0f };
static std::atomic<uint32_t> sSwitchTime{ 0 };

// Where an actor is on the screen: x as a fraction of the width, y as a fraction of the height (0 = top).
static bool ActorScreenPos(PlayState* play, Actor* actor, float* sx, float* sy) {
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
    Vec3f pos;
    f32 w;
    Actor_ProjectPos(play, &actor->focus.pos, &pos, &w);
    if (pos.z <= 0.0f) {
        return false; // behind the camera
    }
    *sx = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth;
    *sy = (1.0f - pos.y * w) * 0.5f;
    return true;
}

// Same state the game sets for a Z press with Switch targeting (see Player_UpdateZTargeting).
static void LockOnActor(Player* player, Actor* actor) {
    player->focusActor = actor;
    player->stateFlags1 |= PLAYER_STATE1_Z_TARGETING;
    player->stateFlags2 |= PLAYER_STATE2_LOCK_ON_WITH_SWITCH;
    player->stateFlags2 &= ~(PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER | PLAYER_STATE2_NAVI_ALERT);
    player->zTargetActiveTimer = 15;
    sLastLockTicks = SDL_GetTicks();
    sTapLockActor = actor;
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
}

static bool TrySwitchTarget(PlayState* play, float dirX, float dirY, float aspect) {
    Player* player = GET_PLAYER(play);
    if (player == nullptr || player->focusActor == nullptr || play->pauseCtx.state != 0 ||
        play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE)) ||
        (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT)) {
        return false;
    }
    const float len = sqrtf(dirX * dirX + dirY * dirY);
    float curX, curY;
    Actor* cur = player->focusActor;
    if (len < 1.0f || !ActorScreenPos(play, cur, &curX, &curY)) {
        return false;
    }
    dirX /= len;
    dirY /= len;

    Actor* best = nullptr;
    float bestScore = 1000.0f;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* actor = play->actorCtx.actorLists[cat].head; actor != nullptr; actor = actor->next) {
            if (actor->update == nullptr || actor == &player->actor || actor == cur) {
                continue;
            }
            if (!(actor->flags & ACTOR_FLAG_ATTENTION_ENABLED) || (actor->flags & ACTOR_FLAG_LOCK_ON_DISABLED)) {
                continue;
            }
            if (!Attention_ActorIsInRange(actor, actor->xyzDistToPlayerSq)) {
                continue;
            }
            float sx, sy;
            if (!ActorScreenPos(play, actor, &sx, &sy) || sx < -0.1f || sx > 1.1f || sy < -0.1f || sy > 1.1f) {
                continue;
            }
            const float vx = (sx - curX) * aspect; // in screen heights, so the angle matches the finger's
            const float vy = sy - curY;
            const float dist = sqrtf(vx * vx + vy * vy);
            if (dist < 0.02f) {
                continue; // practically the same spot
            }
            const float cosA = (vx * dirX + vy * dirY) / dist;
            if (cosA < 0.5f) {
                continue; // more than 60 degrees away from the flick
            }
            float score = dist * (2.0f - cosA); // near and in line with the flick wins
            if (actor->flags & ACTOR_FLAG_HOSTILE) {
                score *= LOCK_HOSTILE_BIAS;
            }
            if (score < bestScore) {
                best = actor;
                bestScore = score;
            }
        }
    }
    if (best == nullptr) {
        return false;
    }
    LockOnActor(player, best);
    return true;
}

static void ResolveSwipeSwitch() {
    if (!sSwitchPending.exchange(false)) {
        return;
    }
    if (!TapLockOnEnabled() || !CVarGetInteger(CVAR_TOUCH_SWIPE_SWITCH, 1) || gPlayState == nullptr ||
        uint32_t(SDL_GetTicks() - sSwitchTime.load()) > LOCK_TAP_MAX_MS) {
        return;
    }
    TrySwitchTarget(gPlayState, sSwitchDirX.load(), sSwitchDirY.load(), sSwitchAspect.load());
}

// ---------------------------------------------------------------------------------------------
// Tap the thing Link is offered an A action for (talk to an NPC, read a sign, open a chest, pick something up):
// the game presses A for him. This runs at the start of Player_Update, when the game still knows which actor it
// is offering the action for (it forgets at the end of the update). Taps that miss it go on to lock on as usual.
// ---------------------------------------------------------------------------------------------
static std::atomic<int> sTapAFrames{ 0 };
static constexpr int TAP_A_FRAMES = 3; // A stays down this many updates, like a short real tap

static bool TapInteractEnabled() {
    return TapLockOnEnabled() && CVarGetInteger(CVAR_TOUCH_TAP_INTERACT, 1);
}

static bool TapIsNearPos(PlayState* play, Vec3f* at, float nx, float ny, float aspect, float radius) {
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
    Vec3f pos;
    f32 w;
    Actor_ProjectPos(play, at, &pos, &w);
    if (pos.z <= 0.0f) {
        return false; // behind the camera
    }
    const float sx = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left edge, 1 = right edge
    const float sy = (1.0f - pos.y * w) * 0.5f;                            // 0 = top, 1 = bottom
    const float dx = (sx - nx) * aspect;
    const float dy = sy - ny;
    return sqrtf(dx * dx + dy * dy) <= radius;
}

static void TapInteractInject(Input* input) {
    const int left = sTapAFrames.load();
    if (left > 0) {
        sTapAFrames.store(left - 1);
        input->cur.button |= BTN_A;
        return;
    }
    if (!sLockTapPending.load() || !TapInteractEnabled() || gPlayState == nullptr) {
        return;
    }
    PlayState* play = gPlayState;
    Player* player = GET_PLAYER(play);
    if (player == nullptr || play->pauseCtx.state != 0 || play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE))) {
        return;
    }
    if (uint32_t(SDL_GetTicks() - sLockTapTime.load()) > LOCK_TAP_MAX_MS) {
        return;
    }

    // The actor the A button is offering something for right now.
    Actor* offered = nullptr;
    if ((player->stateFlags2 & PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER) && player->talkActor != nullptr) {
        offered = player->talkActor;
    } else if (player->interactRangeActor != nullptr && player->heldActor == nullptr) {
        offered = player->interactRangeActor;
    }
    if (offered == nullptr || offered->update == nullptr) {
        return;
    }

    const float nx = sLockTapX.load();
    const float ny = sLockTapY.load();
    const float aspect = sLockTapAspect.load();
    const float radius = fmaxf(CLAMP(CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_RADIUS, 14), 5, 30) / 100.0f * 1.5f, 0.1f);
    Vec3f raised = offered->world.pos;
    raised.y += 25.0f; // a chest or a sign is tapped on its body, not on the ground under it
    if (!TapIsNearPos(play, &offered->focus.pos, nx, ny, aspect, radius) &&
        !TapIsNearPos(play, &offered->world.pos, nx, ny, aspect, radius) &&
        !TapIsNearPos(play, &raised, nx, ny, aspect, radius)) {
        return;
    }

    // Hit: press A now, and do not also lock on or re-centre the camera for this tap.
    sLockTapPending.store(false);
    sRecenterDeferred.store(false);
    input->press.button |= BTN_A;
    input->cur.button |= BTN_A;
    sTapAFrames.store(TAP_A_FRAMES - 1);
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
}

static void OnPlayerUpdateTouchActions() {
    ResolveTapLockOn();
    ResolveSwipeSwitch();
    const int recenter = sRecenterFrames.load();
    if (recenter > 0) {
        sRecenterFrames.store(recenter - 1);
    }
    const int moveHold = sMoveHoldFrames.load();
    if (moveHold > 0) {
        sMoveHoldFrames.store(moveHold - 1);
    }
    const int noBars = sNoBarsFrames.load();
    if (noBars > 0) {
        sNoBarsFrames.store(noBars - 1);
    }
    const int takeOut = sTakeOutFrames.load();
    if (takeOut > 0) {
        sTakeOutFrames.store(takeOut - 1);
    }
    const bool pending = sRollPending.exchange(false);
    sRollThisFrame = pending && uint32_t(SDL_GetTicks() - sRollPendingTime.load()) <= ROLL_PENDING_MAX_MS;
    TickStamina();
}

// THAI: true while SpeedModifiers.cpp handles the run speed (Speed Modifier multiplier or Bunny Hood effect is on).
static bool SpeedModifiersOwnRunSpeed() {
    return CVarGetFloat(CVAR_CHEAT("SpeedModifier.Value"), 1.0f) != 1.0f || Ship_GetBunnyHoodMode() != BUNNY_HOOD_VANILLA;
}

// THAI: speed factor of the touch sprint (1.0 when it does not apply). Also used by SpeedModifiers.cpp.
float TouchActions_GetSprintFactor(Player* player, float speedTarget) {
    if (SprintEnabled() && player != nullptr && speedTarget > 0.0f && player->actionFunc == Player_Action_80842180) {
        if (sTired) {
            return TiredSpeedMult();
        } else if ((sSprintHeld.load() || sHoldSprint.load()) && sStamina > 0.0f) {
            sSprintedThisFrame = true;
            return SprintSpeedMult();
        }
    }
    return 1.0f;
}

static void RegisterTouchActions() {
    sRollThisFrame = false;
    sSprintedThisFrame = false;
    PublishStamina();

    COND_HOOK(OnPlayerUpdate,
              SeparateRollEnabled() || SprintEnabled() || TouchRecenterEnabled() || ItemSelectEnabled() ||
                  TapLockOnEnabled(),
              OnPlayerUpdateTouchActions);

    // After an item was taken out by selecting its icon, do not use it automatically (e.g. start aiming).
    COND_VB_SHOULD(VB_USE_HELD_ITEM_AFTER_CHANGE, CVarGetInteger(CVAR_TOUCH_ITEM_SELECT, 0), {
        if (ItemSelectEnabled() && sTakeOutFrames.load() > 0) {
            *should = false;
        }
    });

    // A no longer rolls: only the touch Roll button does. A keeps its other jobs (put away sword, Navi).
    COND_VB_SHOULD(VB_PLAYER_ROLL_BUTTON_PRESSED, CVarGetInteger(CVAR_SEPARATE_ROLL, 0), {
        if (SeparateRollEnabled()) {
            *should = sRollThisFrame;
        }
    });

    // Z with no target does not swing the camera behind the player; a double-tap on the right side does.
    // Holding Z with no target keeps the normal Z-target camera (so the black bars show like vanilla), but
    // without swinging behind the player, except while a double-tap re-centre is running.
    COND_VB_SHOULD(VB_CAMERA_PARALLEL_KEEPS_YAW, !CVarGetInteger(CVAR_Z_RECENTERS_CAMERA, 0), {
        if (TouchRecenterEnabled()) {
            *should = sRecenterFrames.load() <= 0;
        }
    });
    // Keep pitch / distance / FOV while Z-targeting with no target, so pressing Z does not jerk the view.
    // (Also when "Z recenters camera (vanilla)" is on: then the camera still swings behind you, just without the jerk.)
    COND_VB_SHOULD(VB_CAMERA_PARALLEL_KEEPS_VIEW, true, {
        if (ChangesAllowed()) {
            *should = true;
        }
    });
    // The double-tap re-centre turns the camera without the black bars (Z itself still shows them).
    COND_VB_SHOULD(VB_CAMERA_PARALLEL_NO_LETTERBOX, !CVarGetInteger(CVAR_Z_RECENTERS_CAMERA, 0), {
        if (TouchRecenterEnabled()) {
            *should = sNoBarsFrames.load() > 0;
        }
    });
    // Right after the re-centre, walk the way Link faces for a moment before following the stick.
    COND_VB_SHOULD(VB_PLAYER_HOLD_MOVE_YAW, !CVarGetInteger(CVAR_Z_RECENTERS_CAMERA, 0), {
        if (TouchRecenterEnabled()) {
            *should = sMoveHoldFrames.load() > 0;
        }
    });
    COND_VB_SHOULD(VB_PLAYER_CAMERA_RECENTER_REQUESTED, !CVarGetInteger(CVAR_Z_RECENTERS_CAMERA, 0), {
        if (TouchRecenterEnabled()) {
            *should = sRecenterFrames.load() > 0;
        }
    });

    // Scale the run target speed while the sprint button is held. When the Speed Modifier or the Bunny Hood effect is
    // on, SpeedModifiers.cpp applies the run speed itself and asks TouchActions_GetSprintFactor for the sprint part, so
    // this hook stays out of the way (otherwise the sprint would be lost or counted twice).
    COND_VB_SHOULD(VB_PLAYER_MODIFY_RUN_SPEED, CVarGetInteger(CVAR_TOUCH_SPRINT, 0), {
        Player* player = va_arg(args, Player*);
        f32* speedTarget = va_arg(args, f32*);
        if (!SpeedModifiersOwnRunSpeed() && speedTarget != nullptr) {
            *speedTarget *= TouchActions_GetSprintFactor(player, *speedTarget);
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterTouchActions,
                                     { CVAR_SEPARATE_ROLL, CVAR_TOUCH_SPRINT, CVAR_Z_RECENTERS_CAMERA, CVAR_TOUCH_ITEM_SELECT,
                                       CVAR_TOUCH_TAP_LOCKON });

#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchRoll(JNIEnv*, jobject) {
    sRollPendingTime.store(SDL_GetTicks());
    sRollPending.store(true);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsSeparateRoll(JNIEnv*, jobject) {
    return SeparateRollEnabled() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetSelectedItem(JNIEnv*, jobject,
                                                                                         jint slot) {
    sSelectedItem.store((int)slot);
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeAddCameraDelta(JNIEnv*, jobject, jfloat dx,
                                                                                       jfloat dy) {
    std::lock_guard<std::mutex> lock(sCamMutex);
    sCamDeltaX += dx;
    sCamDeltaY += dy;
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeRecenterCamera(JNIEnv*, jobject) {
    if (TouchRecenterEnabled()) {
        if (sLockTapPending.load()) {
            // This tap may be locking on to a target: the game thread decides, and re-centres only if it was not.
            sRecenterDeferred.store(true);
            return;
        }
        StartTouchRecenter();
    }
}

// A quick tap at (nx, ny), as fractions of the screen; aspect = width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchLockOn(JNIEnv*, jobject, jfloat nx,
                                                                                     jfloat ny, jfloat aspect) {
    if (!TapLockOnEnabled()) {
        return;
    }
    sLockTapX.store(nx);
    sLockTapY.store(ny);
    sLockTapAspect.store(aspect > 0.1f ? aspect : 16.0f / 9.0f);
    sLockTapTime.store(SDL_GetTicks());
    sLockTapPending.store(true);
}

// 1 once after a tap locked on to a target (the Java side buzzes), otherwise 0.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeConsumeLockResult(JNIEnv*, jobject) {
    return sTapLockResult.exchange(0);
}

// A quick flick; (dx, dy) is how far the finger moved in pixels (y down), aspect = screen width / height.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchSwitchTarget(JNIEnv*, jobject, jfloat dx,
                                                                                           jfloat dy, jfloat aspect) {
    if (!TapLockOnEnabled() || !CVarGetInteger(CVAR_TOUCH_SWIPE_SWITCH, 1)) {
        return;
    }
    sSwitchDirX.store(dx);
    sSwitchDirY.store(dy);
    sSwitchAspect.store(aspect > 0.1f ? aspect : 16.0f / 9.0f);
    sSwitchTime.store(SDL_GetTicks());
    sSwitchPending.store(true);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsTapLockOnEnabled(JNIEnv*, jobject) {
    return TapLockOnEnabled() ? JNI_TRUE : JNI_FALSE;
}

// {1 or 0 (minimap can be tapped now), left, top, width, height} as fractions of the screen.
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_dishii_soh_MainActivity_nativeGetMinimapRect(JNIEnv* env, jobject) {
    const bool active = ContextReady() && sMapHaveRect.load() && !sMapBigOpen.load() &&
                        uint32_t(SDL_GetTicks() - sMapShownTime.load()) <= MAP_SHOWN_MAX_MS &&
                        gPlayState != nullptr && gPlayState->pauseCtx.state == 0;
    jfloat values[5] = { active ? 1.0f : 0.0f, sMapFracX.load(), sMapFracY.load(), sMapFracW.load(),
                         sMapFracH.load() };
    jfloatArray result = env->NewFloatArray(5);
    if (result != nullptr) {
        env->SetFloatArrayRegion(result, 0, 5, values);
    }
    return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeMinimapTap(JNIEnv*, jobject) {
    sMapTapTime.store(SDL_GetTicks());
    sMapTapPending.store(true);
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchCUp(JNIEnv*, jobject, jboolean down) {
    sCUpHeld.store(down == JNI_TRUE);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsDpadEquipsEnabled(JNIEnv*, jobject) {
    return (ContextReady() && CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"), 0)) ? JNI_TRUE : JNI_FALSE;
}

// True while the "Ocarina D-pad mode" setting is on AND the ocarina is ready to be played.
// The Java UI then swaps the analog stick for the D-pad (D-pad = ocarina notes, see code_800EC960.c).
// [Android fix] Java polls this every 50 ms from the UI thread. Reading the CVar table there raced with the game
// thread (and with start-up/shut-down, when the table is being built or torn down) and crashed inside
// ConsoleVariable::GetInteger. The game thread now works the answer out once per frame and Java only reads the copy.
static std::atomic<bool> sOcarinaDpadMode{ false };

static void UpdateOcarinaDpadMode() {
    sOcarinaDpadMode.store(CVarGetInteger(CVAR_SETTING("TouchControls.OcarinaDpad"), 0) &&
                           AudioOcarina_IsInputEnabled());
}

static void RegisterOcarinaDpadMode() {
    COND_HOOK(OnGameFrameUpdate, true, UpdateOcarinaDpadMode);
}

static RegisterShipInitFunc ocarinaDpadInitFunc(RegisterOcarinaDpadMode, {});

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsOcarinaDpadMode(JNIEnv*, jobject) {
    return sOcarinaDpadMode.load() ? JNI_TRUE : JNI_FALSE;
}

// Option "item tap targets follow the HUD" (on by default).
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemFollowHud(JNIEnv*, jobject) {
    return (ContextReady() && CVarGetInteger(CVAR_ENHANCEMENT("TouchItemFollowHud"), 1)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemSelectEnabled(JNIEnv*, jobject) {
    return ItemSelectEnabled() ? JNI_TRUE : JNI_FALSE;
}

// THAI: shooting gallery. Returns -1 when no gallery game is running, otherwise the touch button that aims:
// 0 = B, 1 = A (setting "Shooting Gallery Aim Button"). Hold it to aim (drag the same finger to turn the camera),
// release to fire.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeGetGalleryAimButton(JNIEnv*, jobject) {
    if (!ChangesAllowed()) {
        return -1;
    }
    PlayState* play = gPlayState;
    if (play == nullptr || play->shootingGalleryStatus == 0) {
        return -1;
    }
    return CVarGetInteger(CVAR_ENHANCEMENT("TouchGalleryAimButton"), 0) == 1 ? 1 : 0;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsUseItemButtonEnabled(JNIEnv*, jobject) {
    return UseItemButtonEnabled() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsUseItemToggleMode(JNIEnv*, jobject) {
    return (ContextReady() && UseItemToggleEnabled()) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeToggleUseItemMode(JNIEnv*, jobject) {
    const bool on = !sUseItemToggleOn.load();
    sUseItemToggleOn.store(on);
    return on ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeGetUseItemToggleOn(JNIEnv*, jobject) {
    return sUseItemToggleOn.load() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetUseItemHeld(JNIEnv*, jobject, jboolean held) {
    sUseItemHeld.store(held == JNI_TRUE);
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetItemBoxUseHeld(JNIEnv*, jobject, jboolean held) {
    sBoxUseHeld.store(held == JNI_TRUE);
}

// THAI: item box (see TouchActions_ItemPage* above)
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemBoxMode(JNIEnv*, jobject) {
    return (SaveLoadedForTouch() && gPlayState != nullptr && ItemBoxEnabled() && SingleItemEnabled()) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeOpenItemPage(JNIEnv*, jobject) {
    if (sItemPageOpen.load()) {
        return JNI_TRUE;
    }
    if (!ItemBoxEnabled() || !SingleItemEnabled() || !ItemPageSituationOk(gPlayState) || ItemPageFilledCount() <= 0) {
        return JNI_FALSE;
    }
    float ignoredX, ignoredY;
    while (TouchMenu_ConsumeTap(&ignoredX, &ignoredY)) {
        // drop taps left over from before the page opened
    }
    sItemPageChoice.store(-2);
    sItemPageOpen.store(true);
    return JNI_TRUE;
}

extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeConsumeItemPageChoice(JNIEnv*, jobject) {
    return sItemPageChoice.exchange(-2);
}

// hx: box centre x offset from the screen centre, hy: centre y from the top, hs: side length; all in screen heights.
extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeSetItemBoxRect(JNIEnv*, jobject, jfloat hx,
                                                                                       jfloat hy, jfloat hs) {
    if (!std::isfinite(hx) || !std::isfinite(hy) || !std::isfinite(hs) || hs <= 0.0f) {
        sItemBoxRectSet.store(false);
        return;
    }
    sItemBoxCx.store(160.0f + hx * 240.0f);
    sItemBoxCy.store(hy * 240.0f);
    sItemBoxSize.store(hs * 240.0f);
    sItemBoxRectSet.store(true);
}

// THAI: single item slot mode
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsSingleItemMode(JNIEnv*, jobject) {
    return SingleItemEnabled() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeGetSingleItemSlot(JNIEnv*, jobject) {
    return SingleItemEnabled() ? SingleSlotCurrent() : -1;
}

// dir > 0: next item, dir < 0: previous. Returns the new slot (0-6), or -1 when there is nothing to switch to.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeCycleItem(JNIEnv*, jobject, jint dir) {
    if (!SingleItemEnabled()) {
        return -1;
    }
    const int cur = SingleSlotCurrent();
    if (cur < 0) {
        return -1;
    }
    const int step = dir < 0 ? -1 : 1;
    for (int i = 1; i <= 7; i++) {
        const int n = (((cur + step * i) % 7) + 7) % 7;
        if (SingleSlotFilled(n)) {
            sBrowseSlot.store(n);
            return n;
        }
    }
    return cur;
}

// True while the pause menu is open. There the right-side drag must act as the C buttons (to assign items).
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsGamePaused(JNIEnv*, jobject) {
    return (gPlayState != nullptr && gPlayState->pauseCtx.state != 0) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL Java_com_dishii_soh_MainActivity_nativeTouchSprint(JNIEnv*, jobject, jboolean down) {
    sSprintHeld.store(down == JNI_TRUE);
}

// -1: sprint disabled. Otherwise stamina percent (0-100), plus 1000 while tired.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeGetStamina(JNIEnv*, jobject) {
    return sStaminaUi.load();
}
#endif
