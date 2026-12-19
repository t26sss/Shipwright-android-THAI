#include "SohMenu.h"
#include "ThaiText.h"
#include "soh/Notification/Notification.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "SohModals.h"
#include "soh/OTRGlobals.h"
#include <soh/GameVersions.h>
#include "soh/ResourceManagerHelpers.h"
#include "UIWidgets.hpp"
#include "soh/Enhancements/controls/SohInputEditorWindow.h"
#include <ship/controller/controldeck/ControlDeck.h>
#include <ship/Context.h>
#include <algorithm>
#include "soh/Enhancements/controls/TouchHudBindings.h"
#include "soh/Enhancements/controls/ControllerHud.h"
#ifdef __ANDROID__
#include <jni.h>
#include <SDL2/SDL.h>
#endif
#if defined(__IOS__)
#include "ios/SOHiCloudSync.h"
#include "ios/SOHNearbySync.h"
#endif
#if defined(__IOS__) && !defined(__TVOS__)
#include "ios/SOHiOSTouchControls.h"
#include "ios/SOHUserFolderSync.h"
#endif
#ifdef __TVOS__
#include "ios/SOHTVOSFileServer.h"
#endif

extern "C" {
#include "include/z64audio.h"
#include "variables.h"
}

namespace SohGui {

extern std::shared_ptr<SohMenu> mSohMenu;
extern std::shared_ptr<SohModalWindow> mModalWindow;
using namespace UIWidgets;

static std::map<int32_t, const char*> imguiScaleOptions = {
    { 0, T("Small") },
    { 1, T("Normal") },
    { 2, T("Large") },
    { 3, T("X-Large") },
};

static const std::map<int32_t, const char*> menuThemeOptions = {
    { UIWidgets::Colors::Red, T("Red") },
    { UIWidgets::Colors::DarkRed, T("Dark Red") },
    { UIWidgets::Colors::Orange, T("Orange") },
    { UIWidgets::Colors::Green, T("Green") },
    { UIWidgets::Colors::DarkGreen, T("Dark Green") },
    { UIWidgets::Colors::LightBlue, T("Light Blue") },
    { UIWidgets::Colors::Blue, T("Blue") },
    { UIWidgets::Colors::DarkBlue, T("Dark Blue") },
    { UIWidgets::Colors::Indigo, T("Indigo") },
    { UIWidgets::Colors::Violet, T("Violet") },
    { UIWidgets::Colors::Purple, T("Purple") },
    { UIWidgets::Colors::Brown, T("Brown") },
    { UIWidgets::Colors::Gray, T("Gray") },
    { UIWidgets::Colors::DarkGray, T("Dark Gray") },
};

static const std::map<int32_t, const char*> textureFilteringMap = {
    { Fast::FILTER_THREE_POINT, T("Three-Point") },
    { Fast::FILTER_LINEAR, T("Linear") },
    { Fast::FILTER_NONE, T("None") },
};

static const std::map<int32_t, const char*> notificationPosition = {
    { 0, T("Top Left") }, { 1, T("Top Right") }, { 2, T("Bottom Left") }, { 3, T("Bottom Right") }, { 4, T("Hidden") },
};

static const std::map<int32_t, const char*> bootSequenceLabels = {
    { BOOTSEQUENCE_DEFAULT, T("Default") },        { BOOTSEQUENCE_AUTHENTIC, T("Authentic") },
    { BOOTSEQUENCE_FILESELECT, T("File Select") }, { BOOTSEQUENCE_DEBUGWARPSCREEN, T("Debug Warp Screen") },
    { BOOTSEQUENCE_WARPPOINT, T("Warp Point") },
};

#if defined(__ANDROID__) || (defined(__IOS__) && !defined(__TVOS__))
static const std::map<int32_t, const char*> touchFaceButtonLayoutMap = {
    { 0, T("ABXY (Nintendo)") },
    { 1, T("BAYX (Xbox)") },
    { 2, T("GC Layout") },
};
#endif

static const std::map<int32_t, const char*> touchGalleryAimButtonMap = {
    { 0, T("B Button") },
    { 1, T("A Button") },
};

extern "C" {
int Player_TouchHeldLastIndex(void);
void Player_TouchHeldAdjLoad(int idx);
void Player_TouchHeldAdjStore(int idx);
void Player_TouchHeldAdjReset(int idx);
}

// THAI (temporary tuning tool): items drawn in Link's hand, same order as sTouchHeldGids in z_player_lib.c
static const std::map<int32_t, const char*> touchHeldItemMap = {
    { 0, T("Deku Nut") },          { 1, T("Magic Bean") },        { 2, T("Lens of Truth") },
    { 3, T("Din's Fire") },        { 4, T("Farore's Wind") },     { 5, T("Nayru's Love") },
    { 6, T("Zelda's Letter") },    { 7, T("Egg") },               { 8, T("Cucco") },
    { 9, T("Cojiro") },            { 10, T("Odd Mushroom") },     { 11, T("Odd Potion") },
    { 12, T("Poacher's Saw") },    { 13, T("Broken Goron's Sword") }, { 14, T("Prescription") },
    { 15, T("Frog") },             { 16, T("Eyedrops") },         { 17, T("Claim Check") },
    { 18, T("Bomb") },             { 19, T("Bombchu") },          { 20, T("Keaton Mask") },
    { 21, T("Skull Mask") },       { 22, T("Spooky Mask") },      { 23, T("Bunny Hood") },
    { 24, T("Goron Mask") },       { 25, T("Zora Mask") },        { 26, T("Gerudo Mask") },
    { 27, T("Mask of Truth") },
};

static void HeldAdjSave() {
    Player_TouchHeldAdjStore(CVarGetInteger(CVAR_ENHANCEMENT("TouchHeldAdj.EditItem"), 0));
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

#if defined(__ANDROID__) || (defined(__IOS__) && !defined(__TVOS__))
static const std::map<int32_t, const char*> touchStyleMap = {
    { 0, SohGui::T("Classic") }, { 1, "N64" }, { 2, SohGui::T("GameCube") }, { 3, SohGui::T("Modern") },
};

static const std::map<int32_t, const char*> touchActionMap = {
    {TouchHud::Disabled, SohGui::T("Disabled")}, {TouchHud::ActionA, SohGui::T("Action / A")},
    {TouchHud::SwordB, SohGui::T("Sword / B")}, {TouchHud::Target, SohGui::T("Target / N64 Z")},
    {TouchHud::Shield, SohGui::T("Shield / R")}, {TouchHud::Navi, SohGui::T("Navi")},
    {TouchHud::ItemLeft, SohGui::T("Left item / C-left")}, {TouchHud::ItemDown, SohGui::T("Down item / C-down")},
    {TouchHud::ItemRight, SohGui::T("Right item / C-right")}, {TouchHud::ExtraL, SohGui::T("Extra / N64 L")},
    {TouchHud::FirstPerson, SohGui::T("First-person / C-up")}, {TouchHud::Pause, SohGui::T("Pause / Start")},
    {TouchHud::DpadUp, SohGui::T("Extra Item 1 / D-pad Up")}, {TouchHud::DpadDown, SohGui::T("Extra Item 2 / D-pad Down")},
    {TouchHud::DpadLeft, SohGui::T("Extra Item 3 / D-pad Left")}, {TouchHud::DpadRight, SohGui::T("Extra Item 4 / D-pad Right")},
    {TouchHud::ToggleMap, SohGui::T("Toggle minimap")},
    {TouchHud::Modifier1, SohGui::T("Modifier 1 / M1")},
    {TouchHud::Modifier2, SohGui::T("Modifier 2 / M2 (reset by default)")},
};
static const std::map<int32_t, const char*> touchNaviLocationMap = {
    {0, SohGui::T("Fairy button (default)")}, {1, SohGui::T("D-pad Up")}, {2, "Z"}, {3, SohGui::T("Custom assignment")}
};
static std::array<std::array<int, TouchHud::BindingCount>, 4> touchBindingSnapshot;

static void SetMobileIntegratedTouch() {
    if (CVarGetInteger(CVAR_ENHANCEMENT("ManualJump"), 0) && !CVarGetInteger(CVAR_SETTING("DisableChanges"), 0)) {
        for (int style=1; style<=3; ++style) {
            int jumpIndex = TouchHud::JumpIndex(style, CVarGetInteger(TouchHud::JumpCvar(style), 0));
            if (jumpIndex >= 0 && CVarGetInteger(TouchHud::BindingCvar(style, jumpIndex), TouchHud::DefaultAction(style,jumpIndex)) == TouchHud::Navi) {
                int fairyIndex = style == 2 ? 14 : 5;
                int displaced = CVarGetInteger(TouchHud::BindingCvar(style,fairyIndex), TouchHud::DefaultAction(style,fairyIndex));
                CVarSetInteger(TouchHud::BindingCvar(style,jumpIndex), displaced);
                CVarSetInteger(TouchHud::BindingCvar(style,fairyIndex), TouchHud::Navi);
            }
        }
    }
    for (int style=1; style<=3; ++style) for (int i=0; i<TouchHud::BindingCount; ++i)
        touchBindingSnapshot[style][i] = CVarGetInteger(TouchHud::BindingCvar(style, i), TouchHud::DefaultAction(style, i));
    int naviLocation = 3;
    if (touchBindingSnapshot[2][14] == TouchHud::Navi) naviLocation = 0;
    else if (touchBindingSnapshot[2][9] == TouchHud::Navi) naviLocation = 1;
    else if (touchBindingSnapshot[2][3] == TouchHud::Navi) naviLocation = 2;
    CVarSetInteger(CVAR_SETTING("TouchControls.GameCubeNaviLocation"), naviLocation);
#ifdef __ANDROID__
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type, "setIntegratedTouchFromNative", "(IFFZZ)V");
    if (method) env->CallVoidMethod(activity, method,
        std::clamp(CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle), 0, 3),
        CVarGetFloat(CVAR_SETTING("TouchControls.Scale"), 1),
        CVarGetFloat(CVAR_SETTING("TouchControls.Opacity"), .55f),
        static_cast<jboolean>(CVarGetInteger(CVAR_SETTING("TouchControls.TransparentSticks"), 0) != 0),
        static_cast<jboolean>(CVarGetInteger(CVAR_SETTING("TouchControls.FloatingRightStick"), 1) != 0));
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(type); env->DeleteLocalRef(activity);
#else
    SOHiOS_ConfigureIntegratedTouch(CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle),
        CVarGetFloat(CVAR_SETTING("TouchControls.Scale"),1),CVarGetFloat(CVAR_SETTING("TouchControls.Opacity"),.55f),
        CVarGetInteger(CVAR_SETTING("TouchControls.FloatingLeftStick"),1),
        CVarGetInteger(CVAR_SETTING("TouchControls.FloatingRightStick"),1),
        CVarGetInteger(CVAR_SETTING("TouchControls.TransparentSticks"),0));
    SOHiOS_SetTouchStickOptions(CVarGetInteger(CVAR_SETTING("TouchControls.FloatingLeftStick"),1),
        CVarGetInteger(CVAR_SETTING("TouchControls.FloatingRightStick"),1),
        CVarGetInteger(CVAR_SETTING("TouchControls.TransparentSticks"),0));
