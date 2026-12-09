#include "TouchSceneSelect.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include "DebugWarpThai.h"
#include "soh/Enhancements/TouchMenu/TouchMenu.h"
#include "soh/OTRGlobals.h"
#include "soh/ResourceManagerHelpers.h"

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
extern uint8_t gThaiMode;
}

namespace {

// ---------------------------------------------------------------------------------------------------------------------
// State shared between the game thread (Select_Main) and the ImGui thread (the window below)
// ---------------------------------------------------------------------------------------------------------------------

struct Snapshot {
    bool valid = false;
    bool loading = false;
    const BetterSceneSelectEntry* scenes = nullptr; // static table, never freed
    int count = 0;
    int current = 0;
    int pageDown = 0;
    bool night = false;
    bool adult = false;
    bool mqOn = false;
    bool canMQ = false;       // the selected entrance can be MQ
    bool mqToggleable = false; // both quests are installed
};

std::mutex sMutex;
Snapshot sSnap;
std::deque<TouchSceneSelectRequest> sRequests;

void PostRequest(const TouchSceneSelectRequest& r) {
    std::lock_guard<std::mutex> lock(sMutex);
    if (sRequests.size() < 16) {
        sRequests.push_back(r);
    }
}

TouchSceneSelectRequest EmptyRequest() {
    TouchSceneSelectRequest r;
    r.scene = -1;
    r.entrance = -1;
    r.go = r.toggleAge = r.toggleTime = r.toggleMQ = false;
    return r;
}

// ---------------------------------------------------------------------------------------------------------------------
// Language
// ---------------------------------------------------------------------------------------------------------------------

enum Lang { LANG_EN = 0, LANG_DE, LANG_FR, LANG_TH, LANG_COUNT };

// "Debug Warp Screen Translation" on -> follow the game language (Thai included). Off -> English, like the text screen.
Lang CurrentLang() {
    if (!CVarGetInteger(CVAR_DEVELOPER_TOOLS("DebugWarpScreenTranslation"), 1)) {
        return LANG_EN;
    }
    if (gThaiMode) {
        return LANG_TH;
    }
    switch (gSaveContext.language) {
        case LANGUAGE_GER:
            return LANG_DE;
        case LANGUAGE_FRA:
            return LANG_FR;
        default: // English, and Japanese (the kana of the stock screen cannot be drawn here)
            return LANG_EN;
    }
}

enum Label {
    LBL_TITLE,
    LBL_ENTRANCE,
    LBL_DAY,
    LBL_NIGHT,
    LBL_ADULT,
    LBL_CHILD,
    LBL_GO,
    LBL_MQ_ON,
    LBL_MQ_OFF,
    LBL_COUNT
};

const char* const kLabels[LBL_COUNT][LANG_COUNT] = {
    /* TITLE    */ { "Scene Selection", "Szenenauswahl", "Selection de Scene", "เลือกฉาก" },
    /* ENTRANCE */ { "Entrance", "Eingang", "Entree", "ทางเข้า" },
    /* DAY      */ { "Day", "Tag", "Jour", "กลางวัน" },
    /* NIGHT    */ { "Night", "Nacht", "Nuit", "กลางคืน" },
    /* ADULT    */ { "Adult", "Erwachsener", "Adulte", "ผู้ใหญ่" },
    /* CHILD    */ { "Child", "Kind", "Enfant", "เด็ก" },
    /* GO       */ { "GO", "LOS", "ALLER", "ไปเลย" },
    /* MQ ON    */ { "MQ: ON", "MQ: AN", "MQ: ACTIVE", "MQ: เปิด" },
    /* MQ OFF   */ { "MQ: OFF", "MQ: AUS", "MQ: DESACTIVE", "MQ: ปิด" },
};

const char* Lbl(Label l, Lang lang) {
    return kLabels[l][lang];
}

// Name for the list. Thai is looked up in DebugWarpThai.cpp (and cached); the other languages use the name stored in
// the table. The scene names carry a leading space so the numbers line up in the text list - trimmed here.
std::string TrimSpaces(const char* s) {
    if (s == nullptr) {
        return "**Null**";
    }
    while (*s == ' ') {
        s++;
    }
    return s;
}

const std::string& SceneName(const BetterSceneSelectEntry& e, Lang lang) {
    static std::unordered_map<const void*, std::string> cache[LANG_COUNT];
    auto& c = cache[lang];
    auto found = c.find(&e);
    if (found != c.end()) {
        return found->second;
    }
    std::string name;
    switch (lang) {
        case LANG_TH:
            name = DebugWarpThai_Scene(TrimSpaces(e.englishName));
            break;
        case LANG_DE:
            name = TrimSpaces(e.germanName);
            break;
        case LANG_FR:
            name = TrimSpaces(e.frenchName);
            break;
        default:
            name = TrimSpaces(e.englishName);
            break;
    }
    return c.emplace(&e, name).first->second;
}

const std::string& EntranceName(const BetterSceneSelectEntrancePair& e, Lang lang) {
    static std::unordered_map<const void*, std::string> cache[LANG_COUNT];
    auto& c = cache[lang];
    auto found = c.find(&e);
    if (found != c.end()) {
        return found->second;
    }
    std::string name;
    switch (lang) {
        case LANG_TH:
            name = DebugWarpThai_Entrance(TrimSpaces(e.englishName));
            break;
        case LANG_DE:
            name = TrimSpaces(e.germanName);
            break;
        case LANG_FR:
            name = TrimSpaces(e.frenchName);
            break;
        default:
            name = TrimSpaces(e.englishName);
            break;
    }
    return c.emplace(&e, name).first->second;
}

// ---------------------------------------------------------------------------------------------------------------------
// Drawing helpers. Everything is drawn straight onto the window's draw list and hit-tested against the tap position,
// so the screen works with the tap events the Android layer forwards (they carry no drag).
// ---------------------------------------------------------------------------------------------------------------------

struct Ui {
    ImDrawList* dl;
    ImFont* font;
    float s;        // pixels per reference pixel (screen height / 1080)
    bool hasTap;    // a tap arrived this frame and nobody has taken it yet
    ImVec2 tap;
};

float S(const Ui& ui, float v) {
    return v * ui.s;
}

bool TakeTap(Ui& ui, const ImVec2& pos, const ImVec2& size) {
    if (!ui.hasTap) {
        return false;
    }
    if (ui.tap.x >= pos.x && ui.tap.x < pos.x + size.x && ui.tap.y >= pos.y && ui.tap.y < pos.y + size.y) {
        ui.hasTap = false;
        return true;
    }
    return false;
}

// Text that shrinks to fit the box instead of running out of it.
void DrawLabel(Ui& ui, const ImVec2& pos, const ImVec2& size, const char* text, float fontPx, ImU32 col, bool center,
              float pad) {
    float px = S(ui, fontPx);
    ImVec2 ts = ui.font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    float room = size.x - 2.0f * pad;
    if (ts.x > room && ts.x > 0.0f) {
        px *= room / ts.x;
        ts = ui.font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    }
    float x = center ? pos.x + (size.x - ts.x) * 0.5f : pos.x + pad;
    float y = pos.y + (size.y - ts.y) * 0.5f;
    ui.dl->AddText(ui.font, px, ImVec2(x, y), col, text);
}

bool DrawButton(Ui& ui, const ImVec2& pos, const ImVec2& size, const char* text, ImU32 bg, ImU32 fg, float fontPx,
                bool enabled = true) {
    float r = S(ui, 10.0f);
    ui.dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), enabled ? bg : IM_COL32(40, 40, 46, 255), r);
    DrawLabel(ui, pos, size, text, fontPx, enabled ? fg : IM_COL32(120, 120, 130, 255), true, S(ui, 10.0f));
    return enabled && TakeTap(ui, pos, size);
}

