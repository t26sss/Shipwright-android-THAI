#!/usr/bin/env python3
# Resolves the low-risk merge conflicts of Shipwright-android-THAI (9.3.1 -> 9.3.2-ports.3).
# Run from the repo root (~/soh-931) while the merge is still in progress.
# All-or-nothing: if any file does not match what is expected, nothing is written.
import re, sys

PAT = re.compile(r'^<<<<<<< [^\n]*\n(.*?)^=======\n(.*?)^>>>>>>> [^\n]*\n', re.S | re.M)

PLAN = {}

# ManualJump.cpp: keep both include sets
PLAN['soh/soh/Enhancements/ManualJump/ManualJump.cpp'] = ['both']

# SohInputEditorWindow.cpp: includes from both; Manual Jump UI moved to Enhancements in 9.3.2 -> drop old block
PLAN['soh/soh/Enhancements/controls/SohInputEditorWindow.cpp'] = ['both', 'theirs']

# CosmeticsEditor.cpp: new condition from 9.3.2 + Thai T()
PLAN['soh/soh/Enhancements/cosmetics/CosmeticsEditor.cpp'] = [
r'''    if (ControllerHud_DpadEquipsEnabled() && ImGui::CollapsingHeader(SohGui::T("DPad items position"))) {
''']

# SohStatsWindow.cpp: Android/tvOS platform lines from 9.3.2 + Thai T()
PLAN['soh/soh/Enhancements/debugger/SohStatsWindow.cpp'] = [
r'''#if defined(__ANDROID__)
    ImGui::Text("%s", SohGui::T("Platform: Android"));
#elif defined(__TVOS__)
    ImGui::Text("%s", SohGui::T("Platform: tvOS"));
#elif defined(_WIN32)
    ImGui::Text("%s", SohGui::T("Platform: Windows"));
''']

# SohMenu.cpp: both includes
PLAN['soh/soh/SohGui/SohMenu.cpp'] = ['both']

# SohMenuEnhancements.cpp
PLAN['soh/soh/SohGui/SohMenuEnhancements.cpp'] = [
# 1: Manual Jump now lives here (9.3.2), wrapped in T()
r'''    AddWidget(path, T("Manual Jump"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("ManualJump"))
        .Callback([](WidgetInfo&) { ManualJump_EnsureDefaultBinding(); })
        .Options(CheckboxOptions().Tooltip(
            T("Enable experimental manual jumping instead of automatic ledge jumps. "
              "For physical controllers, defaults to left-stick click (L3) when no Jump binding exists. "
              "Change the controller binding and vaulting options under Settings > Controls > Manual Jump. "
              "Configure touch Jump assignments under Settings > Touch Controls.")));

    AddWidget(path, T("Allow Dropping Throw-Only Objects"), WIDGET_CVAR_CHECKBOX)
''',
# 2: "1.0 King Zora" replaces "Early Eyeball Frog" (9.3.2), wrapped in T()
r'''            T("Restore a bug from NTSC 1.0 that allows bypassing Bongo Bongo's intro cutscene to quickly kill him.")));
    AddWidget(path, T("1.0 King Zora"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("EarlyEyeballFrog"))
        .Options(CheckboxOptions().Tooltip(T("Restores King Zora to his NTSC 1.0/1.1 functionality.\n"
                                           "This allows for multiple glitches including \"Early Eyeball Frog\" "
                                           "(which allows you to obtain the eyeball frog from King Zora instead of the "
                                           "Zora Tunic by Holding Shield) and Text Transfer Glitch.\n"
                                           "However this reintroduces harmful glitches with King Zora as well that "
                                           "cause him to temporaraly become non-functional.")));
    AddWidget(path, T("Child Hookshot Softlock"), WIDGET_CVAR_CHECKBOX)
''']

def pick(ours, theirs, choice):
    if choice == 'ours': return ours
    if choice == 'theirs': return theirs
    if choice == 'both': return ours + theirs
    return choice

def main():
    results = {}
    for path, plan in PLAN.items():
        try:
            text = open(path, encoding='utf-8').read()
        except OSError as e:
            print('ERROR cannot read', path, e); return 1
        blocks = list(PAT.finditer(text))
        if len(blocks) != len(plan):
            print(f'ERROR {path}: found {len(blocks)} conflicts, expected {len(plan)}. Nothing written.')
            return 1
        out, last = [], 0
        for m, choice in zip(blocks, plan):
            out.append(text[last:m.start()])
            out.append(pick(m.group(1), m.group(2), choice))
            last = m.end()
        out.append(text[last:])
        new = ''.join(out)
        if re.search(r'^(<<<<<<<|=======|>>>>>>>)', new, re.M):
            print(f'ERROR {path}: markers still present. Nothing written.'); return 1
        results[path] = new
    for path, new in results.items():
        open(path, 'w', encoding='utf-8').write(new)
        print('resolved', path)
    return 0

sys.exit(main())
