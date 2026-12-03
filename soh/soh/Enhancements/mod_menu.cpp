#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include <ship/utils/StringHelper.h>
#include <ship/Context.h>
#include <imgui_internal.h> // ClearActiveID, used by the touch scrolling below

#include "mod_menu.h"
#ifdef __ANDROID__
#include <jni.h>
#include <SDL2/SDL.h>
#endif
#include "soh/resource/type/Skeleton.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/audio/OotrsArchive.h"
#include "soh/OTRGlobals.h"
#include "soh/util.h"
#include "soh/SohGui/MenuTypes.h"
#include "soh/SohGui/SohMenu.h"
#include "soh/SohGui/SohGui.hpp"
#include "soh/SohGui/UIWidgets.hpp"
#include "soh/SohGui/ThaiText.h"

extern "C" {
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "z64.h"
}
extern "C" PlayState* gPlayState;

std::vector<std::string> enabledModFiles;
std::vector<std::string> disabledModFiles;
std::vector<std::string> unsupportedFiles;
std::map<std::string, std::filesystem::path> filePaths;
extern bool editing; // defined further down

// On a phone the mouse-style box select and drag-and-drop would swallow the finger that should scroll the list.
static bool TouchModUI() {
#ifdef __ANDROID__
    return true;
#else
    return false;
#endif
}

static ImVec2 ModArrowSize() {
    return TouchModUI() ? ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()) : ImVec2(25, 25);
}

// THAI: drag a finger up/down inside the mod list to scroll it. (The helper in Menu.cpp only covers the outer window,
// not this nested list.) A mostly vertical drag scrolls and cancels the widget under the finger; a mostly horizontal
// drag is left alone.
static void ModListTouchScroll() {
    if (!TouchModUI()) {
        return;
    }
    static bool tracking = false;
    static int dragMode = 0; // 0 = undecided, 1 = scrolling, 2 = leave to the widgets
    ImGuiIO& io = ImGui::GetIO();
    const float scrollbarLeft = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ImGui::GetStyle().ScrollbarSize;
    if (io.MouseClicked[0] && io.MousePos.x < scrollbarLeft &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        tracking = true;
        dragMode = 0;
    }
    if (!tracking) {
        return;
    }
    if (!io.MouseDown[0]) {
        tracking = false;
        dragMode = 0;
        return;
    }
    if (dragMode == 0) {
        ImVec2 d = ImGui::GetMouseDragDelta(0, 0.0f);
        if (fabsf(d.x) + fabsf(d.y) < 10.0f) {
            return;
        }
        dragMode = fabsf(d.y) > fabsf(d.x) ? 1 : 2;
        if (dragMode == 1) {
            ImGui::ClearActiveID(); // do not "click" the checkbox or button the finger started on
        }
    }
    if (dragMode == 1) {
        ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
    }
}

static int dragSourceIndex = -1;
static std::set<std::string> selectedEnabledModFiles;
static int lastSelectedModIndex = -1;
static bool boxSelectingMods = false;
static ImVec2 boxSelectStart;

struct ModRowBounds {
    std::string file;
    size_t index;
    ImVec2 min;
    ImVec2 max;
};

static std::vector<ModRowBounds> modRowBounds;

bool PointInRow(const ImVec2& point, const ModRowBounds& row) {
    return point.x >= row.min.x && point.x <= row.max.x && point.y >= row.min.y && point.y <= row.max.y;
}

bool RectIntersectsRow(const ImVec2& min, const ImVec2& max, const ModRowBounds& row) {
    return min.x <= row.max.x && max.x >= row.min.x && min.y <= row.max.y && max.y >= row.min.y;
}

namespace SohGui {
extern std::shared_ptr<SohMenu> mSohMenu;
}

static WidgetInfo enableModsWidget;
static WidgetInfo tabHotkeyWidget;

