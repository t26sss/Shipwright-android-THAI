#!/usr/bin/env python3
# Resolves the 4 touch-system merge conflicts of Shipwright-android-THAI (9.3.1 -> 9.3.2-ports.3).
# Strategy: keep the Thai fork's Classic touch system AND take linkzenic's new Integrated touch system / Controller HUD.
# Run from the repo root (~/soh-931) while the merge is still in progress.
# All-or-nothing: if any file does not match what is expected, nothing is written.
import re, sys

PAT = re.compile(r'^<<<<<<< [^\n]*\n(.*?)^=======\n(.*?)^>>>>>>> [^\n]*\n', re.S | re.M)

def drop_last_line(s):
    lines = s.splitlines(True)
    return ''.join(lines[:-1]), lines[-1]

def once(s, old, new):
    if s.count(old) != 1:
        raise ValueError('expected exactly one occurrence of: ' + old.strip()[:60])
    return s.replace(old, new)

# ---------------------------------------------------------------- SohMenuSettings.cpp
def sm1(o, t):
    head, last = drop_last_line(o)
    assert 'SetAndroidTouchControlsDisabled' in last
    return head + t

def sm2(o, t):
    head, last = drop_last_line(o)
    assert 'SetAndroidTouchLeftStickFloating' in last
    return '#ifdef __ANDROID__\n' + head.rstrip('\n') + '\n#endif\n\n' + t

def sm3(o, t):
    return t + o

def sm6(o, t):
    for a, b in [
        ('AddWidget(path, "Touch Controller Style"', 'AddWidget(path, T("Touch Controller Style")'),
        ('AddWidget(path, "Edit Integrated Touch Layout"', 'AddWidget(path, T("Edit Integrated Touch Layout")'),
        ('AddWidget(path, "Size"', 'AddWidget(path, T("Size")'),
        ('AddWidget(path, "Opacity"', 'AddWidget(path, T("Opacity")'),
        ('AddWidget(path, "Touch Face Buttons"', 'AddWidget(path, T("Touch Face Buttons")'),
        ('            "Classic preserves the existing controls and HUD. Integrated presets place live item icons on the touch buttons."));',
         '            T("Classic preserves the existing controls and HUD. Integrated presets place live item icons on the touch buttons.")));'),
    ]:
        t = once(t, a, b)
    return t

SM7_MID = r'''    AddWidget(path, T("Transparent Sticks"), WIDGET_CVAR_CHECKBOX)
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
'''
def sm7(o, t):
    head, last = drop_last_line(o)
    assert 'Disable Touch Controls' in last
    assert 'Transparent Sticks' in t and 'Floating Right Stick' in t
    return head + SM7_MID + last

SM8 = r'''        .Options(CheckboxOptions().Tooltip(T("Hides the touch controls and eye button.")));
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
'''

SM9 = r'''#ifdef __ANDROID__
    CallAndroidActivityInt("setTouchButtonImagesFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonImages"), 1));
    CallAndroidActivityInt("setTouchButtonOpacityFromNative",
                           CVarGetInteger(CVAR_SETTING("TouchControls.ButtonOpacity"), 100));
#endif
    SetMobileTouchControlsDisabled(CVarGetInteger(CVAR_SETTING("TouchControls.Disabled"), 0) != 0);
'''

SM4 = r'''        .Options(ButtonOptions().Tooltip(T("Choose where Android stores saves, mods, settings, and support files.")));
#elif !defined(__IOS__)
    AddWidget(path, T("Open App Files Folder"), WIDGET_BUTTON)
'''

# ---------------------------------------------------------------- z_map_exp.c
def zm(o, t):
    marker = '                if ((CHECK_BTN_ALL(play->state.input[0].press.button, BTN_L))'
    i = o.index(marker)
    return o[:i] + t     # keep the Thai minimap tap-rect update, use the new map-toggle condition

# ---------------------------------------------------------------- z_parameter.c
def zp_c(first_line, o):
    lines = o.splitlines(True)
    return first_line + ''.join(lines[1:])

def zp_amo(o, t):
    return once(o, '        } else {\n',
        '        } else if (!ControllerHud_DrawAmmo(play, button, i ? (void*)_gAmmoDigit0Tex[i] : NULL,\n'
        '                                           (void*)_gAmmoDigit0Tex[ammo])) {\n')

