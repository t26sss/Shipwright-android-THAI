// THAI: cutscene fast-forward (tap to cycle x1 -> x2 -> x4) and skip (runs the cutscene at top speed until it ends).
#include "CutsceneControl.h"

#include <atomic>
#include <cfloat>
#include <cstdio>
#include <imgui.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>
#include <ship/window/gui/Gui.h>

#include "soh/Enhancements/TouchMenu/TouchMenu.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/OTRGlobals.h"
#include "soh/cvar_prefixes.h"

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
void Play_Update(PlayState* play);
s32 Player_InBlockingCsMode(PlayState* play, Player* player);
extern PlayState* gPlayState;
extern SaveContext gSaveContext;
extern uint8_t gThaiMode;
int TouchHud_RegularHudVisible(void); // 1 while the touch controls are hidden with the eye button
}

#define CVAR_CUTSCENE_CONTROL CVAR_ENHANCEMENT("CutsceneControl")

namespace {
constexpr int kSpeeds[] = { 1, 2, 4 };
constexpr int kSkipUpdatesPerFrame = 16; // extra updates per frame while skipping
constexpr int kSkipHoldFrames = 30;      // free-control frames (about 1.5 s) before SKIP is forgotten

int sSpeedIndex = 0;
bool sSkipping = false;
int sFreeFrames = 0; // frames of free control since the last cutscene
std::atomic<bool> sTapAdvance{ false }; // a screen tap that should act as A

bool Enabled() {
    return Ship::Context::GetRawInstance() != nullptr && CVarGetInteger(CVAR_CUTSCENE_CONTROL, 1) != 0;
}

// A cutscene from the cutscene system is running during normal gameplay (not the title screen / credits).
bool CutsceneActive(PlayState* play) {
    return play != nullptr && GameInteractor::IsSaveLoaded() && gSaveContext.gameMode == GAMEMODE_NORMAL &&
           play->csCtx.state != CS_STATE_IDLE && play->pauseCtx.state == 0 && play->state.running;
}

// Keep SKIP on between linked cutscenes: scene changes and moments where the player still has no control don't count.
void HoldSkipBetweenCutscenes(PlayState* play) {
    if (!sSkipping) {
        return;
    }
    if (play == nullptr || !GameInteractor::IsSaveLoaded() || gSaveContext.gameMode != GAMEMODE_NORMAL ||
        play->pauseCtx.state != 0) {
        sSkipping = false;
        return;
    }
    Player* player = GET_PLAYER(play);
    if (player == nullptr || play->transitionMode != TRANS_MODE_OFF || play->msgCtx.msgMode != MSGMODE_NONE ||
        Player_InBlockingCsMode(play, player)) {
        sFreeFrames = 0;
    } else if (++sFreeFrames > kSkipHoldFrames) {
        sSkipping = false;
    }
}

bool MenuIsOpen() {
    auto gui = Ship::Context::GetRawInstance()->GetWindow()->GetGui();
    return gui != nullptr && gui->GetMenuOrMenubarVisible();
}

bool IsChoiceBox(PlayState* play) {
    u8 t = play->msgCtx.textboxEndType;
    return t == TEXTBOX_ENDTYPE_2_CHOICE || t == TEXTBOX_ENDTYPE_3_CHOICE;
}
} // namespace

// Called by Play_Main right before the normal Play_Update.
extern "C" void CutsceneControl_RunExtraUpdates(PlayState* play) {
    if (!Enabled() || !CutsceneActive(play)) {
        sSpeedIndex = 0; // every cutscene starts at normal speed
        if (Enabled()) {
            HoldSkipBetweenCutscenes(play);
        } else {
            sSkipping = false;
        }
        sTapAdvance.store(false);
        return;
    }
    sFreeFrames = 0;

    // A tap on the screen answers cutscene dialogue like pressing A (not on a choice box: A would pick the highlighted
    // answer).
    if (sTapAdvance.exchange(false) && play->msgCtx.msgMode != MSGMODE_NONE && !IsChoiceBox(play)) {
        play->state.input[0].press.button |= BTN_A;
    }

    int extra = sSkipping ? kSkipUpdatesPerFrame : (kSpeeds[sSpeedIndex] - 1);
    if (extra <= 0) {
        return;
    }

    Input* input = &play->state.input[0];
    const u16 realPress = input->press.button;

    for (int i = 0; i < extra; i++) {
        if (!play->state.running || play->csCtx.state == CS_STATE_IDLE) {
            break;
        }

        // The player's own presses belong to the real update; don't let them repeat on every extra step.
        input->press.button = 0;

        if (sSkipping && play->msgCtx.msgMode != MSGMODE_NONE) {
            if (IsChoiceBox(play)) {
                // A question the player has to answer: hand control back instead of guessing.
                sSkipping = false;
                break;
            }
            if ((i & 1) == 0) {
                input->press.button |= BTN_A; // page through dialogue
            }
        }

        Play_Update(play);
    }

    input->press.button = realPress;
}