#define CVAR_ENABLED_MODS_NAME CVAR_SETTING("EnabledMods")
#define CVAR_ENABLED_MODS_DEFAULT ""
#define CVAR_ENABLED_MODS_VALUE CVarGetString(CVAR_ENABLED_MODS_NAME, CVAR_ENABLED_MODS_DEFAULT)
// Mods the user switched off. They stay in the mods folder but are not loaded, and are not switched back on by the
// "new mod found" step below.
#define CVAR_DISABLED_MODS_NAME CVAR_SETTING("DisabledMods")

// "|" was chosen as the separator due to
// it being an invalid character in NTFS
// and being rarely used in ext4
// it is also an ASCII character
// improving portability

// if being an ASCII character is not a requirement,
// other possible candidates include:
// - U+FFFF: non-character
// - any private use character
#define SEPARATOR "|"

void SetEnabledModsCVarValue() {
    std::string s = "";

    for (auto& modPath : enabledModFiles) {
        s += modPath + SEPARATOR;
    }

    // remove trailing separator if present
    if (s.length() != 0) {
        s.pop_back();
    }

    CVarSetString(CVAR_ENABLED_MODS_NAME, s.c_str());

    std::string disabled = "";
    for (auto& modPath : disabledModFiles) {
        disabled += modPath + SEPARATOR;
    }
    if (disabled.length() != 0) {
        disabled.pop_back();
    }
    CVarSetString(CVAR_DISABLED_MODS_NAME, disabled.c_str());
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

void AfterModChange() {
    // disabled mods are always sorted
    std::sort(disabledModFiles.begin(), disabledModFiles.end(), [](const std::string& a, const std::string& b) {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                            [](char c1, char c2) { return std::tolower(c1) < std::tolower(c2); });
    });
}

void ClearSelectedMods() {
    selectedEnabledModFiles.clear();
    lastSelectedModIndex = -1;
}

void SelectOnlyMod(const std::string& file, int index) {
    selectedEnabledModFiles.clear();
    selectedEnabledModFiles.insert(file);
    lastSelectedModIndex = index;
}

void HandleModSelection(size_t index, const std::string& file) {
    const ImGuiIO& io = ImGui::GetIO();

    if (io.KeyShift && lastSelectedModIndex >= 0 && lastSelectedModIndex < static_cast<int>(enabledModFiles.size())) {
        const size_t lastIndex = static_cast<size_t>(lastSelectedModIndex);
        const size_t startIndex = std::min(lastIndex, index);
        const size_t endIndex = std::max(lastIndex, index);
        selectedEnabledModFiles.clear();
        for (size_t i = startIndex; i <= endIndex; i++)
            selectedEnabledModFiles.insert(enabledModFiles[i]);
    } else if (io.KeyCtrl) {
        if (selectedEnabledModFiles.erase(file) == 0)
            selectedEnabledModFiles.insert(file);
        lastSelectedModIndex = static_cast<int>(index);
    } else {
        SelectOnlyMod(file, static_cast<int>(index));
    }
}

void UpdateBoxSelection() {
    if (!ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && !boxSelectingMods)
        return;

    ImGuiIO& io = ImGui::GetIO();
    if (!boxSelectingMods && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        !std::any_of(modRowBounds.begin(), modRowBounds.end(),
                     [&](const ModRowBounds& row) { return PointInRow(io.MousePos, row); })) {
        boxSelectingMods = true;
        boxSelectStart = io.MousePos;
        selectedEnabledModFiles.clear();
    }

    if (!boxSelectingMods)
        return;

    ImVec2 selectionMin(std::min(boxSelectStart.x, io.MousePos.x), std::min(boxSelectStart.y, io.MousePos.y));
    ImVec2 selectionMax(std::max(boxSelectStart.x, io.MousePos.x), std::max(boxSelectStart.y, io.MousePos.y));

    selectedEnabledModFiles.clear();
    for (const auto& row : modRowBounds)
        if (RectIntersectsRow(selectionMin, selectionMax, row)) {
            selectedEnabledModFiles.insert(row.file);
            lastSelectedModIndex = static_cast<int>(row.index);
        }

    ImGui::GetWindowDrawList()->AddRectFilled(selectionMin, selectionMax, IM_COL32(80, 145, 220, 35));
    ImGui::GetWindowDrawList()->AddRect(selectionMin, selectionMax, IM_COL32(80, 145, 220, 180));
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        boxSelectingMods = false;
}