ZP9 = r'''            // THAI: remember where the D-pad is so the pause menu can be tapped there
            TouchMenu_SetHudButton(6, DpadPosX + 16.0f, DpadPosY + 16.0f, 255.0f);
            gDPSetPrimColor(OVERLAY_DISP++, 0, 0, dPadColor.r, dPadColor.g, dPadColor.b, TouchActions_ItemBoxMode() ? 0 : dpadAlpha);
            if (fullUi && !TouchHud_IsActive() && !ControllerHud_DrawDpad(play, dpadAlpha)) {
'''
ZP10 = r'''        if (fullUi) {
            // THAI: remember where the A button is so the pause menu can be tapped there
            TouchMenu_SetHudButton(0, PosX_BtnA + 23.0f, PosY_BtnA + 23.0f, interfaceCtx->aAlpha);
        }
        if (fullUi && !TouchHud_IsActive() && !ControllerHud_IsActive()) {
'''

# ---------------------------------------------------------------- MainActivity.java
MA7 = r'''        if (leftJoystick != null && leftJoystickKnob != null) {
            centerLeftKnob();
            boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
            if (!touchEditMode) {
                leftJoystick.setVisibility(floating ? View.INVISIBLE : View.VISIBLE);
            }
'''
MA8 = r'''                            boolean floating = preferences.getBoolean("touchRightStickFloating", true);
                            rightStickStartX = floating ? event.getX(pointerIndex) : v.getWidth() / 2.0f;
                            rightStickStartY = floating ? event.getY(pointerIndex) : v.getHeight() * .7f;
                            rightLastX = event.getX(pointerIndex);
                            rightLastY = event.getY(pointerIndex);
                            tapDownTime = System.currentTimeMillis();
                            tapMoved = false;
'''

OURS, THEIRS, BOTH = 'ours', 'theirs', 'both'
PLAN = {
 'soh/soh/SohGui/SohMenuSettings.cpp': [
    sm1, sm2, sm3, SM4,
    '    AddWidget(path, T("Clear Devices"), WIDGET_BUTTON)\n',
    sm6, sm7, SM8, SM9],
 'soh/src/code/z_map_exp.c': [zm, zm],
 'soh/src/code/z_parameter.c': [
    BOTH,
    lambda o, t: zp_c('                    (TouchHud_IsActive() || ControllerHud_IsActive() || touchSingleSlot >= 0 || boxHide) ? 0 : interfaceCtx->cLeftAlpha);\n', o),
    lambda o, t: zp_c('                    (TouchHud_IsActive() || ControllerHud_IsActive())\n'
                      '                        ? 0\n'
                      '                        : ((touchSingleSlot >= 0) ? touchSingleAlpha : (boxHide ? 0 : interfaceCtx->cDownAlpha)));\n', o),
    lambda o, t: zp_c('                    (TouchHud_IsActive() || ControllerHud_IsActive() || touchSingleSlot >= 0 || boxHide) ? 0 : interfaceCtx->cRightAlpha);\n', o),
    '        if (!TouchHud_IsActive() && !ControllerHud_IsActive() && gSaveContext.equips.buttonItems[temp] > 0xF0 && touchSingleSlot < 0 && !boxHide) {\n',
    zp_amo, zp_amo,
    '        if (ControllerHud_DpadEquipsEnabled() != 0 && touchSingle < 0) {\n',
    ZP9, ZP10],
 'Android/app/src/main/java/com/dishii/soh/MainActivity.java': [
    '    private static final String SUPPORT_FILES_VERSION = "soh-9.3.2-controller-hud-support-2-thai1";\n',
    BOTH, OURS, OURS, OURS, OURS, MA7, MA8],
}

def pick(o, t, c):
    if c == OURS: return o
    if c == THEIRS: return t
    if c == BOTH: return o + t
    if callable(c): return c(o, t)
    return c

def main():
    results = {}
    for path, plan in PLAN.items():
        try:
            text = open(path, encoding='utf-8').read()
        except OSError as e:
            print('ERROR cannot read', path, e); return 1
        blocks = list(PAT.finditer(text))
        if len(blocks) != len(plan):
            print(f'ERROR {path}: found {len(blocks)} conflicts, expected {len(plan)}. Nothing written.'); return 1
        out, last = [], 0
        try:
            for i, (m, c) in enumerate(zip(blocks, plan), 1):
                out.append(text[last:m.start()])
                out.append(pick(m.group(1), m.group(2), c))
                last = m.end()
        except Exception as e:
            print(f'ERROR {path} conflict #{i}: {e}. Nothing written.'); return 1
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