// A scrollable list of rows. Returns the tapped row or -1. Scrolling is done with the arrow bars (taps only).
struct ListState {
    int scroll = 0;
    int lastSelected = -1;
    int lastKey = -1; // changes when the list content changes (another scene -> another entrance list)
};

int DrawList(Ui& ui, ListState& st, int key, const ImVec2& pos, float width, int visibleRows, float rowH,
             float arrowH, int count, int selected, const std::function<const char*(int)>& label) {
    int result = -1;
    float gap = S(ui, 6.0f);
    visibleRows = std::max(1, visibleRows);
    int maxScroll = std::max(0, count - visibleRows);

    if (st.lastKey != key) {
        st.lastKey = key;
        st.scroll = 0;
        st.lastSelected = -1;
    }
    // Keep the selection on screen when it changed from somewhere else (controller, new scene, ...)
    if (selected != st.lastSelected) {
        st.lastSelected = selected;
        if (selected >= 0 && (selected < st.scroll || selected >= st.scroll + visibleRows)) {
            st.scroll = selected - visibleRows / 2;
        }
    }
    st.scroll = std::max(0, std::min(st.scroll, maxScroll));

    int step = std::max(1, visibleRows - 1);
    ImVec2 arrowSize(width, S(ui, arrowH));
    ImVec2 upPos = pos;
    bool canUp = st.scroll > 0;
    bool canDown = st.scroll < maxScroll;

    ImU32 arrowBg = IM_COL32(52, 52, 70, 255);
    ImU32 arrowFg = IM_COL32(230, 230, 240, 255);

    // up arrow bar
    {
        ui.dl->AddRectFilled(upPos, ImVec2(upPos.x + arrowSize.x, upPos.y + arrowSize.y),
                             canUp ? arrowBg : IM_COL32(30, 30, 36, 255), S(ui, 10.0f));
        float cx = upPos.x + arrowSize.x * 0.5f, cy = upPos.y + arrowSize.y * 0.5f, t = arrowSize.y * 0.26f;
        ui.dl->AddTriangleFilled(ImVec2(cx, cy - t), ImVec2(cx - t * 1.5f, cy + t), ImVec2(cx + t * 1.5f, cy + t),
                                 canUp ? arrowFg : IM_COL32(80, 80, 90, 255));
        if (TakeTap(ui, upPos, arrowSize) && canUp) {
            st.scroll = std::max(0, st.scroll - step);
        }
    }

    float rowsTop = upPos.y + arrowSize.y + gap;
    for (int i = 0; i < visibleRows; i++) {
        int idx = st.scroll + i;
        if (idx >= count) {
            break;
        }
        ImVec2 rp(pos.x, rowsTop + i * (S(ui, rowH) + gap));
        ImVec2 rs(width, S(ui, rowH));
        bool sel = idx == selected;
        ui.dl->AddRectFilled(rp, ImVec2(rp.x + rs.x, rp.y + rs.y), sel ? IM_COL32(190, 45, 45, 255) : IM_COL32(30, 30, 40, 255),
                             S(ui, 10.0f));
        DrawLabel(ui, rp, rs, label(idx), 34.0f, sel ? IM_COL32(255, 255, 255, 255) : IM_COL32(205, 205, 215, 255), false,
                 S(ui, 16.0f));
        if (TakeTap(ui, rp, rs)) {
            result = idx;
        }
    }

    // scroll position marker on the right edge
    if (count > visibleRows) {
        float trackTop = rowsTop;
        float trackH = visibleRows * (S(ui, rowH) + gap) - gap;
        float thumbH = std::max(S(ui, 30.0f), trackH * visibleRows / count);
        float thumbY = trackTop + (trackH - thumbH) * (maxScroll > 0 ? (float)st.scroll / maxScroll : 0.0f);
        float x = pos.x + width - S(ui, 6.0f);
        ui.dl->AddRectFilled(ImVec2(x, thumbY), ImVec2(x + S(ui, 4.0f), thumbY + thumbH), IM_COL32(255, 255, 255, 70),
                             S(ui, 2.0f));
    }

    // down arrow bar
    {
        ImVec2 downPos(pos.x, rowsTop + visibleRows * (S(ui, rowH) + gap));
        ui.dl->AddRectFilled(downPos, ImVec2(downPos.x + arrowSize.x, downPos.y + arrowSize.y),
                             canDown ? arrowBg : IM_COL32(30, 30, 36, 255), S(ui, 10.0f));
        float cx = downPos.x + arrowSize.x * 0.5f, cy = downPos.y + arrowSize.y * 0.5f, t = arrowSize.y * 0.26f;
        ui.dl->AddTriangleFilled(ImVec2(cx, cy + t), ImVec2(cx - t * 1.5f, cy - t), ImVec2(cx + t * 1.5f, cy - t),
                                 canDown ? arrowFg : IM_COL32(80, 80, 90, 255));
        if (TakeTap(ui, downPos, arrowSize) && canDown) {
            st.scroll = std::min(maxScroll, st.scroll + step);
        }
    }
    return result;
}