void MoveSelectedModsToInsertionIndex(size_t insertionIndex) {
    if (dragSourceIndex < 0 || dragSourceIndex >= static_cast<int>(enabledModFiles.size()))
        return;

    insertionIndex = std::min(insertionIndex, enabledModFiles.size());

    if (!selectedEnabledModFiles.contains(enabledModFiles[dragSourceIndex]))
        SelectOnlyMod(enabledModFiles[dragSourceIndex], dragSourceIndex);

    std::vector<std::string> movedFiles;
    for (size_t i = enabledModFiles.size(); i-- > 0;) {
        if (selectedEnabledModFiles.contains(enabledModFiles[i])) {
            movedFiles.push_back(enabledModFiles[i]);
            enabledModFiles.erase(enabledModFiles.begin() + i);
            insertionIndex -= i < insertionIndex;
        }
    }

    std::reverse(movedFiles.begin(), movedFiles.end());
    insertionIndex = std::min(insertionIndex, enabledModFiles.size());
    enabledModFiles.insert(enabledModFiles.begin() + insertionIndex, movedFiles.begin(), movedFiles.end());
    lastSelectedModIndex = -1;
}

std::vector<std::string> GetEnabledModsFromCVar() {
    std::string enabledModsCVarValue = CVAR_ENABLED_MODS_VALUE;
    if (enabledModsCVarValue.empty())
        return {};
    return StringHelper::Split(enabledModsCVarValue, SEPARATOR);
}

std::vector<std::string> GetDisabledModsFromCVar() {
    std::string disabledModsCVarValue = CVarGetString(CVAR_DISABLED_MODS_NAME, "");
    if (disabledModsCVarValue.empty())
        return {};
    return StringHelper::Split(disabledModsCVarValue, SEPARATOR);
}

std::vector<std::string>& GetModFiles(bool enabled) {
    return enabled ? enabledModFiles : disabledModFiles;
}

std::shared_ptr<Ship::ArchiveManager> GetArchiveManager() {
    return Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager();
}

bool IsValidExtension(std::string extension) {
    if (
#ifdef INCLUDE_MPQ_SUPPORT
        // .mpq doesn't make sense to support because all tools to make such mods output OTR
        StringHelper::IEquals(extension, ".otr") /*|| StringHelper::IEquals(extension, ".mpq")*/ ||
#endif
        // .zip needs to be excluded because mods are most often distributed in zip archives
        // and thus could contain .otr/o2r files
        StringHelper::IEquals(extension, ".o2r") /*|| StringHelper::IEquals(extension, ".zip")*/) {
        return true;
    }
    return false;
}

bool IsOotrsExtension(std::string extension) {
    return StringHelper::IEquals(extension, ".ootrs");
}