namespace {
struct Btn {
    ImVec2 pos;
    ImVec2 size;
    bool Contains(ImVec2 p) const {
        return p.x >= pos.x && p.x <= pos.x + size.x && p.y >= pos.y && p.y <= pos.y + size.y;
    }
};

void DrawButton(ImDrawList* dl, ImFont* font, const Btn& b, const char* text, ImU32 fill, float s) {
    ImVec2 br(b.pos.x + b.size.x, b.pos.y + b.size.y);
    dl->AddRectFilled(b.pos, br, fill, 14.0f * s);
    dl->AddRect(b.pos, br, IM_COL32(255, 255, 255, 200), 14.0f * s, 0, 3.0f * s);
    float px = 34.0f * s;
    ImVec2 ts = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    const float room = b.size.x - 24.0f * s;
    if (ts.x > room && ts.x > 0.0f) { // shrink long labels to fit the button
        px *= room / ts.x;
        ts = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    }
    dl->AddText(font, px, ImVec2(b.pos.x + (b.size.x - ts.x) * 0.5f, b.pos.y + (b.size.y - ts.y) * 0.5f),
                IM_COL32(255, 255, 255, 255), text);
}
} // namespace

void CutsceneControlWindow::Draw() {
    if (!Enabled() || !CutsceneActive(gPlayState) || MenuIsOpen()) {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x;
    const float H = io.DisplaySize.y;
    const float s = H / 1080.0f;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(W, H));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##CutsceneControl", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = (OTRGlobals::Instance != nullptr && OTRGlobals::Instance->fontStandardLargest != nullptr)
                       ? OTRGlobals::Instance->fontStandardLargest
                       : ImGui::GetFont();

    // Taps come from the Android layer (screen heights from the centre / from the top); the touch controls keep working.
    TouchMenu_MarkPauseActive();
    bool hasTap = false;
    ImVec2 tap(0, 0);
    float hx, hy;
    if (TouchMenu_ConsumeTap(&hx, &hy)) {
        hasTap = true;
        tap = ImVec2(W * 0.5f + hx * H, hy * H);
    }
#ifndef __ANDROID__
    else if (ImGui::IsMouseClicked(0)) {
        hasTap = true;
        tap = io.MousePos;
    }
#endif

    const float margin = 36.0f * s;
    const ImVec2 size(250.0f * s, 96.0f * s);
    Btn skipBtn{ ImVec2(W - margin - size.x, margin), size };
    Btn ffBtn{ ImVec2(skipBtn.pos.x - 18.0f * s - size.x, margin), size };

    // The eye button hides the touch controls; FAST / SKIP go away with them.
    const bool buttonsHidden = TouchHud_RegularHudVisible() != 0;

    if (hasTap) {
        if (!buttonsHidden && skipBtn.Contains(tap)) {
            sSkipping = !sSkipping;
        } else if (!buttonsHidden && ffBtn.Contains(tap)) {
            sSkipping = false;
            sSpeedIndex = (sSpeedIndex + 1) % (int)(sizeof(kSpeeds) / sizeof(kSpeeds[0]));
        } else {
            sTapAdvance.store(true); // anywhere else on the screen = A
        }
    }

    char ffText[48];
    if (gThaiMode) {
        snprintf(ffText, sizeof(ffText), "เร่ง >> x%d", kSpeeds[sSpeedIndex]);
    } else {
        snprintf(ffText, sizeof(ffText), "FAST >> x%d", kSpeeds[sSpeedIndex]);
    }
    const char* skipText = sSkipping ? (gThaiMode ? "กำลังข้าม..." : "SKIPPING...") : (gThaiMode ? "ข้าม" : "SKIP");

    if (!buttonsHidden) {
        DrawButton(dl, font, ffBtn, ffText, sSpeedIndex > 0 ? IM_COL32(40, 130, 220, 220) : IM_COL32(30, 30, 40, 200),
                   s);
        DrawButton(dl, font, skipBtn, skipText, sSkipping ? IM_COL32(200, 120, 20, 230) : IM_COL32(30, 30, 40, 200),
                   s);
    }

    ImGui::End();
    ImGui::PopStyleVar(3);
}