#endif
}

static void EditMobileIntegratedTouch() {
#ifdef __ANDROID__
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type, "editIntegratedTouchFromNative", "()V");
    if (method) env->CallVoidMethod(activity, method);
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(type); env->DeleteLocalRef(activity);
#else
    SOHiOS_EditIntegratedTouch();
#endif
}
static void SetMobileTouchControlsDisabled(bool disabled) {
#ifdef __ANDROID__
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass == nullptr) {
        env->DeleteLocalRef(activity);
        return;
    }

    jmethodID method = env->GetMethodID(activityClass, "setTouchControlsDisabledFromNative", "(Z)V");
    if (method != nullptr) {
        env->CallVoidMethod(activity, method, disabled ? JNI_TRUE : JNI_FALSE);
    }

    env->DeleteLocalRef(activityClass);
    env->DeleteLocalRef(activity);
#else
    SOHiOS_SetTouchControlsEnabled(!disabled);
#endif
}

static void SetMobileTouchFaceButtonLayout(int32_t layout) {
#ifdef __ANDROID__
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass != nullptr) {
        jmethodID method =
            env->GetMethodID(activityClass, "setTouchFaceButtonLayoutFromNative", "(I)V");
        if (method != nullptr) {
            env->CallVoidMethod(activity, method, static_cast<jint>(layout));
        }
        env->DeleteLocalRef(activityClass);
    }
    env->DeleteLocalRef(activity);
#else
    SOHiOS_SetFaceButtonLayout(layout);
#endif
}

#ifdef __ANDROID__
static void CallAndroidActivityInt(const char* methodName, int32_t value) {
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }
    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass != nullptr) {
        jmethodID method = env->GetMethodID(activityClass, methodName, "(I)V");
        if (method != nullptr) {
            env->CallVoidMethod(activity, method, static_cast<jint>(value));
        }
        env->DeleteLocalRef(activityClass);
    }
    env->DeleteLocalRef(activity);
}
#endif

static void SetMobileTouchLeftStickFloating(bool floating) {
#ifdef __ANDROID__
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass != nullptr) {
        jmethodID method = env->GetMethodID(activityClass, "setTouchLeftStickFloatingFromNative", "(Z)V");
        if (method != nullptr) {
            env->CallVoidMethod(activity, method, floating ? JNI_TRUE : JNI_FALSE);
        }
        env->DeleteLocalRef(activityClass);
    }
    env->DeleteLocalRef(activity);
#else
    SetMobileIntegratedTouch();
#endif
}
#endif

#ifdef __ANDROID__
// Calls a no-argument void method on the Android activity (used by the touch layout editor).
static void CallAndroidActivityVoid(const char* methodName) {
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass != nullptr) {
        jmethodID method = env->GetMethodID(activityClass, methodName, "()V");
        if (method != nullptr) {
            env->CallVoidMethod(activity, method);
        }
        env->DeleteLocalRef(activityClass);
    }
    env->DeleteLocalRef(activity);
}

static void OpenAndroidDataFolderChooser() {
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity = (jobject)SDL_AndroidGetActivity();
    if (env == nullptr || activity == nullptr) {
        return;
    }

    jclass activityClass = env->GetObjectClass(activity);
    if (activityClass == nullptr) {
        env->DeleteLocalRef(activity);
        return;
    }

    jmethodID method = env->GetMethodID(activityClass, "changeDataFolderFromNative", "()V");
    if (method != nullptr) {
        env->CallVoidMethod(activity, method);
    }

    env->DeleteLocalRef(activityClass);
    env->DeleteLocalRef(activity);
}
#endif

const char* GetGameVersionString(uint32_t index) {
    uint32_t gameVersion = ResourceMgr_GetGameVersion(index);
    switch (gameVersion) {
        case OOT_NTSC_US_10:
            return "NTSC 1.0";
        case OOT_NTSC_US_11:
            return "NTSC 1.1";
        case OOT_NTSC_US_12:
            return "NTSC 1.2";
        case OOT_NTSC_US_GC:
            return "NTSC-U GC";
        case OOT_NTSC_JP_GC:
            return "NTSC-J GC";
        case OOT_NTSC_JP_GC_CE:
            return "NTSC-J GC (Collector's Edition)";
        case OOT_NTSC_US_MQ:
            return "NTSC-U MQ";
        case OOT_NTSC_JP_MQ:
            return "NTSC-J MQ";
        case OOT_PAL_10:
            return "PAL 1.0";
        case OOT_PAL_11:
            return "PAL 1.1";
        case OOT_PAL_GC:
            return "PAL GC";
        case OOT_PAL_MQ:
            return "PAL MQ";
        case OOT_PAL_GC_DBG1:
        case OOT_PAL_GC_DBG2:
            return "PAL GC-D";
        case OOT_PAL_GC_MQ_DBG:
            return "PAL MQ-D";
        case OOT_IQUE_CN:
            return "IQUE CN";
        case OOT_IQUE_TW:
            return "IQUE TW";
        default:
            return "UNKNOWN";
    }
}

#include "message_data_static.h"
extern "C" MessageTableEntry* sNesMessageEntryTablePtr;
extern "C" MessageTableEntry* sGerMessageEntryTablePtr;
extern "C" MessageTableEntry* sFraMessageEntryTablePtr;
extern "C" MessageTableEntry* sJpnMessageEntryTablePtr;

static const std::array<MessageTableEntry**, LANGUAGE_MAX> messageTables = {
    &sNesMessageEntryTablePtr, &sGerMessageEntryTablePtr, &sFraMessageEntryTablePtr, &sJpnMessageEntryTablePtr
};

void SohMenu::UpdateLanguageMap(std::map<int32_t, const char*>& languageMap) {
    for (int32_t i = LANGUAGE_ENG; i < LANGUAGE_MAX; i++) {
        if (*messageTables.at(i) != NULL) {
            if (!languageMap.contains(i)) {
                languageMap.insert(std::make_pair(i, languages.at(i)));
            }
        } else {
            languageMap.erase(i);
        }
    }
}