void UpdateModFiles(bool init = false, bool reset = false) {
    if (init || reset) {
        enabledModFiles.clear();
        enabledModFiles = GetEnabledModsFromCVar();
        ClearSelectedMods();
    }
    disabledModFiles.clear();
    unsupportedFiles.clear();
    filePaths.clear();
    bool changed = false;
    const std::vector<std::string> persistedDisabled = GetDisabledModsFromCVar();
    std::string modsPath = Ship::Context::LocateFileAcrossAppDirs("mods", appShortName);
    std::map<std::string, std::string> tempMods;
    std::vector<std::filesystem::path> ootrsFiles;
    if (modsPath.length() > 0 && std::filesystem::exists(modsPath)) {
        std::vector<std::filesystem::path> enabledFiles;
        if (std::filesystem::is_directory(modsPath)) {
            for (const std::filesystem::directory_entry& p : std::filesystem::recursive_directory_iterator(
                     modsPath, std::filesystem::directory_options::follow_directory_symlink)) {
                if (p.is_directory()) {
                    continue;
                }
                std::string filename =
                    p.path().filename().generic_string().substr(0, p.path().filename().generic_string().rfind("."));
                std::string extension = p.path().extension().generic_string();
                if (IsOotrsExtension(extension)) {
                    ootrsFiles.push_back(p.path());
                    continue;
                }
                if (!IsValidExtension(extension)) {
                    continue;
                }
                bool enabled = SohUtils::Contains(filename, enabledModFiles);
                bool userDisabled = !enabled && SohUtils::Contains(filename, persistedDisabled);
                if (userDisabled) {
                    if (!SohUtils::Contains(filename, disabledModFiles)) {
                        disabledModFiles.push_back(filename);
                    }
                } else if (!enabled) {
                    tempMods.emplace(p.path().lexically_normal().generic_string(), filename);
                }
                filePaths.emplace(filename, p.path());
            }
            if (tempMods.size() > 0) {
                changed = true;
                for (auto [path, name] : tempMods) {
                    enabledModFiles.push_back(name);
                }
                tempMods.clear();
            }
            if (init) {
                std::vector<std::string> enabledTemp(enabledModFiles);
                for (std::string mod : enabledTemp) {
                    if (filePaths.contains(mod)) {
                        GetArchiveManager()->AddArchive(filePaths.at(mod).generic_string());
                    } else {
                        enabledModFiles.erase(std::find(enabledModFiles.begin(), enabledModFiles.end(), mod));
                        changed = true;
                    }
                }
                std::sort(ootrsFiles.begin(), ootrsFiles.end());
                SOH::MountOotrsArchives(ootrsFiles);
            }
        }
        if (changed) {
            SetEnabledModsCVarValue();
        }
    }
    AfterModChange();
}

extern "C" void gfx_texture_cache_clear();

void EnableMod(std::string file) {
    disabledModFiles.erase(std::find(disabledModFiles.begin(), disabledModFiles.end(), file));
    enabledModFiles.insert(enabledModFiles.begin(), file);

    // TODO: runtime changes
    // GetArchiveManager()->AddArchive(file);
    ClearSelectedMods();
    AfterModChange();
}

void DisableMod(std::string file) {
    enabledModFiles.erase(std::find(enabledModFiles.begin(), enabledModFiles.end(), file));
    disabledModFiles.insert(disabledModFiles.begin(), file);

    // TODO: runtime changes
    // GetArchiveManager()->RemoveArchive(file);
    ClearSelectedMods();
    AfterModChange();
}

// THAI: swapping mods while actors/skeletons are alive crashes the game (they point into resource data).
// So Apply Now only reloads the current area; the actual swap runs at scene teardown (see game.c).
static bool sModApplyPending = false;

static void RemountMods() {
    auto resMgr = Ship::Context::GetRawInstance()->GetResourceManager();
    auto archiveMgr = resMgr->GetArchiveManager();

    // clear everything cached while the old mods are still visible in the virtual filesystem
    resMgr->UnloadResources("*");
    gfx_texture_cache_clear();

    auto normalize = [](const std::string& p) { return std::filesystem::path(p).lexically_normal().generic_string(); };
    std::set<std::string> modPaths;
    for (auto& [name, path] : filePaths) {
        modPaths.insert(normalize(path.generic_string()));
    }
    auto current = archiveMgr->GetArchives();
    auto kept = std::make_shared<std::vector<std::shared_ptr<Ship::Archive>>>();
    for (auto& a : *current) {
        if (!modPaths.contains(normalize(a->GetPath()))) {
            kept->push_back(a);
        }
    }
    archiveMgr->SetArchives(kept);

    for (const auto& mod : enabledModFiles) {
        auto it = filePaths.find(mod);
        if (it != filePaths.end()) {
            archiveMgr->AddArchive(it->second.generic_string());
        }
    }

    resMgr->UnloadResources("alt/*");
    gfx_texture_cache_clear();
}

