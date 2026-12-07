#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 mod_menu_touch.py
# ปรับเมนูม็อดให้ใช้บนมือถือง่ายขึ้น:
#  1) มีช่องติ๊กหน้าม็อดแต่ละตัว เปิด/ปิดทีละตัวได้ (ม็อดที่ปิดจะแสดงเป็นสีจางอยู่ใต้รายการ และจำค่าไว้ ไม่ถูกเปิดกลับเอง)
#  2) ลากนิ้วขึ้น/ลงในรายการเพื่อเลื่อนได้ (เดิมการลากไปกลายเป็นลากเลือกกล่อง/ลากสลับ จึงเลื่อนไม่ได้)
#  3) ปุ่มลูกศรเลื่อนลำดับใหญ่ขึ้นตามความสูงของแถว
#  4) แปลข้อความสีเหลืองในหน้านี้เป็นไทย + เพิ่มคำอธิบายการติ๊ก
# หลังติ๊ก ต้องกด "ใช้ & ปิด" เพื่อบันทึก (เกมต้องเปิดใหม่ถึงจะมีผล เหมือนเดิม)
import sys
FILES = {
 'mm': 'soh/soh/Enhancements/mod_menu.cpp',
 'tt': 'soh/soh/SohGui/ThaiTable.inc',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'DisabledMods' in data['mm']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ helpers + forward declarations
rep('mm', '#include <cctype>\n', '#include <cctype>\n#include <cmath>\n', 'include-cmath')
rep('mm', '#include <ship/Context.h>\n', '#include <ship/Context.h>\n#include <imgui_internal.h> // ClearActiveID, used by the touch scrolling below\n', 'include-imgui')

rep('mm', 'static int dragSourceIndex = -1;\n',
'''extern bool editing; // defined further down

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
''', 'helpers')

# ------------------------------------------------------------------ persist which mods the user switched off
rep('mm', '#define CVAR_ENABLED_MODS_VALUE CVarGetString(CVAR_ENABLED_MODS_NAME, CVAR_ENABLED_MODS_DEFAULT)\n',
 '#define CVAR_ENABLED_MODS_VALUE CVarGetString(CVAR_ENABLED_MODS_NAME, CVAR_ENABLED_MODS_DEFAULT)\n'
 '// Mods the user switched off. They stay in the mods folder but are not loaded, and are not switched back on by the\n'
 '// "new mod found" step below.\n'
 '#define CVAR_DISABLED_MODS_NAME CVAR_SETTING("DisabledMods")\n', 'cvar')

rep('mm', '''    CVarSetString(CVAR_ENABLED_MODS_NAME, s.c_str());
''', '''    CVarSetString(CVAR_ENABLED_MODS_NAME, s.c_str());

    std::string disabled = "";
    for (auto& modPath : disabledModFiles) {
        disabled += modPath + SEPARATOR;
    }
    if (disabled.length() != 0) {
        disabled.pop_back();
    }
    CVarSetString(CVAR_DISABLED_MODS_NAME, disabled.c_str());
''', 'save')

rep('mm', 'std::vector<std::string>& GetModFiles(bool enabled) {\n',
'''std::vector<std::string> GetDisabledModsFromCVar() {
    std::string disabledModsCVarValue = CVarGetString(CVAR_DISABLED_MODS_NAME, "");
    if (disabledModsCVarValue.empty())
        return {};
    return StringHelper::Split(disabledModsCVarValue, SEPARATOR);
}

std::vector<std::string>& GetModFiles(bool enabled) {
''', 'getter')

rep('mm', '''    bool changed = false;
    std::string modsPath = Ship::Context::LocateFileAcrossAppDirs("mods", appShortName);
''', '''    bool changed = false;
    const std::vector<std::string> persistedDisabled = GetDisabledModsFromCVar();
    std::string modsPath = Ship::Context::LocateFileAcrossAppDirs("mods", appShortName);
''', 'scan-start')

rep('mm', '''                bool enabled = SohUtils::Contains(filename, enabledModFiles);
                if (!enabled) {
                    tempMods.emplace(p.path().lexically_normal().generic_string(), filename);
                }
''', '''                bool enabled = SohUtils::Contains(filename, enabledModFiles);
                bool userDisabled = !enabled && SohUtils::Contains(filename, persistedDisabled);
                if (userDisabled) {
                    if (!SohUtils::Contains(filename, disabledModFiles)) {
                        disabledModFiles.push_back(filename);
                    }
                } else if (!enabled) {
                    tempMods.emplace(p.path().lexically_normal().generic_string(), filename);
                }
''', 'scan-loop')

rep('mm', '''        if (changed) {
            SetEnabledModsCVarValue();
        }
    }
}

extern "C" void gfx_texture_cache_clear();
''', '''        if (changed) {
            SetEnabledModsCVarValue();
        }
    }
    AfterModChange();
}

extern "C" void gfx_texture_cache_clear();
''', 'scan-end')

# ------------------------------------------------------------------ the list
rep('mm', '''    if (enabled) {
        UpdateBoxSelection();
        modRowBounds.clear();
    }
''', '''    // Toggled by the checkbox in a row; applied after the loop because it changes the lists being drawn.
    std::string toggleFile;
    bool toggleToEnabled = false;

    if (enabled) {
        if (editing && !TouchModUI()) {
            UpdateBoxSelection();
        }
        modRowBounds.clear();
    }
''', 'draw-start')

rep('mm', '''        if (enabled) {
            ImGui::BeginGroup();
        }
''', '''        if (enabled) {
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
''', 'checkbox')

rep('mm', '''        if (enabled) {
            // ImGui::SameLine();
            if (i == selectedModFiles.size() - 1) {''', '''        if (enabled) {
            ImGui::BeginDisabled(!editing); // arrows and selection only while editing
            // ImGui::SameLine();
            if (i == selectedModFiles.size() - 1) {''', 'arrows-start')

rep('mm', 'ICON_FA_ARROW_UP, ImVec2(25, 25)', 'ICON_FA_ARROW_UP, ModArrowSize()', 'arrow-up')
rep('mm', 'ICON_FA_ARROW_DOWN, ImVec2(25, 25)', 'ICON_FA_ARROW_DOWN, ModArrowSize()', 'arrow-down')

rep('mm', '''            ImGui::PopID();
        } else {
            ImGui::Text("%s", displayName.c_str());
        }
''', '''            ImGui::PopID();
            ImGui::EndDisabled();
        } else {
            ImGui::TextDisabled("%s", displayName.c_str());
        }
''', 'name-end')

rep('mm', '            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {\n',
 '            if (editing && !TouchModUI() && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {\n', 'drag-source')

rep('mm', '''    if (madeAnyChange) {
        std::iter_swap(selectedModFiles.begin() + switchFromIndex, selectedModFiles.begin() + switchToIndex);
        ClearSelectedMods();
        AfterModChange();
    }
}
''', '''    if (madeAnyChange) {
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
''', 'toggle-apply')

# ------------------------------------------------------------------ window
rep('mm', '\n    DrawCustomMusicSummary();\n\n',
 '''
    ImGui::TextWrapped("%s", SohGui::T("Tick a mod to turn it on, untick to turn it off. Press Apply & Close to save "
                                       "(the game must restart for mods to change)."));
    DrawCustomMusicSummary();

''', 'hint')

rep('mm', '''                                      enabledModFiles.clear();
                                      ClearSelectedMods();''', '''                                      enabledModFiles.clear();
                                      disabledModFiles.clear();
                                      ClearSelectedMods();''', 'clear-list')

rep('mm', '    ImGui::BeginDisabled(!editing);\n    if (ImGui::BeginTable("tableMods"',
 '    if (ImGui::BeginTable("tableMods"', 'table-begin')

rep('mm', '''        if (ImGui::BeginChild("Enabled Mods", ImVec2(0, -8))) {
            DrawMods(true);

            ImGui::EndChild();
        }
''', '''        if (ImGui::BeginChild("Enabled Mods", ImVec2(0, -8))) {
            DrawMods(true);
            if (!disabledModFiles.empty()) {
                ImGui::Separator();
                ImGui::TextDisabled("%s", SohGui::T("Disabled Mods"));
                DrawMods(false);
            }
            ModListTouchScroll();

            ImGui::EndChild();
        }
''', 'child')

rep('mm', '''        ImGui::EndTable();
    }
    ImGui::EndDisabled();
}
''', '''        ImGui::EndTable();
    }
}
''', 'table-end')

# ------------------------------------------------------------------ Thai
rep('tt', '{ "Enabled Mods", "ม็อดที่เปิดใช้" },\n',
 '{ "Enabled Mods", "ม็อดที่เปิดใช้" },\n'
 '{ "Disabled Mods", "ม็อดที่ปิดใช้งาน" },\n'
 '{ "Tick a mod to turn it on, untick to turn it off. Press Apply & Close to save (the game must restart for mods to change).", '
 '"ติ๊กที่หน้าม็อดเพื่อเปิด เอาติ๊กออกเพื่อปิด กด \\"ใช้ & ปิด\\" เพื่อบันทึก (ต้องเปิดเกมใหม่ม็อดถึงจะเปลี่ยน)" },\n'
 '{ "Mods are currently not reloaded at runtime. Close and re-open Ship for the changes to take effect.\\nDrag ordering for the enabled list is available.\\nMod priority is top to bottom. They override mods listed below them.", '
 '"ตอนนี้ม็อดยังไม่โหลดใหม่ระหว่างเล่น ปิดแล้วเปิดเกมใหม่เพื่อให้การเปลี่ยนแปลงมีผล\\nใช้ลูกศรขึ้น/ลงเพื่อเรียงลำดับม็อดที่เปิดใช้\\nลำดับม็อดมีผลจากบนลงล่าง ตัวที่อยู่บนจะทับตัวที่อยู่ล่าง" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: เมนูม็อดมีช่องติ๊กต่อม็อด และลากนิ้วเลื่อนรายการได้')
