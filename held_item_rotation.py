import os, sys

# Run inside ~/soh-931 (repo root). Adds Rotate X/Y/Z sliders for the held item.

def edit(path, pairs):
    if not os.path.exists(path):
        print("MISSING FILE:", path)
        sys.exit(1)
    s = open(path, encoding="utf-8").read()
    if "EditRX" in s or "Rotate X: %d" in s:
        print("already applied:", path)
        return
    for old, new in pairs:
        if old not in s:
            print("NOT FOUND in", path, ":\n", old[:120])
            sys.exit(1)
        s = s.replace(old, new, 1)
    open(path, "w", encoding="utf-8").write(s)
    print("patched:", path)

# ---------- z_player_lib.c ----------
edit("soh/src/code/z_player_lib.c", [
('''    CVarSetInteger("gEnhancements.TouchHeldAdj.EditS", Player_TouchHeldAdjGet(idx, "S", 100));
}''',
'''    CVarSetInteger("gEnhancements.TouchHeldAdj.EditS", Player_TouchHeldAdjGet(idx, "S", 100));
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRX", Player_TouchHeldAdjGet(idx, "RX", 0));
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRY", Player_TouchHeldAdjGet(idx, "RY", 0));
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRZ", Player_TouchHeldAdjGet(idx, "RZ", 0));
}'''),
('''    Player_TouchHeldAdjSet(idx, "S", CVarGetInteger("gEnhancements.TouchHeldAdj.EditS", 100));
}''',
'''    Player_TouchHeldAdjSet(idx, "S", CVarGetInteger("gEnhancements.TouchHeldAdj.EditS", 100));
    Player_TouchHeldAdjSet(idx, "RX", CVarGetInteger("gEnhancements.TouchHeldAdj.EditRX", 0));
    Player_TouchHeldAdjSet(idx, "RY", CVarGetInteger("gEnhancements.TouchHeldAdj.EditRY", 0));
    Player_TouchHeldAdjSet(idx, "RZ", CVarGetInteger("gEnhancements.TouchHeldAdj.EditRZ", 0));
}'''),
('''    CVarSetInteger("gEnhancements.TouchHeldAdj.EditS", 100);
    Player_TouchHeldAdjStore(idx);''',
'''    CVarSetInteger("gEnhancements.TouchHeldAdj.EditS", 100);
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRX", 0);
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRY", 0);
    CVarSetInteger("gEnhancements.TouchHeldAdj.EditRZ", 0);
    Player_TouchHeldAdjStore(idx);'''),
('''            f32 adjX = 0.0f, adjY = 0.0f, adjZ = 0.0f, adjS = 1.0f;
            sTouchHeldLastIndex = touchHeldIdx;''',
'''            f32 adjX = 0.0f, adjY = 0.0f, adjZ = 0.0f, adjS = 1.0f;
            s16 adjRX = 0, adjRY = 0, adjRZ = 0;
            sTouchHeldLastIndex = touchHeldIdx;'''),
('''                adjS = (f32)Player_TouchHeldAdjGet(touchHeldIdx, "S", 100) / 100.0f;
            }
            Matrix_Translate(TOUCH_NUT_POS_X + adjX, TOUCH_NUT_POS_Y + adjY, TOUCH_NUT_POS_Z + adjZ, MTXMODE_APPLY);
''',
'''                adjS = (f32)Player_TouchHeldAdjGet(touchHeldIdx, "S", 100) / 100.0f;
                // rotation sliders are in degrees (-180..180); 0x10000 = 360 degrees
                adjRX = (s16)((s32)Player_TouchHeldAdjGet(touchHeldIdx, "RX", 0) * 0x10000 / 360);
                adjRY = (s16)((s32)Player_TouchHeldAdjGet(touchHeldIdx, "RY", 0) * 0x10000 / 360);
                adjRZ = (s16)((s32)Player_TouchHeldAdjGet(touchHeldIdx, "RZ", 0) * 0x10000 / 360);
            }
            Matrix_Translate(TOUCH_NUT_POS_X + adjX, TOUCH_NUT_POS_Y + adjY, TOUCH_NUT_POS_Z + adjZ, MTXMODE_APPLY);
            if (adjRX != 0 || adjRY != 0 || adjRZ != 0) {
                Matrix_RotateZYX(adjRX, adjRY, adjRZ, MTXMODE_APPLY);
            }
'''),
])

# ---------- SohMenuSettings.cpp ----------
def slider(label, cv, axis):
    return ('''    AddWidget(path, T("Rotate %s: %%d"), WIDGET_CVAR_SLIDER_INT)
        .CVar(CVAR_ENHANCEMENT("TouchHeldAdj.%s"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { HeldAdjSave(); })
        .Options(IntSliderOptions().Min(-180).Max(180).DefaultValue(0).ShowButtons(true).Format("").Tooltip(
            T("Turns the held item around the hand's %s axis, in degrees. 0 = original angle.")));
''' % (label, cv, axis))

sliders = slider("X", "EditRX", "first") + slider("Y", "EditRY", "second") + slider("Z", "EditRZ", "third")
marker = '    AddWidget(path, T("Held Item Size: %d %%"), WIDGET_CVAR_SLIDER_INT)'
edit("soh/soh/SohGui/SohMenuSettings.cpp", [
    (marker, sliders + marker),
    ('T("Puts this item back to its original place and size.")',
     'T("Puts this item back to its original place, angle and size.")'),
])

# ---------- ThaiTable.inc ----------
add = '''{ "Rotate X: %d", "หมุนแกน X: %d°" },
{ "Rotate Y: %d", "หมุนแกน Y: %d°" },
{ "Rotate Z: %d", "หมุนแกน Z: %d°" },
{ "Turns the held item around the hand's first axis, in degrees. 0 = original angle.", "หมุนไอเทมรอบแกนที่ 1 ของมือ (หน่วยองศา) 0 = มุมเดิม" },
{ "Turns the held item around the hand's second axis, in degrees. 0 = original angle.", "หมุนไอเทมรอบแกนที่ 2 ของมือ (หน่วยองศา) 0 = มุมเดิม" },
{ "Turns the held item around the hand's third axis, in degrees. 0 = original angle.", "หมุนไอเทมรอบแกนที่ 3 ของมือ (หน่วยองศา) 0 = มุมเดิม" },
{ "Puts this item back to its original place, angle and size.", "คืนไอเทมนี้เป็นตำแหน่ง มุม และขนาดเดิม" },
'''
m = '{ "Held Item Size: %d %%"'
edit("soh/soh/SohGui/ThaiTable.inc", [(m, add + m)])

print("ok")