extern "C" void ModMenu_ApplyPendingMods() {
    if (!sModApplyPending) {
        return;
    }
    sModApplyPending = false;
    RemountMods();
}

void ApplyModsNow() {
    sModApplyPending = true;
    if (gPlayState == NULL) {
        ModMenu_ApplyPendingMods();
        return;
    }
    gPlayState->nextEntranceIndex = gSaveContext.entranceIndex;
    gPlayState->transitionTrigger = TRANS_TRIGGER_START;
    gPlayState->transitionType = TRANS_TYPE_FADE_BLACK;
    gSaveContext.nextTransitionType = TRANS_TYPE_FADE_BLACK;
}

// THAI: relaunch the app so a changed mod list takes effect (hot-swapping archives crashes the renderer).
static void RestartApp() {
#ifdef __ANDROID__
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        Ship::Context::GetRawInstance()->GetWindow()->Close();
        return;
    }
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getPM = env->GetMethodID(actCls, "getPackageManager", "()Landroid/content/pm/PackageManager;");
    jmethodID getPkg = env->GetMethodID(actCls, "getPackageName", "()Ljava/lang/String;");
    jobject pm = env->CallObjectMethod(activity, getPM);
    jstring pkg = (jstring)env->CallObjectMethod(activity, getPkg);
    jclass pmCls = env->GetObjectClass(pm);
    jmethodID getLaunch = env->GetMethodID(pmCls, "getLaunchIntentForPackage",
                                           "(Ljava/lang/String;)Landroid/content/Intent;");
    jobject intent = env->CallObjectMethod(pm, getLaunch, pkg);
    if (intent == nullptr) {
        Ship::Context::GetRawInstance()->GetWindow()->Close();
        return;
    }
    jclass intentCls = env->GetObjectClass(intent);
    jmethodID addFlags = env->GetMethodID(intentCls, "addFlags", "(I)Landroid/content/Intent;");
    env->CallObjectMethod(intent, addFlags, (jint)(0x10000000 | 0x00008000)); // NEW_TASK | CLEAR_TASK
    jmethodID startAct = env->GetMethodID(actCls, "startActivity", "(Landroid/content/Intent;)V");
    env->CallVoidMethod(activity, startAct, intent);
    exit(0);
#else
    Ship::Context::GetRawInstance()->GetWindow()->Close();
#endif
}

void HandleModDropBoundaries() {
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    if (modRowBounds.empty() || payload == nullptr || !payload->IsDataType("DragMove"))
        return;

    ImVec2 mousePos = ImGui::GetIO().MousePos;
    float hitPadding = std::max(4.0f, ImGui::GetTextLineHeightWithSpacing() * 0.35f);
    float lineStartX = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMin().x;
    float lineEndX = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    int hoveredInsertionIndex = -1;
    float hoveredLineY = 0.0f;

    auto testBoundary = [&](size_t insertionIndex, float lineY) {
        if (mousePos.x < lineStartX || mousePos.x > lineEndX || mousePos.y < lineY - hitPadding ||
            mousePos.y > lineY + hitPadding) {
            return;
        }

        hoveredInsertionIndex = static_cast<int>(insertionIndex);
        hoveredLineY = lineY;
    };

    testBoundary(modRowBounds.front().index + 1, modRowBounds.front().min.y);
    for (size_t i = 0; i + 1 < modRowBounds.size(); i++)
        testBoundary(modRowBounds[i].index, (modRowBounds[i].max.y + modRowBounds[i + 1].min.y) * 0.5f);
    testBoundary(modRowBounds.back().index, modRowBounds.back().max.y);

    if (hoveredInsertionIndex == -1)
        return;

    ImGui::GetWindowDrawList()->AddLine(ImVec2(lineStartX, hoveredLineY), ImVec2(lineEndX, hoveredLineY),
                                        IM_COL32(255, 211, 96, 255), 2.0f);
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        IM_ASSERT(payload->DataSize == sizeof(int));
        dragSourceIndex = *(const int*)payload->Data;
        MoveSelectedModsToInsertionIndex(static_cast<size_t>(hoveredInsertionIndex));
        dragSourceIndex = -1;
        AfterModChange();
    }
}