void SohMenu::AddMenuSettings() {
    // Add Settings Menu
    AddMenuEntry("Settings", CVAR_SETTING("Menu.SettingsSidebarSection"));
    AddSidebarEntry("Settings", "General", 2);
    WidgetPath path = { "Settings", "General", SECTION_COLUMN_1 };

    // General - Settings
    AddWidget(path, T("Menu Settings"), WIDGET_SEPARATOR_TEXT);
    static const std::map<int32_t, const char*> uiLanguageOptions = { { 0, SohGui::T("English") }, { 1, SohGui::T("ไทย (Thai)") } };
    AddWidget(path, SohGui::T("Menu Language / ภาษาเมนู"), WIDGET_CVAR_COMBOBOX)
        .CVar("gSettings.UILanguage")
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(SohGui::T("Restart the game to apply the new language.\nต้องเปิดเกมใหม่เพื่อเปลี่ยนภาษาเมนู"))
                     .ComboMap(uiLanguageOptions)
                     .DefaultIndex(0));
    AddWidget(path, T("Menu Theme"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("Menu.Theme"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Changes the Theme of the Menu Widgets."))
                     .ComboMap(menuThemeOptions)
                     .DefaultIndex(Colors::LightBlue));
#if not defined(__SWITCH__) and not defined(__WIIU__)
    AddWidget(path, T("Menu Controller Navigation"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_IMGUI_CONTROLLER_NAV)
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            T("Allows controller navigation of the port menu (Settings, Enhancements,...)\nCAUTION: "
            "This will disable game inputs while the menu is visible.\n\nD-pad to move between "
            "items, A to select, B to move up in scope.")));
    AddWidget(path, T("Allow background inputs"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ALLOW_BACKGROUND_INPUTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,
                        CVarGetInteger(CVAR_ALLOW_BACKGROUND_INPUTS, 1) ? "1" : "0");
        })
        .Options(CheckboxOptions()
                     .Tooltip(T("Allows controller inputs to be picked up by the game even when the game window isn't "
                              "the focused window."))
                     .DefaultValue(1));
    AddWidget(path, T("Menu Background Opacity"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("Menu.BackgroundOpacity"))
        .RaceDisable(false)
        .Options(FloatSliderOptions().DefaultValue(0.85f).IsPercentage().Tooltip(
            T("Sets the opacity of the background of the port menu.")));

    AddWidget(path, T("General Settings"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Cursor Always Visible"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("CursorVisibility"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetForceCursorVisibility(
                CVarGetInteger(CVAR_SETTING("CursorVisibility"), 0));
        })
        .Options(CheckboxOptions().Tooltip(T("Makes the cursor always visible, even in full screen.")));
