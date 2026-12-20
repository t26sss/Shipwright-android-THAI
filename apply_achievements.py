#!/usr/bin/env python3
"""Apply the Achievements system to a Shipwright-android-THAI checkout (Termux friendly).

Usage (from the repo root, the folder that contains `soh/`):
    python3 apply_achievements.py ~/storage/shared/Download/achievements-system.zip

It only ADDS things, so your Thai menu translation is left untouched:
  1. copies soh/soh/Enhancements/Achievements/* and the icon PNGs from the zip
  2. inserts a few lines into soh/soh/SohGui/SohGui.cpp
  3. inserts one menu entry into soh/soh/SohGui/SohMenuEnhancements.cpp
Running it twice is safe.
"""
import sys, os, zipfile

if len(sys.argv) != 2:
    sys.exit(__doc__)
zip_path = os.path.expanduser(sys.argv[1])
if not os.path.isdir("soh/soh/SohGui"):
    sys.exit("Run this from the repo root (the folder that contains soh/).")

# 1. copy the new files (code + icons)
prefixes = ("soh/soh/Enhancements/Achievements/", "soh/assets/custom/textures/achievements/")
with zipfile.ZipFile(zip_path) as z:
    names = [n for n in z.namelist() if n.startswith(prefixes) and not n.endswith("/")]
    if not names:
        sys.exit("Achievements files not found in the zip.")
    for n in names:
        os.makedirs(os.path.dirname(n), exist_ok=True)
        with open(n, "wb") as f:
            f.write(z.read(n))
    print("copied", len(names), "files")

def edit(path, fn):
    with open(path, encoding="utf-8") as f:
        s = f.read()
    new = fn(s)
    if new != s:
        with open(path, "w", encoding="utf-8") as f:
            f.write(new)
        print("patched", path)
    else:
        print("unchanged", path)

# 2. SohGui.cpp
def gui(s):
    def rep(old, add, marker, s):
        if marker in s:
            return s
        if old not in s:
            sys.exit("Could not find in SohGui.cpp: " + old.strip())
        return s.replace(old, old + add, 1)
    # list window
    s = rep('#include "soh/Enhancements/gameplaystatswindow.h"\n',
            '#include "soh/Enhancements/Achievements/Achievements.h"\n',
            'Achievements/Achievements.h', s)
    s = rep('std::shared_ptr<GameplayStatsWindow> mGameplayStatsWindow;\n',
            'std::shared_ptr<Achievements::Window> mAchievementsWindow;\n',
            'Achievements::Window> mAchievementsWindow;', s)
    s = rep('        mGameplayStatsWindow,\n', '        mAchievementsWindow,\n',
            '        mAchievementsWindow,', s)
    s = rep('    gui->AddGuiWindow(mGameplayStatsWindow);\n',
            '    mAchievementsWindow =\n'
            '        std::make_shared<Achievements::Window>(CVAR_WINDOW("Achievements"), "Achievements", ImVec2(420, 520));\n'
            '    gui->AddGuiWindow(mAchievementsWindow);\n',
            'gui->AddGuiWindow(mAchievementsWindow);', s)
    s = rep('    mGameplayStatsWindow = nullptr;\n', '    mAchievementsWindow = nullptr;\n',
            'mAchievementsWindow = nullptr;', s)
    # toast overlay (always visible)
    s = rep('std::shared_ptr<Achievements::Window> mAchievementsWindow;\n',
            'std::shared_ptr<Achievements::ToastWindow> mAchievementToastWindow;\n',
            'Achievements::ToastWindow> mAchievementToastWindow;', s)
    s = rep('        mAchievementsWindow,\n', '        mAchievementToastWindow,\n',
            '        mAchievementToastWindow,', s)
    s = rep('    gui->AddGuiWindow(mAchievementsWindow);\n',
            '    mAchievementToastWindow = std::make_shared<Achievements::ToastWindow>(CVAR_WINDOW("AchievementToast"),\n'
            '                                                                           "Achievement Toast Window");\n'
            '    gui->AddGuiWindow(mAchievementToastWindow);\n'
            '    mAchievementToastWindow->Show();\n',
            'gui->AddGuiWindow(mAchievementToastWindow);', s)
    s = rep('    mAchievementsWindow = nullptr;\n', '    mAchievementToastWindow = nullptr;\n',
            'mAchievementToastWindow = nullptr;', s)
    return s
edit("soh/soh/SohGui/SohGui.cpp", gui)

# 3. Menu entry (inserted before the Time Splits section, works with or without T())
block = '''    // Achievements
    path.sidebarName = "Achievements";
    AddSidebarEntry("Enhancements", path.sidebarName, 1);
    AddWidget(path, "Popout Achievements Window", WIDGET_WINDOW_BUTTON)
        .CVar(CVAR_WINDOW("Achievements"))
        .RaceDisable(false)
        .WindowName("Achievements")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Shows the list of achievements and your progress."));

'''
def menu(s):
    if '"Popout Achievements Window"' in s:
        return s
    lines = s.split("\n")
    for i, l in enumerate(lines):
        if l.strip() == "// Time Splits":
            lines[i:i] = block.rstrip("\n").split("\n") + [""]
            return "\n".join(lines)
    sys.exit("Could not find the '// Time Splits' comment in SohMenuEnhancements.cpp.\n"
             "Paste the block from this script (variable `block`) above any other\n"
             "'path.sidebarName = ...' section by hand.")
edit("soh/soh/SohGui/SohMenuEnhancements.cpp", menu)
print("done")