void DrawMods(bool enabled) {
    std::vector<std::string>& selectedModFiles = GetModFiles(enabled);
    if (selectedModFiles.empty()) {
        return;
    }

    bool madeAnyChange = false;
    int switchFromIndex = -1;
    int switchToIndex = -1;

    // Toggled by the checkbox in a row; applied after the loop because it changes the lists being drawn.
    std::string toggleFile;
    bool toggleToEnabled = false;

    if (enabled) {
        if (editing && !TouchModUI()) {
            UpdateBoxSelection();
        }
        modRowBounds.clear();
    }

    for (size_t i = selectedModFiles.size() - 1; i != SIZE_MAX; i--) {
        std::string file = selectedModFiles[i];
        if (enabled) {
            ImGui::BeginGroup();
        }
        {
            // Switch this one mod on or off (works without pressing Edit first; Edit mode starts by itself).
            bool on = enabled;
            ImGui::PushID(file.c_str());
            if (ImGui::Checkbox("##modOn", &on)) {
                toggleFile = file;
                toggleToEnabled = on;
            }
            ImGui::PopID();
            ImGui::SameLine();
        }
        // if (UIWidgets::StateButton((file + "_left_right").c_str(), enabled ? ICON_FA_ARROW_RIGHT :
        // ICON_FA_ARROW_LEFT,
        //                            ImVec2(25, 25), UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
        //     if (enabled) {
        //         DisableMod(file);
        //     } else {
        //         EnableMod(file);
        //     }
        // }

        // it's not relevant to reorder disabled mods
        if (enabled) {
            ImGui::BeginDisabled(!editing); // arrows and selection only while editing
            // ImGui::SameLine();
            if (i == selectedModFiles.size() - 1) {
                ImGui::BeginDisabled();
            }
            if (UIWidgets::StateButton((file + "_up").c_str(), ICON_FA_ARROW_UP, ModArrowSize(),
                                       UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
                madeAnyChange = true;
                switchFromIndex = static_cast<int>(i);
                switchToIndex = static_cast<int>(i + 1);
            }
            if (i == selectedModFiles.size() - 1) {
                ImGui::EndDisabled();
            }

            ImGui::SameLine();
            if (i == 0) {
                ImGui::BeginDisabled();
            }
            if (UIWidgets::StateButton((file + "_down").c_str(), ICON_FA_ARROW_DOWN, ModArrowSize(),
                                       UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
                madeAnyChange = true;
                switchFromIndex = static_cast<int>(i);
                switchToIndex = static_cast<int>(i - 1);
            }
            if (i == 0) {
                ImGui::EndDisabled();
            }
        }

        ImGui::SameLine();
        std::string displayName = filePaths.at(file).filename().generic_string();
        if (enabled) {
            ImGui::PushID(file.c_str());
            float selectableWidth =
                ImGui::CalcTextSize(displayName.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f;
            if (ImGui::Selectable(displayName.c_str(), selectedEnabledModFiles.contains(file), 0,
                                  ImVec2(selectableWidth, 0.0f)))
                HandleModSelection(i, file);
            ImGui::PopID();
            ImGui::EndDisabled();
        } else {
            ImGui::TextDisabled("%s", displayName.c_str());
        }

        if (enabled) {
            ImGui::EndGroup();
            modRowBounds.push_back({ file, i, ImGui::GetItemRectMin(), ImGui::GetItemRectMax() });
            if (editing && !TouchModUI() && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                int sourceIndex = static_cast<int>(i);
                if (!selectedEnabledModFiles.contains(file))
                    SelectOnlyMod(file, sourceIndex);
                ImGui::SetDragDropPayload("DragMove", &sourceIndex, sizeof(int));
                if (selectedEnabledModFiles.size() == 1) {
                    ImGui::Text(SohGui::T("Move %s"), file.c_str());
                } else {
                    ImGui::Text(SohGui::T("Move %zu mods"), selectedEnabledModFiles.size());
                }
                ImGui::EndDragDropSource();
            }
        }
    }

    if (enabled) {
        HandleModDropBoundaries();
    }

    if (madeAnyChange) {
        std::iter_swap(selectedModFiles.begin() + switchFromIndex, selectedModFiles.begin() + switchToIndex);
        ClearSelectedMods();
        AfterModChange();
    }

    if (!toggleFile.empty()) {
        editing = true; // shows Cancel / Apply & Close; nothing is saved until Apply & Close
        if (toggleToEnabled) {
            EnableMod(toggleFile);
        } else {
            DisableMod(toggleFile);
        }
    }
}

bool editing = false;

void DrawCustomMusicSummary() {
    size_t songCount = SOH::GetOotrsSongCount();
    const std::vector<std::string>& skipped = SOH::GetOotrsSkippedForCustomBank();

    if (songCount == 0 && skipped.empty()) {
        return;
    }

    if (skipped.empty()) {
        ImGui::Text(SohGui::T("Custom Music: %zu song(s) loaded from .ootrs files"), songCount);
        return;
    }

    ImGui::Text(SohGui::T("Custom Music: %zu song(s) loaded from .ootrs files"), songCount);
    ImGui::SameLine();
    ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Yellow), SohGui::T("(%zu skipped)"), skipped.size());
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::Text("%s", SohGui::T("Custom soundbanks are not supported yet:"));
        for (const std::string& file : skipped) {
            ImGui::BulletText("%s", file.c_str());
        }
        ImGui::EndTooltip();
    }
}