bool MenuIsOpen() {
    auto gui = Ship::Context::GetRawInstance()->GetWindow()->GetGui();
    return gui != nullptr && gui->GetMenuOrMenubarVisible();
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Bridge used by z_select.c
// ---------------------------------------------------------------------------------------------------------------------

extern "C" bool TouchSceneSelect_IsEnabled(void) {
#ifdef __ANDROID__
    const int def = 1;
#else
    const int def = 0;
#endif
    return CVarGetInteger(CVAR_DEVELOPER_TOOLS("TouchDebugWarpScreen"), def) != 0;
}

extern "C" void TouchSceneSelect_Publish(struct SelectContext* ctxIn) {
    SelectContext* ctx = ctxIn;
    std::lock_guard<std::mutex> lock(sMutex);
    Snapshot s;
    if (ctx != nullptr && ctx->isBetterWarp && ctx->betterScenes != nullptr && ctx->count > 0 &&
        ctx->currentScene >= 0 && ctx->currentScene < ctx->count) {
        const BetterSceneSelectEntry& scene = ctx->betterScenes[ctx->currentScene];
        int page = ctx->pageDownIndex;
        if (page < 0 || page >= scene.entranceCount) {
            page = 0;
        }
        s.valid = true;
        s.loading = !ctx->state.running;
        s.scenes = ctx->betterScenes;
        s.count = ctx->count;
        s.current = ctx->currentScene;
        s.pageDown = page;
        s.night = gSaveContext.dayTime > 0xC000 || gSaveContext.dayTime < 0x4555;
        s.adult = gSaveContext.linkAge == 0;
        s.mqOn = ctx->opt != 0;
        s.canMQ = scene.entrancePairs[page].canBeMQ != 0;
        s.mqToggleable = ResourceMgr_GameHasMasterQuest() && ResourceMgr_GameHasOriginal();
    }
    sSnap = s;
}

extern "C" bool TouchSceneSelect_PopRequest(TouchSceneSelectRequest* out) {
    std::lock_guard<std::mutex> lock(sMutex);
    if (sRequests.empty()) {
        return false;
    }
    *out = sRequests.front();
    sRequests.pop_front();
    return true;
}

extern "C" void TouchSceneSelect_Clear(void) {
    std::lock_guard<std::mutex> lock(sMutex);
    sSnap = Snapshot();
    sRequests.clear();
}

// ---------------------------------------------------------------------------------------------------------------------
// The window
// ---------------------------------------------------------------------------------------------------------------------

void TouchSceneSelectWindow::Draw() {
    Snapshot snap;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        snap = sSnap;
    }
    if (!snap.valid || snap.loading || !TouchSceneSelect_IsEnabled()) {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x;
    const float H = io.DisplaySize.y;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(W, H));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##TouchSceneSelect", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);

    Ui ui;
    ui.dl = ImGui::GetWindowDrawList();
    ui.font = (OTRGlobals::Instance != nullptr && OTRGlobals::Instance->fontStandardLargest != nullptr)
                  ? OTRGlobals::Instance->fontStandardLargest
                  : ImGui::GetFont();
    ui.s = H / 1080.0f;
    ui.hasTap = false;
    ui.tap = ImVec2(0, 0);

    // Taps come from the Android layer (screen heights from the centre / from the top). While the port menu is open
    // they belong to the menu, so they are neither asked for nor used.
    bool menuOpen = MenuIsOpen();
    if (!menuOpen) {
        TouchMenu_MarkActive();
        float hx, hy;
        if (TouchMenu_ConsumeTap(&hx, &hy)) {
            ui.hasTap = true;
            ui.tap = ImVec2(W * 0.5f + hx * H, hy * H);
        }
#ifndef __ANDROID__
        else if (ImGui::IsMouseClicked(0)) {
            ui.hasTap = true;
            ui.tap = io.MousePos;
        }
#endif
    }

    Lang lang = CurrentLang();
    const BetterSceneSelectEntry& scene = snap.scenes[snap.current];

    // opaque background
    ui.dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(10, 10, 14, 255));

    // The touch controls sit at the screen edges (stick, D-pad, buttons), so the screen keeps to the middle.
    float left = 0.70f * H;
    float right = W - 0.46f * H;
    if (right - left < 0.95f * H) {
        left = W * 0.5f - 0.5f * H;
        right = W * 0.5f + 0.5f * H;
    }
    float contentW = right - left;
    float gapCols = S(ui, 24.0f);
    float listW = std::floor(contentW * 0.56f);
    float detailX = left + listW + gapCols;
    float detailW = right - detailX;
    float top = S(ui, 14.0f);

    // title
    DrawLabel(ui, ImVec2(left, top), ImVec2(contentW, S(ui, 64.0f)), Lbl(LBL_TITLE, lang), 44.0f,
             IM_COL32(255, 255, 255, 255), false, S(ui, 6.0f));

    // ---- scene list ----
    static ListState sSceneList;
    int sceneTap = DrawList(ui, sSceneList, 0, ImVec2(left, top + S(ui, 70.0f)), listW, 8, 94.0f, 70.0f, snap.count,
                            snap.current, [&](int i) { return SceneName(snap.scenes[i], lang).c_str(); });
    if (sceneTap >= 0 && sceneTap != snap.current) {
        TouchSceneSelectRequest r = EmptyRequest();
        r.scene = sceneTap;
        PostRequest(r);
    }

    // ---- entrances of the selected scene ----
    float y = top + S(ui, 70.0f);
    {
        char head[96];
        std::snprintf(head, sizeof(head), "%s  %d/%d", Lbl(LBL_ENTRANCE, lang), snap.pageDown + 1, (int)scene.entranceCount);
        DrawLabel(ui, ImVec2(detailX, y - S(ui, 4.0f)), ImVec2(detailW, S(ui, 44.0f)), head, 32.0f,
                 IM_COL32(205, 100, 200, 255), false, S(ui, 6.0f));
    }
    static ListState sEntranceList;
    int entranceTap =
        DrawList(ui, sEntranceList, snap.current, ImVec2(detailX, y + S(ui, 44.0f)), detailW, 4, 76.0f, 56.0f,
                 scene.entranceCount, snap.pageDown, [&](int i) { return EntranceName(scene.entrancePairs[i], lang).c_str(); });
    if (entranceTap >= 0 && entranceTap != snap.pageDown) {
        TouchSceneSelectRequest r = EmptyRequest();
        r.entrance = entranceTap;
        PostRequest(r);
    }

    // ---- time of day / age ----
    float rowY = top + S(ui, 70.0f) + S(ui, 44.0f) + S(ui, 56.0f) * 2.0f + 4 * S(ui, 76.0f) + 5 * S(ui, 6.0f) + S(ui, 22.0f);
    float halfW = (detailW - S(ui, 12.0f)) * 0.5f;
    ImVec2 btn(halfW, S(ui, 88.0f));
    {
        bool night = snap.night;
        ImU32 bg = night ? IM_COL32(50, 55, 130, 255) : IM_COL32(200, 150, 30, 255);
        if (DrawButton(ui, ImVec2(detailX, rowY), btn, Lbl(night ? LBL_NIGHT : LBL_DAY, lang), bg,
                       IM_COL32(255, 255, 255, 255), 34.0f)) {
            TouchSceneSelectRequest r = EmptyRequest();
            r.toggleTime = true;
            PostRequest(r);
        }
        bool adult = snap.adult;
        if (DrawButton(ui, ImVec2(detailX + halfW + S(ui, 12.0f), rowY), btn, Lbl(adult ? LBL_ADULT : LBL_CHILD, lang),
                       adult ? IM_COL32(60, 90, 160, 255) : IM_COL32(50, 140, 60, 255), IM_COL32(255, 255, 255, 255),
                       34.0f)) {
            TouchSceneSelectRequest r = EmptyRequest();
            r.toggleAge = true;
            PostRequest(r);
        }
    }

    // ---- MQ (only for entrances that have a Master Quest version) ----
    float mqY = rowY + S(ui, 88.0f) + S(ui, 10.0f);
    if (snap.canMQ) {
        if (DrawButton(ui, ImVec2(detailX, mqY), ImVec2(detailW, S(ui, 70.0f)), Lbl(snap.mqOn ? LBL_MQ_ON : LBL_MQ_OFF, lang),
                       snap.mqOn ? IM_COL32(0, 120, 160, 255) : IM_COL32(50, 50, 62, 255), IM_COL32(255, 255, 255, 255),
                       32.0f, snap.mqToggleable)) {
            TouchSceneSelectRequest r = EmptyRequest();
            r.toggleMQ = true;
            PostRequest(r);
        }
    }

    // ---- GO (bottom aligned with the scene list) ----
    float goH = S(ui, 200.0f);
    float goY = top + S(ui, 70.0f) + S(ui, 946.0f) - goH;
    if (DrawButton(ui, ImVec2(detailX, goY), ImVec2(detailW, goH), Lbl(LBL_GO, lang), IM_COL32(35, 150, 70, 255),
                   IM_COL32(255, 255, 255, 255), 46.0f)) {
        TouchSceneSelectRequest r = EmptyRequest();
        r.go = true;
        PostRequest(r);
    }

    ImGui::End();
    ImGui::PopStyleVar(3);
}
