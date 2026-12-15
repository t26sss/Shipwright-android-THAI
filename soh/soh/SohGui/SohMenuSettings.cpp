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
#ifdef __ANDROID__
#include <jni.h>
#include <SDL2/SDL.h>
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

#if defined(__ANDROID__)
static const std::map<int32_t, const char*> touchFaceButtonLayoutMap = {
    { 0, T("ABXY (Nintendo)") },
    { 1, T("BAYX (Xbox)") },
    { 2, T("GC Layout") },
};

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

static void SetAndroidTouchControlsDisabled(bool disabled) {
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
}

static void SetAndroidTouchFaceButtonLayout(int32_t layout) {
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
}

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

static void SetAndroidTouchLeftStickFloating(bool floating) {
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
}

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
    static const std::map<int32_t, const char*> uiLanguageOptions = { { 0, "English" }, { 1, "ไทย (Thai)" } };
    AddWidget(path, "Menu Language / ภาษาเมนู", WIDGET_CVAR_COMBOBOX)
        .CVar("gSettings.UILanguage")
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip("Restart the game to apply the new language.\nต้องเปิดเกมใหม่เพื่อเปลี่ยนภาษาเมนู")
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
#else
    AddWidget(path, T("Open App Files Folder"), WIDGET_BUTTON)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            std::string filesPath = Ship::Context::GetRawInstance()->GetAppDirectoryPath();
            SDL_OpenURL(std::string("file:///" + std::filesystem::absolute(filesPath).string()).c_str());
        })
        .Options(ButtonOptions().Tooltip(T("Opens the folder that contains the save and mods folders, etc.")));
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
                            .Min(0.65f)
                            .Max(2.5f)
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
    AddWidget(path, T("Manual Jump (Experimental)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("ManualJump"))
        .Options(CheckboxOptions().Tooltip(T("Experimental: enable grounded jumps with your Jump binding. Disabled by "
                                          "default and during race lockout. Configure the button in Manual Jump Bindings.")));
    AddWidget(path, T("Manual Jump Bindings"), WIDGET_BUTTON)
        .Callback([](WidgetInfo& info) {
            auto window = std::dynamic_pointer_cast<SohInputEditorWindow>(
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow("Configure Controller"));
            if (window != nullptr) {
                window->OpenManualJumpMenu();
            }
        })
        .Options(ButtonOptions().Size(Sizes::Inline));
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

#if defined(__ANDROID__)
    // Touch Controls
    path.sidebarName = "Touch Controls";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 2);
    AddWidget(path, T("Touch Face Buttons"), WIDGET_CVAR_COMBOBOX)
        .CVar(CVAR_SETTING("TouchControls.FaceButtonLayout"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SetAndroidTouchFaceButtonLayout(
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
            SetAndroidTouchLeftStickFloating(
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
    AddWidget(path, T("Circular Minimap Size: %d %%"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchMinimapSize"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(50).Max(200).DefaultValue(100).ShowButtons(true).Format(""));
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
    AddWidget(path, T("Disable Touch Controls"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("TouchControls.Disabled"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            SetAndroidTouchControlsDisabled(CVarGetInteger(CVAR_SETTING("TouchControls.Disabled"), 0) != 0);
        })
        .Options(CheckboxOptions().Tooltip(T("Hides the Android touch controls and eye button.")));

    // Keep Android's persisted overlay state aligned with the native CVars after relaunches.
    SetAndroidTouchFaceButtonLayout(CVarGetInteger(CVAR_SETTING("TouchControls.FaceButtonLayout"), 0));
    SetAndroidTouchLeftStickFloating(
        CVarGetInteger(CVAR_SETTING("TouchControls.FloatingLeftStick"), 1) != 0);
    CallAndroidActivityInt("setTouchButtonImagesFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonImages"), 1));
    CallAndroidActivityInt("setTouchButtonOpacityFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonOpacity"), 100));
    SetAndroidTouchControlsDisabled(CVarGetInteger(CVAR_SETTING("TouchControls.Disabled"), 0) != 0);
#endif

    // Input Viewer
    path.sidebarName = "Input Viewer";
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