void ModMenuWindow::DrawElement() {
    SohGui::mSohMenu->MenuDrawItem(enableModsWidget, THEME_COLOR);
    ImGui::SameLine();
    SohGui::mSohMenu->MenuDrawItem(tabHotkeyWidget, THEME_COLOR);

    // THAI: the notes live in a tooltip so the mod list gets the vertical space.
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32.0f);
        ImGui::TextColored(
            UIWidgets::ColorValues.at(UIWidgets::Colors::Yellow),
            "%s", SohGui::T("Mods are currently not reloaded at runtime. Close and re-open Ship for the changes to take effect.\n"
            "Drag ordering for the enabled list is available.\nMod priority is top to bottom. They override mods listed "
            "below them."));
        ImGui::TextWrapped("%s", SohGui::T("Tick a mod to turn it on, untick to turn it off. Press Apply & Close to save "
                                           "(the game must restart for mods to change)."));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    DrawCustomMusicSummary();

    // if (UIWidgets::Button(
    //         "Update", UIWidgets::ButtonOptions({ { .disabled = editing, .disabledTooltip = "Currently editing..." }
    //         })
    //                       .Size(UIWidgets::Sizes::Inline)
    //                       .Color(THEME_COLOR))) {
    //     UpdateModFiles();
    // }
    // ImGui::SameLine();
    if (UIWidgets::Button(SohGui::T("Edit"),
                          UIWidgets::ButtonOptions({ { .disabled = editing, .disabledTooltip = "Already editing..." } })
                              .Size(UIWidgets::Sizes::Inline)
                              .Color(THEME_COLOR))) {
        editing = true;
    }
    if (editing) {
        ImGui::SameLine();
        if (UIWidgets::Button(SohGui::T("Cancel"), UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            editing = false;
            UpdateModFiles(false, true);
        }
        ImGui::SameLine();
        if (UIWidgets::Button(SohGui::T("Clear List"), UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            SohGui::RegisterPopup("Clear List",
                                  "Clear the current mod list and force a rebuild on next boot.\nClick Apply & Close "
                                  "to save this change.",
                                  "Clear", "Cancel", [&]() {
                                      enabledModFiles.clear();
                                      disabledModFiles.clear();
                                      ClearSelectedMods();
                                      AfterModChange();
                                  });
        }
        ImGui::SameLine();
        if (UIWidgets::Button("Apply & Restart",
                              UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline).Color(THEME_COLOR))) {
            SetEnabledModsCVarValue();
            Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
            editing = false;
            RestartApp();
        }
        ImGui::SameLine();
        if (UIWidgets::Button(SohGui::T("Apply & Close"),
                              UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline).Color(THEME_COLOR))) {
            SohGui::RegisterPopup("Apply & Close",
                                  "Application currently requires a restart. Save the mod info and close SoH?", "Close",
                                  "Cancel", [&]() {
                                      // TODO: runtime changes
                                      SetEnabledModsCVarValue();
                                      // TODO: runtime changes
                                      /*
                                      gfx_texture_cache_clear();
                                      SOH::SkeletonPatcher::ClearSkeletons();
                                      */
                                      Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
                                      Ship::Context::GetRawInstance()->GetWindow()->Close();
                                  });
        }
    }
    if (ImGui::BeginTable("tableMods", 2, ImGuiTableFlags_BordersH | ImGuiTableFlags_BordersV)) {
        ImGui::TableSetupColumn(SohGui::T("Enabled Mods"), ImGuiTableColumnFlags_WidthStretch, 200.0f);
        // ImGui::TableSetupColumn("Disabled Mods", ImGuiTableColumnFlags_WidthStretch, 200.0f);
        ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
        ImGui::TableHeadersRow();
        ImGui::PopItemFlag();
        ImGui::TableNextRow();

        ImGui::TableNextColumn();

        if (ImGui::BeginChild("Enabled Mods", ImVec2(0, -8))) {
            DrawMods(true);
            if (!disabledModFiles.empty()) {
                ImGui::Separator();
                ImGui::TextDisabled("%s", SohGui::T("Disabled Mods"));
                DrawMods(false);
            }
            ModListTouchScroll();

            ImGui::EndChild();
        }

        /*ImGui::TableNextColumn();

        if (ImGui::BeginChild("Disabled Mods", ImVec2(0, -8))) {
            DrawMods(false);

            ImGui::EndChild();
        }*/

        ImGui::EndTable();
    }
}