#endif
    AddWidget(path, T("Search In Sidebar"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("Menu.SidebarSearch"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            if (CVarGetInteger(CVAR_SETTING("Menu.SidebarSearch"), 0)) {
                mSohMenu->InsertSidebarSearch();
            } else {
                mSohMenu->RemoveSidebarSearch();
            }
        })
        .Options(CheckboxOptions().Tooltip(
            T("Displays the Search menu as a sidebar entry in Settings instead of in the header.")));
    AddWidget(path, T("Search Input Autofocus"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("Menu.SearchAutofocus"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            T("Search input box gets autofocus when visible. Does not affect using other widgets.")));
    AddWidget(path, T("Reset Button Combination:"), WIDGET_CVAR_BTN_SELECTOR)
        .CVar("gSettings.ResetBtn")
        .Options(BtnSelectorOptions().DefaultValue(BTN_CUSTOM_MODIFIER2));
#if defined(__ANDROID__)
    AddWidget(path, T("Current Data Folder"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        std::string dataFolderPath = Ship::Context::GetAppDirectoryPath();
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 0.7f), "Current Data Folder");
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextUnformatted(dataFolderPath.c_str());
        ImGui::PopTextWrapPos();
    });
    AddWidget(path, T("Change Data Folder"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { OpenAndroidDataFolderChooser(); })
        .Options(ButtonOptions().Tooltip(T("Choose where Android stores saves, mods, settings, and support files.")));
#elif !defined(__IOS__)
    AddWidget(path, T("Open App Files Folder"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            std::string filesPath = Ship::Context::GetRawInstance()->GetAppDirectoryPath();
            SDL_OpenURL(std::string("file:///" + std::filesystem::absolute(filesPath).string()).c_str());
        })
        .Options(ButtonOptions().Tooltip(T("Opens the folder that contains the save and mods folders, etc.")));
#endif
#if defined(__IOS__)
    AddWidget(path, SohGui::T("Save Conflicts"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, SohGui::T("Incoming Save Review"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        ImGui::TextWrapped("%s", SohGui::T("Choose separately for each slot. Choices return to file select without saving current gameplay. Save your game first."));
        bool any = false;
        for (int slot = 0; slot < 4; ++slot) {
            char summary[1024] = {};
            int versions = SOHNearbySync_GetSlot(slot, summary, sizeof(summary));
            if (!versions) continue;
            any = true;
            ImGui::PushID(slot);
            ImGui::TextWrapped("%s", summary);
            if (versions == 1 && ImGui::Button(SohGui::T("Use Incoming for This Slot"))) SOHNearbySync_ChooseSlot(slot, 1);
            if (versions > 1) ImGui::TextWrapped("%s", SohGui::T("Multiple incoming versions: keep local, then receive again from your preferred source."));
            if (ImGui::Button(SohGui::T("Keep Local for This Slot"))) SOHNearbySync_ChooseSlot(slot, 0);
            ImGui::PopID();
        }
        if (!any) ImGui::TextUnformatted("No incoming saves need review.");
    });
#if !defined(__TVOS__)
    AddWidget(path, SohGui::T("SOH in iCloud Drive"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        char status[512] = {};
        SOHUserFolderSync_GetStatus(status, sizeof(status));
        ImGui::TextWrapped("%s", status);
        ImGui::TextWrapped("%s", SohGui::T("User files sync automatically. External JSON and resource changes apply next launch. Local copies remain available offline."));
        if (!SOHUserFolderSync_HasNativeFolder() && ImGui::Button(SohGui::T("Choose Fallback Folder"))) SOHUserFolderSync_ChooseFallback();
    });
#endif

    AddWidget(path, SohGui::T("iCloud Save Sync"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, SohGui::T("Sync Saves with iCloud"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("iCloudSync.Saves"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            if (CVarGetInteger(CVAR_SETTING("iCloudSync.Saves"), 0)) {
                SOHiCloudSync_SyncNow();
            }
        })
        .Options(CheckboxOptions()
                     .DefaultValue(0)
                     .Tooltip(SohGui::T("Synchronizes the three save slots and global save through the private iCloud account. "
                              "On iOS, user files also mirror to the visible SOH folder in iCloud Drive. Apple TV uses its IP-address page for mods and other files.")));
    AddWidget(path, SohGui::T("Sync Saves Now"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            if (CVarGetInteger(CVAR_SETTING("iCloudSync.Saves"), 0)) {
                SOHiCloudSync_SyncNow();
            }
        })
        .Options(ButtonOptions().Tooltip(
            SohGui::T("Checks for cloud changes and uploads newer local saves. A newer cloud save is loaded safely on restart.")));
    AddWidget(path, SohGui::T("iCloud Save Status"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        char status[384] = {};
        SOHiCloudSync_GetStatus(status, sizeof(status));
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        if (CVarGetInteger(CVAR_SETTING("iCloudSync.Saves"), 0)) {
            ImGui::TextUnformatted(status);
        } else {
            ImGui::TextUnformatted("iCloud save sync is off.");
        }
        ImGui::PopTextWrapPos();
    });
#endif
#if defined(__TVOS__)
    AddWidget(path, SohGui::T("Apple TV File Transfer"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, SohGui::T("File Transfer Status"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        char status[512] = {};
        SOHTVOSFileServer_GetStatus(status, sizeof(status));
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextUnformatted(status);
        ImGui::PopTextWrapPos();
    });
    AddWidget(path, SohGui::T("Start File Transfer"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { SOHTVOSFileServer_Start(); })
        .Options(ButtonOptions().Tooltip(
            SohGui::T("Starts a private web page for uploading game archives, legal ROMs, and mods from your home network.")));
    AddWidget(path, SohGui::T("Stop File Transfer"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { SOHTVOSFileServer_Stop(); })
        .Options(ButtonOptions().Tooltip(SohGui::T("Stops the local-network upload page.")));
#endif

    AddWidget(path, T("Boot"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Boot Sequence"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("BootSequence"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .DefaultIndex(BOOTSEQUENCE_DEFAULT)
                     .LabelPosition(LabelPositions::Far)
                     .ComponentAlignment(ComponentAlignments::Right)
                     .ComboMap(bootSequenceLabels)
                     .Tooltip(T("Configure what happens when starting or resetting the game.\n\n"
                              "Default: LUS logo -> N64 logo\n"
                              "Authentic: N64 logo only\n"
                              "File Select: Skip to file select menu\n"
                              "Debug Warp Screen: Skip to the debug warp screen\n"
                              "Warp Point: Skip to active warp point (if set), see Dev Tools -> General")));

    AddWidget(path, T("Languages"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Translate Title Screen"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TitleScreenTranslation"))
        .RaceDisable(false);
    AddWidget(path, T("Language"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("Languages"))
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            auto options = std::static_pointer_cast<UIWidgets::ComboboxOptions>(info.options);
            SohMenu::UpdateLanguageMap(options->comboMap);
        })
        .Options(ComboboxOptions()
                     .LabelPosition(LabelPositions::Far)
                     .ComponentAlignment(ComponentAlignments::Right)
                     .ComboMap(languages)
                     .DefaultIndex(LANGUAGE_ENG));
    AddWidget(path, T("Accessibility"), WIDGET_SEPARATOR_TEXT);
#if defined(_WIN32) || defined(__APPLE__) || defined(ESPEAK)
    AddWidget(path, T("Text to Speech"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("A11yTTS"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Enables text to speech for in-game dialogue")));
#endif
    AddWidget(path, T("Disable Idle Camera Re-Centering"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("A11yDisableIdleCam"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Disables the automatic re-centering of the camera when idle.")));
    AddWidget(path, T("Disable Screen Flash for Finishing Blow"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("A11yNoScreenFlashForFinishingBlow"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Disables the white screen flash on enemy kill.")));
    AddWidget(path, T("Disable Jabu Wobble"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("A11yNoJabuWobble"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Disable the geometry wobble and camera distortion inside Jabu.")));
    AddWidget(path, T("Disable Heat Haze"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("A11yNoHeatHaze"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Disable the heat haze distortion effect in Death Mountain / Fire Temple.")));
    AddWidget(path, T("EXPERIMENTAL"), WIDGET_SEPARATOR_TEXT).Options(TextOptions().Color(Colors::Orange));
    AddWidget(path, T("Menu Scale"), WIDGET_CUSTOM).CustomFunction([](WidgetInfo& info) {
        const auto theme = static_cast<Colors>(CVarGetInteger(CVAR_SETTING("Menu.Theme"), Colors::LightBlue));
        const float resetButtonWidth =
            ImGui::CalcTextSize(ICON_FA_UNDO).x + ImGui::GetStyle().FramePadding.x * 2.0f;
        const float sliderWidth =
            std::max(120.0f, ImGui::GetContentRegionAvail().x - resetButtonWidth - ImGui::GetStyle().ItemSpacing.x);

        CVarSliderFloat("Menu Scale: %.2fx", CVAR_SETTING("ImGuiScale.Value"),
                        FloatSliderOptions()
                            .Min(minImGuiScale)
                            .Max(maxImGuiScale)
                            .Step(0.05f)
                            .DefaultValue(1.0f)
                            .Format("%.2fx")
                            .Tooltip(T("Changes the scaling of the menu elements."))
                            .ShowButtons(true)
                            .Size(ImVec2(sliderWidth, 0.0f))
                            .ComponentAlignment(ComponentAlignments::Left)
                            .LabelPosition(LabelPositions::Above)
                            .Color(theme));

        ImGui::SameLine();
        if (Button(ICON_FA_UNDO "##ResetMenuScale",
                   ButtonOptions()
                       .Tooltip(T("Reset menu scale to 100%."))
                       .Size(Sizes::Inline)
                       .Color(theme))) {
            CVarSetFloat(CVAR_SETTING("ImGuiScale.Value"), 1.0f);
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        }
        OTRGlobals::Instance->ScaleImGui();
    });

    // General - About
    path.column = SECTION_COLUMN_2;

    AddWidget(path, T("About"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Ship Of Harkinian"), WIDGET_TEXT);
#if defined(__ANDROID__) && defined(ANDROID_APP_VERSION_NAME)
    AddWidget(path, T("Android App Version"), WIDGET_TEXT);
    AddWidget(path, ANDROID_APP_VERSION_NAME, WIDGET_TEXT);
#endif
    if (gGitCommitTag[0] != 0) {
        AddWidget(path, gBuildVersion, WIDGET_TEXT);
    } else {
        AddWidget(path, ("Branch: " + std::string(gGitBranch)), WIDGET_TEXT);
        AddWidget(path, ("Commit: " + std::string(gGitCommitHash)), WIDGET_TEXT);
    }
    for (uint32_t i = 0; i < ResourceMgr_GetNumGameVersions(); i++) {
        AddWidget(path, GetGameVersionString(i), WIDGET_TEXT);
    }

    // Audio Settings
    path.sidebarName = "Audio";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", "Audio", 3);

    AddWidget(path, T("Master Volume: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("Volume.Master"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(40).ShowButtons(true).Format(""));
    AddWidget(path, T("Main Music Volume: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("Volume.MainMusic"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format(""))
        .Callback([](WidgetInfo& info) {
            Audio_SetGameVolume(SEQ_PLAYER_BGM_MAIN,
                                ((float)CVarGetInteger(CVAR_SETTING("Volume.MainMusic"), 100) / 100.0f));
        });
    AddWidget(path, T("Sub Music Volume: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("Volume.SubMusic"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format(""))
        .Callback([](WidgetInfo& info) {
            Audio_SetGameVolume(SEQ_PLAYER_BGM_SUB,
                                ((float)CVarGetInteger(CVAR_SETTING("Volume.SubMusic"), 100) / 100.0f));
        });
    AddWidget(path, T("Fanfare Volume: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("Volume.Fanfare"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format(""))
        .Callback([](WidgetInfo& info) {
            Audio_SetGameVolume(SEQ_PLAYER_FANFARE,
                                ((float)CVarGetInteger(CVAR_SETTING("Volume.Fanfare"), 100) / 100.0f));
        });
    AddWidget(path, T("Sound Effects Volume: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("Volume.SFX"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format(""))
        .Callback([](WidgetInfo& info) {
            Audio_SetGameVolume(SEQ_PLAYER_SFX, ((float)CVarGetInteger(CVAR_SETTING("Volume.SFX"), 100) / 100.0f));
        });
    AddWidget(path, T("Audio API (Needs reload)"), WIDGET_AUDIO_BACKEND).RaceDisable(false);

    // Graphics Settings
    static int32_t maxFps = 360;
    const char* tooltip =
        T("Uses Matrix Interpolation to create extra frames, resulting in smoother graphics. This is "
        "purely visual and does not impact game logic, execution of glitches, etc.\n\nA higher target "
        "FPS than your monitor's refresh rate will waste resources, and might give a worse result.");
    path.sidebarName = "Graphics";
    AddSidebarEntry("Settings", "Graphics", 3);
    AddWidget(path, T("Graphics Options"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Toggle Fullscreen"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { Ship::Context::GetRawInstance()->GetWindow()->ToggleFullscreen(); })
        .Options(ButtonOptions().Tooltip(T("Toggles Fullscreen On/Off.")));
    AddWidget(path, T("Internal Resolution"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_INTERNAL_RESOLUTION)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetResolutionMultiplier(
                CVarGetFloat(CVAR_INTERNAL_RESOLUTION, 1));
        })
        .PreFunc([](WidgetInfo& info) {
            if (mSohMenu->disabledMap.at(DISABLE_FOR_ADVANCED_RESOLUTION_ON).active &&
                mSohMenu->disabledMap.at(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_ADVANCED_RESOLUTION_ON);
                info.activeDisables.push_back(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON);
            } else if (mSohMenu->disabledMap.at(DISABLE_FOR_LOW_RES_MODE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_LOW_RES_MODE_ON);
            }
        })
        .Options(
            FloatSliderOptions()
                .Tooltip(T("Multiplies your output resolution by the value inputted, as a more intensive but effective "
                         "form of anti-aliasing."))
                .ShowButtons(false)
                .IsPercentage()
                .Min(0.5f)
                .Max(2.0f));
#ifndef __WIIU__
    AddWidget(path, T("Anti-aliasing (MSAA)"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_MSAA_VALUE)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetMsaaLevel(CVarGetInteger(CVAR_MSAA_VALUE, 1));
        })
        .Options(
            IntSliderOptions()
                .Tooltip(T("Activates MSAA (multi-sample anti-aliasing) from 2x up to 8x, to smooth the edges of "
                         "rendered geometry.\n"
                         "Higher sample count will result in smoother edges on models, but may reduce performance."))
                .Min(1)
                .Max(8)
                .DefaultValue(1));
#endif
    auto fps = CVarGetInteger(CVAR_SETTING("InterpolationFPS"), 20);
    const char* fpsFormat = fps == 20 ? T("Original (%d)") : "%d";
    AddWidget(path, T("Current FPS"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("InterpolationFPS"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            auto options = std::static_pointer_cast<IntSliderOptions>(info.options);
            int32_t defaultValue = options->defaultValue;
            if (CVarGetInteger(info.cVar, defaultValue) == defaultValue) {
                options->format = T("Original (%d)");
            } else {
                options->format = "%d";
            }
        })
        .PreFunc([](WidgetInfo& info) {
            if (mSohMenu->disabledMap.at(DISABLE_FOR_MATCH_REFRESH_RATE_ON).active)
                info.activeDisables.push_back(DISABLE_FOR_MATCH_REFRESH_RATE_ON);
        })
        .Options(IntSliderOptions().Tooltip(tooltip).Min(20).Max(maxFps).DefaultValue(20).Format(fpsFormat));
    AddWidget(path, T("Match Refresh Rate"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("MatchRefreshRate"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Matches interpolation value to the refresh rate of your display.")));
    AddWidget(path, T("Renderer API (Needs reload)"), WIDGET_VIDEO_BACKEND).RaceDisable(false);
    AddWidget(path, T("Enable Vsync"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_VSYNC_ENABLED)
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) { info.isHidden = mSohMenu->disabledMap.at(DISABLE_FOR_NO_VSYNC).active; })
        .Options(CheckboxOptions()
                     .Tooltip(T("Removes tearing, but clamps your max FPS to your display's refresh rate."))
                     .DefaultValue(true));
    AddWidget(path, T("Windowed Fullscreen"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SDL_WINDOWED_FULLSCREEN)
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = mSohMenu->disabledMap.at(DISABLE_FOR_NO_WINDOWED_FULLSCREEN).active;
        })
        .Options(CheckboxOptions().Tooltip(T("Enables Windowed Fullscreen Mode.")));
    AddWidget(path, T("Allow multi-windows"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENABLE_MULTI_VIEWPORTS)
        .RaceDisable(false)
        .PreFunc(
            [](WidgetInfo& info) { info.isHidden = mSohMenu->disabledMap.at(DISABLE_FOR_NO_MULTI_VIEWPORT).active; })
        .Options(CheckboxOptions()
                     .Tooltip(T("Allows multiple windows to be opened at once. Requires a reload to take effect."))
                     .DefaultValue(true));
    AddWidget(path, T("Texture Filter (Needs reload)"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_TEXTURE_FILTER)
        .RaceDisable(false)
        .Options(ComboboxOptions().Tooltip(T("Sets the applied Texture Filtering.")).ComboMap(textureFilteringMap));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, T("Advanced Graphics Options"), WIDGET_SEPARATOR_TEXT);

    // Controls
    path.sidebarName = "Controls";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", "Controls", 2);
    AddWidget(path, T("Clear Devices"), WIDGET_BUTTON)
        .Callback([](WidgetInfo& info) {
            SohGui::mModalWindow->RegisterPopup(
                T("Clear Config"),
                T("This will completely erase the controls config, including registered devices.\nContinue?"), "Clear",
                "Cancel",
                []() {
                    Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_SETTING
                                                                                       ".Controllers");
                    uint8_t bits = 0;
                    Ship::Context::GetRawInstance()->GetControlDeck()->Init(&bits);
                },
                nullptr);
        })
        .Options(ButtonOptions().Size(Sizes::Inline));
    AddWidget(path, T("Controller Bindings"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Popout Bindings Window"), WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_WINDOW("ControllerConfiguration"))
        .RaceDisable(false)
        .WindowName("Configure Controller")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip(T("Enables the separate Bindings Window.")));

    path.sidebarName = "Controller HUD";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 1);
    AddWidget(path, SohGui::T("Controller HUD Settings"), WIDGET_CUSTOM)
        .CustomFunction([](WidgetInfo&) { DrawControllerHudOptions(); });

#if defined(__ANDROID__) || (defined(__IOS__) && !defined(__TVOS__))
    // Touch Controls
    path.sidebarName = "Touch Controls";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 2);
    AddWidget(path, T("Touch Controller Style"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("TouchControls.Style"))
        .RaceDisable(false)
        .Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(ComboboxOptions().DefaultIndex(TouchHud::DefaultStyle).ComboMap(touchStyleMap).Tooltip(
            T("Classic preserves the existing controls and HUD. Integrated presets place live item icons on the touch buttons.")));
    AddWidget(path, T("Edit Integrated Touch Layout"), WIDGET_BUTTON)
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .RaceDisable(false).Callback([](WidgetInfo&) { EditMobileIntegratedTouch(); });
    AddWidget(path, T("Size"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("TouchControls.Scale"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .RaceDisable(false).Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(FloatSliderOptions().Min(.75f).Max(1.5f).DefaultValue(1).IsPercentage());
    AddWidget(path, T("Opacity"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("TouchControls.Opacity"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .RaceDisable(false).Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(FloatSliderOptions().Min(.15f).Max(1).DefaultValue(.55f).IsPercentage());
    AddWidget(path, T("Touch Face Buttons"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("TouchControls.FaceButtonLayout"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) != 0; })
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SetMobileTouchFaceButtonLayout(
                CVarGetInteger(CVAR_SETTING("TouchControls.FaceButtonLayout"), 0));
        })
        .Options(ComboboxOptions()
                     .ComboMap(touchFaceButtonLayoutMap)
                     .DefaultIndex(0)
                     .Tooltip(T("Choose ABXY (Nintendo), BAYX (Xbox), or GC Layout touch-button placement.")));
    AddWidget(path, T("Touch Button Pictures"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.ButtonImages"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            CallAndroidActivityInt("setTouchButtonImagesFromNative",
                                   CVarGetInteger(CVAR_SETTING("TouchControls.ButtonImages"), 1));
        })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("Shows pictures on the touch buttons. Turn off to go back to the original buttons with letters.")));
    AddWidget(path, T("Touch Button Opacity: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_SETTING("TouchControls.ButtonOpacity"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            CallAndroidActivityInt("setTouchButtonOpacityFromNative",
                                   CVarGetInteger(CVAR_SETTING("TouchControls.ButtonOpacity"), 100));
        })
        .Options(IntSliderOptions().Min(10).Max(100).DefaultValue(100).ShowButtons(true).Format("").Tooltip(
            T("Makes the touch buttons clearer (100) or more see-through (10).")));
    AddWidget(path, T("Floating Left Stick"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.FloatingLeftStick"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SetMobileTouchLeftStickFloating(
                CVarGetInteger(CVAR_SETTING("TouchControls.FloatingLeftStick"), 1) != 0);
        })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("When disabled, the left touch stick stays fixed in the lower-left corner.")));
    AddWidget(path, T("Shooting Gallery Aim Button"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchGalleryAimButton"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .ComboMap(touchGalleryAimButtonMap)
                     .DefaultIndex(0)
                     .Tooltip(T("The touch button that aims in the Shooting Gallery. Hold it and drag the same finger "
                                "to turn the aim, let go to fire.")));
    AddWidget(path, T("Held Item Position (temporary)"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Held Item"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditItem"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Player_TouchHeldAdjLoad(CVarGetInteger(CVAR_ENHANCEMENT("TouchHeldAdj.EditItem"), 0));
        })
        .Options(ComboboxOptions()
                     .ComboMap(touchHeldItemMap)
                     .DefaultIndex(0)
                     .Tooltip(T("Pick the item whose position in Link's hand you want to change. The values below "
                                "belong to this item only.")));
    AddWidget(path, T("Select Item In Hand"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            const int idx = Player_TouchHeldLastIndex();
            if (idx >= 0) {
                CVarSetInteger(CVAR_ENHANCEMENT("TouchHeldAdj.EditItem"), idx);
                Player_TouchHeldAdjLoad(idx);
            }
        })
        .Options(ButtonOptions().Tooltip(T("Picks the item that was last shown in Link's hand.")));
    AddWidget(path, T("Freeze Link and Zoom To Hand"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.Preview"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            T("Keeps Link standing still and zooms the camera in on the item in his hand, so it is easier to adjust. Close this menu to see it fully. It turns itself off when you change area.")));
    AddWidget(path, T("Zoom Distance: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.PreviewDist"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(20).Max(200).DefaultValue(60).ShowButtons(true).Format("").Tooltip(
            T("How far the camera is from the item. Smaller = closer.")));
    AddWidget(path, T("Zoom Angle: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.PreviewAngle"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(-180).Max(180).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Moves the camera around Link. 0 = in front of Link, 180 = behind him, plus and minus = his two sides.")));
    AddWidget(path, T("Zoom Tilt: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.PreviewTilt"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(-80).Max(80).DefaultValue(10).ShowButtons(true).Format("").Tooltip(
            T("Raises or lowers the camera. Positive = the camera is higher and looks down.")));
    AddWidget(path, T("Axis 1 (X): %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditX"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-300).Max(300).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Moves the held item along the hand's first axis. 0 = original place.")));
    AddWidget(path, T("Axis 2 (Y): %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditY"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-300).Max(300).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Moves the held item along the hand's second axis. 0 = original place.")));
    AddWidget(path, T("Axis 3 (Z): %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditZ"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-300).Max(300).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Moves the held item along the hand's third axis. 0 = original place.")));
    AddWidget(path, T("Rotate X: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditRX"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-180).Max(180).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Turns the held item around the hand's first axis, in degrees. 0 = original angle.")));
    AddWidget(path, T("Rotate Y: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditRY"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-180).Max(180).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Turns the held item around the hand's second axis, in degrees. 0 = original angle.")));
    AddWidget(path, T("Rotate Z: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditRZ"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-180).Max(180).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Turns the held item around the hand's third axis, in degrees. 0 = original angle.")));
    AddWidget(path, T("Held Item Size: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.EditS"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(20).Max(300).DefaultValue(100).ShowButtons(true).Format("").Tooltip(
            T("Makes the held item bigger or smaller. 100 = original size.")));
    AddWidget(path, T("Reset This Item"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Player_TouchHeldAdjReset(CVarGetInteger(CVAR_ENHANCEMENT("TouchHeldAdj.EditItem"), 0));
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        })
        .Options(ButtonOptions().Tooltip(T("Puts this item back to its original place, angle and size.")));
    AddWidget(path, T("Edit Touch Button Positions"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            // Close the menu first so the on-screen buttons can be dragged.
            std::shared_ptr<Menu> menu =
                static_pointer_cast<Menu>(Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenu());
            if (menu != nullptr && !menu->IsMenuPopped()) {
                menu->ToggleVisibility();
            }
            CallAndroidActivityVoid("openTouchLayoutEditorFromNative");
        })
        .Options(ButtonOptions().Tooltip(
            T("Closes this menu and lets you drag the touch buttons and stick. Long-press the touch toggle "
            "button to save and exit.")));
    AddWidget(path, T("Edit Ocarina Button Positions"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            // Close the menu first so the on-screen buttons can be dragged.
            std::shared_ptr<Menu> menu =
                static_pointer_cast<Menu>(Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenu());
            if (menu != nullptr && !menu->IsMenuPopped()) {
                menu->ToggleVisibility();
            }
            CallAndroidActivityVoid("openOcarinaLayoutEditorFromNative");
        })
        .Options(ButtonOptions().Tooltip(
            T("Drag the D-pad, the pitch bend / vibrato buttons and A as they appear while playing the Ocarina. This is "
              "separate from the normal button positions. Tap the eye button to save and exit.")));
    AddWidget(path, T("Adjust Touch Button Size"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { CallAndroidActivityVoid("openTouchSizeEditorFromNative"); })
        .Options(ButtonOptions().Tooltip(T("Choose a touch button or the stick and change its size (50%-200%).")));
    AddWidget(path, T("Show/Hide Touch Buttons"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { CallAndroidActivityVoid("openTouchVisibilityEditorFromNative"); })
        .Options(ButtonOptions().Tooltip(T("Choose which touch buttons are shown. The D-pad is one set.")));
    AddWidget(path, T("Reset Touch Layout"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { CallAndroidActivityVoid("resetTouchLayoutFromNative"); })
        .Options(ButtonOptions().Tooltip(T("Restores the default position and size of all touch buttons.")));
    AddWidget(path, T("Separate Roll Button"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("SeparateRollButton"))
        .Options(CheckboxOptions().Tooltip(
            T("A no longer rolls, hops or backflips. Only the on-screen Roll button does. Disabled during race "
              "lockout.")));
    AddWidget(path, T("Tap Item Icons, A Uses Item"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchItemSelect"))
        .Options(CheckboxOptions().Tooltip(
            T("Tap an item icon (C-left / C-down / C-right) on the HUD to select it, tap again to deselect. While "
              "selected, A uses that item: hold to aim, drag the screen to look around, release to fire. Use "
              "'Edit Touch Button Positions' to line the tap areas up with the icons. Disabled during race "
              "lockout.")));
    AddWidget(path, T("Separate Use Item Button"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchUseItemButton"))
        .Options(CheckboxOptions().Tooltip(
            T("Needs 'Tap Item Icons, A Uses Item'. Shows a Use Item button that uses the selected item, and A "
              "always keeps its normal job (open, talk, roll...). Off: A uses the selected item, except when A "
              "shows an action such as Open, Check or Speak.")));
    AddWidget(path, T("Use Item Button: Toggle"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchUseItemToggle"))
        .Options(CheckboxOptions().Tooltip(
            T("Needs 'Separate Use Item Button'. Tap the Use button once and A only uses the selected item. Tap it "
              "again and A goes back to its normal job (open, talk, roll...) without using the item.")));
    AddWidget(path, T("Single Item Slot (Swipe)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchSingleItemSlot"))
        .Options(CheckboxOptions().Tooltip(
            T("Needs 'Tap Item Icons, A Uses Item'. The HUD shows one item icon (at the C-down spot). Swipe left / "
              "right on it to switch between the items on C-left / C-down / C-right and the D-pad (empty slots are "
              "skipped). Tap it to select / deselect; while selected, A uses the item. The normal HUD comes back in "
              "the pause menu.")));
    AddWidget(path, T("Item Box (Tap Sides / Middle)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchItemBox"))
        .Options(CheckboxOptions().Tooltip(
            T("Turns on 'Tap Item Icons, A Uses Item' and the single item icon. Tap the left / right side of the item "
              "box to switch to the previous / next item (the new item is selected). Tap the middle to open a page "
              "with one slot for each equipped item: the game pauses, tap a slot to use that item (tap the item in "
              "use to deselect it) or tap outside the page to close it. Move / resize the box in the touch layout editor "
              "(C-down item tap area): the item picture follows the box and grows / shrinks with it. Off: the normal "
              "item icons.")));
    AddWidget(path, T("Circular Minimap"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapCircle"))
        .RaceDisable(false)
        .Options(CheckboxOptions()
                     .Tooltip(T("On (default): the round minimap with the magic and life arcs. Off: the original "
                                "square minimap."))
                     .DefaultValue(true));
    static const std::map<int32_t, const char*> touchGoldSkulltulaMap = {
        { 0, T("Off") },
        { 1, T("In Scene Only") },
        { 2, T("All (Grey = Not There Now)") },
    };
    AddWidget(path, T("Gold Skulltulas on Minimap"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapGoldSkulltula"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Gold dots on the round minimap and the big map. In Scene Only: the Gold Skulltulas "
                                "that are loaded now and not collected yet. All: every Gold Skulltula of the scene "
                                "that you have not collected, grey when it is not there now (other time of day, in "
                                "the soil, crate or tree)."))
                     .ComboMap(touchGoldSkulltulaMap)
                     .DefaultIndex(1));
    AddWidget(path, T("Heart Pieces on Minimap"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapHeartPiece"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Piece of Heart pictures on the round minimap and the big map. In Scene Only: the "
                                "Pieces of Heart that are loaded now (on the ground, or in a chest that is not opened "
                                "yet). All: every Piece of Heart of the scene that you have not collected, grey when "
                                "it is not loaded now. Pieces of Heart that people give you (minigames and so on) are "
                                "not shown."))
                     .ComboMap(touchGoldSkulltulaMap)
                     .DefaultIndex(1));
    AddWidget(path, T("Connect Dungeon Rooms on Minimap"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapConnectRooms"))
        .RaceDisable(false)
        .Options(CheckboxOptions()
                     .Tooltip(T("On (default): in dungeons the minimap and the big map also show the rooms you have "
                                "visited on the same floor, joined to the room you are in. The big map has + and - "
                                "buttons to zoom out. Off: only the room you are in."))
                     .DefaultValue(true));
    AddWidget(path, T("Circular Minimap Size: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapSize"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(50).Max(200).DefaultValue(100).ShowButtons(true).Format(""));
    AddWidget(path, T("Big Map + / - Buttons Left-Right: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapBigBtnX"))
        .RaceDisable(false)
        .Options(IntSliderOptions()
                     .Min(-300)
                     .Max(300)
                     .DefaultValue(124)
                     .ShowButtons(true)
                     .Format("")
                     .Tooltip(T("Where the + and - zoom buttons of the big map are, measured from the middle of the "
                                "screen: negative = left, positive = right. Default 124.")));
    AddWidget(path, T("Big Map + / - Buttons Up-Down: %d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapBigBtnY"))
        .RaceDisable(false)
        .Options(IntSliderOptions()
                     .Min(20)
                     .Max(210)
                     .DefaultValue(100)
                     .ShowButtons(true)
                     .Format("")
                     .Tooltip(T("Height of the + button of the big map (the - button is just below it). Small = "
                                "higher up. Default 100.")));
    AddWidget(path, T("Item Tap Areas Follow HUD"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchItemFollowHud"))
        .Options(CheckboxOptions().Tooltip(
            T("On (default): the tap areas over the sword, C and D-pad icons move to wherever the HUD draws them. "
              "Off: place them yourself with 'Edit Touch Button Positions'.")).DefaultValue(true));
    AddWidget(path, T("Z (No Target) Recenters Camera (Vanilla)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchZRecentersCamera"))
        .Options(CheckboxOptions().Tooltip(
            T("Off (default): holding Z with no target does not swing the camera behind you. Double-tap the right "
              "side of the screen to turn the camera to the way you are facing. On: vanilla behaviour.")));
    AddWidget(path, T("Tap to Lock On"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOn"))
        .Options(CheckboxOptions().Tooltip(
            T("Tap an enemy or NPC on the screen to lock on to it (like pressing Z). Tap it again to let go, or tap "
              "another one to switch. Double-tap an empty spot to re-center the camera. Disabled during race "
              "lockout.")));
    AddWidget(path, T("Tap Lock-On Area: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnRadius"))
        .Options(IntSliderOptions().Min(5).Max(30).DefaultValue(14).ShowButtons(true).Format("").Tooltip(
            T("How far from your finger a target can be and still be locked on, as a percentage of the screen "
              "height. Higher is easier to hit, but a nearby target may be picked by mistake.")));
    AddWidget(path, T("Tap Lock-On Vibration"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnHaptic"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(T("A short buzz when a tap locks on to a target.")));
    AddWidget(path, T("Z Button Releases Tap Lock"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapLockOnZRelease"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("Pressing Z while locked on by a tap lets go of the lock instead of switching target. Pressing Z "
              "without a tap lock works as usual.")));
    AddWidget(path, T("Swipe to Switch Target"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchSwipeSwitch"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("While locked on, a quick flick on the right side of the screen switches to the next target in the "
              "direction of the flick. Needs Tap to Lock On.")));
    AddWidget(path, T("Tap to Talk / Open / Read"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapInteract"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("When the A button shows an action (Speak, Check, Open, Grab...), tap the character, sign or chest on "
              "the screen to do it. You still have to walk up to it first. Needs Tap to Lock On.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchSprint"))
        .Options(CheckboxOptions().Tooltip(
            T("Hold the on-screen Run button to run faster. Stamina drains while sprinting; at zero you get tired "
              "and move slower until it recovers. Disabled during race lockout.")));
    AddWidget(path, T("Ocarina D-pad Mode"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.OcarinaDpad"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            T("While playing the Ocarina, the analog stick is replaced by a D-pad. Up / Left / Right / Down play the "
              "notes (C-up / C-left / C-right / C-down) and A plays the low D. Nothing else needs to be set up.")));
    AddWidget(path, T("Transparent Sticks"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.TransparentSticks"))
        .RaceDisable(false)
        .Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(CheckboxOptions().Tooltip(
            T("Hides fixed stick backgrounds and outlines while keeping the small position indicators visible. "
              "Floating sticks are always transparent. The layout editor still shows their bounds.")));
    AddWidget(path, T("Floating Right Stick"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.FloatingRightStick"))
        .RaceDisable(false)
        .Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("Sets the right camera stick's origin where you touch inside its area. "
              "When disabled, its origin is fixed. Independent of Floating Left Stick.")));
    AddWidget(path, T("Disable Touch Controls"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.Disabled"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SetMobileTouchControlsDisabled(CVarGetInteger(CVAR_SETTING("TouchControls.Disabled"), 0) != 0);
        })
        .Options(CheckboxOptions().Tooltip(T("Hides the touch controls and eye button.")));
    AddWidget(path, T("Extra Item Slots"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("DpadEquips"))
        .Options(CheckboxOptions().Tooltip(
            T("Enables up to four extra items on the D-pad, for every layout and physical controllers. "
              "In the pause inventory, highlight an item and press a D-pad direction to equip it. "
              "If D-pad pause navigation is enabled, hold C-up (the touch Fairy control) while pressing the direction. "
              "Integrated layouts can assign Extra Item 1-4 to other touch buttons in the right column. Unused slots may remain empty.")));
    AddWidget(path, T("Allow Unequipping Items"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("ItemUnequip"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = !CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"),0); })
        .Options(CheckboxOptions().Tooltip(
            T("Highlight an equipped item and press its assigned C-button or D-pad direction again to clear that slot. "
              "This is the existing shared item-unequip enhancement.")));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, SohGui::T("Touch Button Assignments"), WIDGET_SEPARATOR_TEXT)
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; });
    static const std::map<int32_t,const char*> touchCStickModes = {{0,SohGui::T("C-buttons")},{1,SohGui::T("Camera")}};
    AddWidget(path,SohGui::T("C-stick Mode"),WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("TouchControls.GameCubeStickCamera"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) != 2; })
        .Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(ComboboxOptions().DefaultIndex(0).ComboMap(touchCStickModes).Tooltip(
            SohGui::T("C-buttons or camera, never both. Camera requires Free Camera in Controls. "
            "During ocarina play, follows Right Stick Ocarina Playback.")));
    AddWidget(path, SohGui::T("Enable Manual Jump (Experimental)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("ManualJump"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .Callback([](WidgetInfo&) { SetMobileIntegratedTouch(); })
        .Options(CheckboxOptions().Tooltip(
            SohGui::T("The existing Manual Jump enhancement. Enables grounded jumps and disables automatic ledge jumps. "
            "Touch button choices below are separate from physical controller bindings.")));
    static const std::map<int32_t,const char*> touchJumpButtons[3] = {
        {{0,SohGui::T("Off")},{1,SohGui::T("C-left")},{2,SohGui::T("C-down")},{3,SohGui::T("C-right")}},
        {{0,SohGui::T("Off")},{1,"X"},{2,"Y"},{3,"Z"}},
        {{0,SohGui::T("Off")},{1,"X"},{2,"Y"},{3,SohGui::T("ZR")}}
    };
    for (int style=1; style<=3; ++style) {
        AddWidget(path,SohGui::T("Jump Button##TouchJump")+std::to_string(style),WIDGET_CVAR_COMBOBOX)
            .CVar(TouchHud::JumpCvar(style))
            .PreFunc([style](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) != style; })
            .RaceDisable(false)
            .Callback([](WidgetInfo&) {
                SetMobileIntegratedTouch();
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            })
            .Options(ComboboxOptions().DefaultIndex(0).ComboMap(touchJumpButtons[style-1]).Tooltip(
                SohGui::T("Manual Jump takes priority over this touch button's item assignment while enabled. "
                "Off restores its saved assignment. If this button was Navi, Navi returns to the Fairy/C-up control. "
                "Physical controller bindings are unchanged.")));
    }
    static const std::map<int32_t,const char*> touchVaultModes = {{0,SohGui::T("Automatic")},{1,SohGui::T("Manual")}};
    AddWidget(path,SohGui::T("Vaulting Mode"),WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_ENHANCEMENT("ManualJumpVaultMode"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .Options(ComboboxOptions().DefaultIndex(1).ComboMap(touchVaultModes).Tooltip(
            SohGui::T("The shared Manual Jump gameplay option: Automatic keeps native vaults and short step-ups. "
            "Manual requires Jump while moving into these obstacles, with a 180 ms buffer. "
            "Tall climbs and A-button climbing remain unchanged. Manual Jump must be enabled.")));
    AddWidget(path, SohGui::T("Navi Button"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("TouchControls.GameCubeNaviLocation"))
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) != 2; })
        .RaceDisable(false)
        .Callback([](WidgetInfo&) {
            int location = CVarGetInteger(CVAR_SETTING("TouchControls.GameCubeNaviLocation"), 0);
            if (location >= 0 && location <= 2) {
                const int destinations[] = {14, 9, 3};
                int destination = destinations[location];
                int displaced = touchBindingSnapshot[2][destination];
                bool moved = displaced == TouchHud::Navi;
                for (int i=0; i<TouchHud::BindingCount; ++i) if (i != destination && touchBindingSnapshot[2][i] == TouchHud::Navi) {
                    CVarSetInteger(TouchHud::BindingCvar(2, i), moved ? TouchHud::Disabled : displaced);
                    moved = true;
                }
                CVarSetInteger(TouchHud::BindingCvar(2, destination), TouchHud::Navi);
            }
            SetMobileIntegratedTouch();
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        })
        .Options(ComboboxOptions().DefaultIndex(0).ComboMap(touchNaviLocationMap).Tooltip(
            SohGui::T("Defaults to the small Fairy button. D-pad Up and Z swap their current function with Navi, "
            "so no item input is lost. Physical controllers are unchanged.")));
    static const char* labels[3][TouchHud::BindingCount] = {
        {"A", "B", "C-left", "C-down", "C-right", "C-up", "Z", "L", "R", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Start", "Fairy / utility", "Map"},
        {"A", "B", "Y", "Z", "X", "C-up", "L", "Extra", "R", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Start", "Fairy / utility", "Map"},
        {"A", "B", "X", "Y", "ZR", "Fairy", "ZL", "L", "R", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Start", "Fairy / utility", "Map"}
    };
    for (int style=1; style<=3; ++style) for (int i=0; i<TouchHud::BindingCount; ++i) {
        AddWidget(path, std::string(labels[style-1][i]) + "##TouchBinding" + std::to_string(style) + "_" + TouchHud::Keys[i], WIDGET_CVAR_COMBOBOX)
            .CVar(TouchHud::BindingCvar(style, i))
            .PreFunc([style, i](WidgetInfo& info) {
                info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) != style ||
                    (i == 14 && style != 2) ||
                    (i == 15 && style == 1 && !CVarGetInteger(CVAR_CHEAT("MoonJumpOnL"),0));
                bool jumpOverride = CVarGetInteger(CVAR_ENHANCEMENT("ManualJump"),0) &&
                    !CVarGetInteger(CVAR_SETTING("DisableChanges"),0) &&
                    TouchHud::JumpIndex(style,CVarGetInteger(TouchHud::JumpCvar(style),0)) == i;
                info.options->disabled = jumpOverride;
                if (jumpOverride) info.options->disabledTooltip = "Manual Jump currently overrides this touch button. Choose Off in Jump Button to restore this assignment.";
            })
            .RaceDisable(false)
            .Callback([style, i](WidgetInfo&) {
                int chosen = CVarGetInteger(TouchHud::BindingCvar(style, i), TouchHud::DefaultAction(style, i));
                // Swap functions instead of silently duplicating an item/prompt anchor.
                if (chosen != TouchHud::Disabled) for (int j=0; j<TouchHud::BindingCount; ++j) {
                    if (j != i && touchBindingSnapshot[style][j] == chosen)
                        CVarSetInteger(TouchHud::BindingCvar(style, j), touchBindingSnapshot[style][i]);
                }
                SetMobileIntegratedTouch();
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            })
            .Options(ComboboxOptions().DefaultIndex(TouchHud::DefaultAction(style, i)).ComboMap(touchActionMap).Tooltip(
                SohGui::T("Touch-only assignment for this preset. Selecting an assigned action swaps the two touch buttons. "
                "Item icons and prompts follow these assignments. Physical controller bindings are unchanged. "
                "M1/M2 use the existing shared modifier effects. Warning: M2 resets the game by default; "
                "check Settings > General > Reset Button Combination before assigning it.")));
    }
    AddWidget(path, SohGui::T("Restore Default Assignments"), WIDGET_BUTTON)
        .PreFunc([](WidgetInfo& info) { info.isHidden = CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle) == 0; })
        .RaceDisable(false)
        .Callback([](WidgetInfo&) {
            int style = std::clamp(CVarGetInteger(CVAR_SETTING("TouchControls.Style"), TouchHud::DefaultStyle), 1, 3);
            for (int i=0; i<TouchHud::BindingCount; ++i)
                CVarSetInteger(TouchHud::BindingCvar(style, i), TouchHud::DefaultAction(style, i));
            CVarSetInteger(TouchHud::JumpCvar(style), 0);
            SetMobileIntegratedTouch();
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        }).Options(ButtonOptions().Tooltip(SohGui::T("Restores only this preset's touch assignments. Positions, sizes and physical controllers are unchanged.")));

    // Keep the platform's persisted overlay state aligned with the native CVars after relaunches.
    SetMobileTouchFaceButtonLayout(CVarGetInteger(CVAR_SETTING("TouchControls.FaceButtonLayout"), 0));
    SetMobileIntegratedTouch();
    SetMobileTouchLeftStickFloating(
        CVarGetInteger(CVAR_SETTING("TouchControls.FloatingLeftStick"), 1) != 0);
#ifdef __ANDROID__
    CallAndroidActivityInt("setTouchButtonImagesFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonImages"), 1));
    CallAndroidActivityInt("setTouchButtonOpacityFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonOpacity"), 100));
#endif
    SetMobileTouchControlsDisabled(CVarGetInteger(CVAR_SETTING("TouchControls.Disabled"), 0) != 0);
#endif

    // Input Viewer
    path.sidebarName = "Input Viewer";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 3);
    AddWidget(path, T("Input Viewer"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Toggle Input Viewer"), WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_WINDOW("InputViewer"))
        .RaceDisable(false)
        .WindowName("Input Viewer")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip(T("Toggles the Input Viewer.")).EmbedWindow(false));

    AddWidget(path, T("Input Viewer Settings"), WIDGET_SEPARATOR_TEXT);
    AddWidget(path, T("Popout Input Viewer Settings"), WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_WINDOW("InputViewerSettings"))
        .RaceDisable(false)
        .WindowName("Input Viewer Settings")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip(T("Enables the separate Input Viewer Settings Window.")));

    // Notifications
    path.sidebarName = "Notifications";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 3);
    AddWidget(path, T("Position"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("Notifications.Position"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip(T("Which corner of the screen notifications appear in."))
                     .ComboMap(notificationPosition)
                     .DefaultIndex(3));
    AddWidget(path, T("Duration (seconds):"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("Notifications.Duration"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip(T("How long notifications are displayed for."))
                     .Format("%.1f")
                     .Step(0.1f)
                     .Min(3.0f)
                     .Max(30.0f)
                     .DefaultValue(10.0f));
    AddWidget(path, T("Background Opacity"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("Notifications.BgOpacity"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip(T("How opaque the background of notifications is."))
                     .DefaultValue(0.5f)
                     .IsPercentage());
    AddWidget(path, T("Size:"), WIDGET_CVAR_SLIDER_FLOAT)
        .CVar(CVAR_SETTING("Notifications.Size"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip(T("How large notifications are."))
                     .Format("%.1f")
                     .Step(0.1f)
                     .Min(1.0f)
                     .Max(5.0f)
                     .DefaultValue(1.8f));
    AddWidget(path, T("Test Notification"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Notification::Emit({
                .itemIcon = "__OTR__textures/icon_item_24_static/gQuestIconGoldSkulltulaTex",
                .prefix = "This",
                .message = "is a",
                .suffix = "test.",
            });
        })
        .Options(ButtonOptions().Tooltip(T("Displays a test notification.")));
    AddWidget(path, T("Mute Notification Sound"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("Notifications.Mute"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(T("Prevent notifications from playing a sound.")));

    // Mod Menu
    path.sidebarName = "Mod Menu";
    AddSidebarEntry("Settings", path.sidebarName, 1);
    AddWidget(path, T("Popout Mod Menu Window"), WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_WINDOW("ModMenu"))
        .WindowName("Mod Menu")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip(T("Enables the separate Mod Menu Window.")));
}

} // namespace SohGui