void ModMenuWindow::InitElement() {
    UpdateModFiles(true);
}

void RegisterModMenuWidgets() {
    enableModsWidget = { .name = SohGui::T("Enable Mods"), .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    enableModsWidget.CVar(CVAR_SETTING("AltAssets"))
        .RaceDisable(false)
        .Options(UIWidgets::CheckboxOptions({ { .disabledTooltip = "Temporarily disabled while editing mods list." } })
                     .Color(THEME_COLOR)
                     .Tooltip("Toggle mods. For graphics mods, this means toggling between default and mod graphics.")
                     .DefaultValue(true))
        .PreFunc([&](WidgetInfo& info) {
            auto options = std::static_pointer_cast<UIWidgets::CheckboxOptions>(info.options);
            options->disabled = editing;
        });
    SohGui::mSohMenu->AddSearchWidget({ enableModsWidget, "Settings", "Mod Menu", "Top", "alternate assets" });

    tabHotkeyWidget = { .name = SohGui::T("Mods Tab Hotkey"), .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    tabHotkeyWidget.CVar(CVAR_SETTING("Mods.AlternateAssetsHotkey"))
        .RaceDisable(false)
        .Options(UIWidgets::CheckboxOptions()
                     .Color(THEME_COLOR)
                     .Tooltip("Allows pressing the Tab key to toggle mods")
                     .DefaultValue(true));
    SohGui::mSohMenu->AddSearchWidget(
        { tabHotkeyWidget, "Settings", "Mod Menu", "Top", "alternate assets tab hotkey" });
}

static RegisterMenuInitFunc menuInitFunc(RegisterModMenuWidgets);
