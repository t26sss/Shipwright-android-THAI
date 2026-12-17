#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 single_item_slot.py
# โหมด "ช่องไอเทมเดียว" (คล้าย GTA SA): HUD แสดงไอคอนไอเทมเดียวตรงตำแหน่ง C-down ซ่อนปุ่ม C อื่นกับ D-pad
# ปัดซ้าย-ขวาบนไอคอนเพื่อวนผ่านไอเทมที่ใส่ไว้ (C-left/down/right + D-pad ข้ามช่องว่าง) แตะไอคอนเพื่อเลือก/ยกเลิก
# ตั้งค่า: Settings > Touch > "Single Item Slot (Swipe)" (ต้องเปิด "Tap Item Icons, A Uses Item" ด้วย)
import sys

def load(p):
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    return raw.replace('\r\n', '\n'), '\r\n' in raw

def save(p, t, crlf):
    open(p, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))

def rep(t, o, n, name):
    if t.count(o) != 1: sys.exit('!! หาจุดแก้ไม่เจอ/ซ้ำ: %s (%d)' % (name, t.count(o)))
    return t.replace(o, n)

TA = 'soh/soh/Enhancements/TouchActions/TouchActions.cpp'
ZP = 'soh/src/code/z_parameter.c'
JV = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
SM = 'soh/soh/SohGui/SohMenuSettings.cpp'

# ---------------------------------------------------------------- TouchActions.cpp
t, c = load(TA)
if 'TouchActions_SingleItemSlot' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
t = rep(t, 'static std::atomic<int> sSelectedItem{ -1 };\n', '''static std::atomic<int> sSelectedItem{ -1 };

// THAI: single item slot mode. The HUD shows only one item icon (at the C-down spot); swiping on it cycles through the
// items on C-left / C-down / C-right and the D-pad (empty slots are skipped). sBrowseSlot is the slot being shown.
static std::atomic<int> sBrowseSlot{ -1 };

static bool SingleItemEnabled() {
    return ItemSelectEnabled() && CVarGetInteger(CVAR_ENHANCEMENT("TouchSingleItemSlot"), 0);
}

// slot 0-2 = C-left / C-down / C-right, 3-6 = D-pad up / down / left / right (only with "D-pad equips")
static bool SingleSlotFilled(int slot) {
    if (slot < 0 || slot > 6) {
        return false;
    }
    if (slot >= 3 && !CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"), 0)) {
        return false;
    }
    return gSaveContext.equips.buttonItems[slot + 1] < 0xF0;
}

static int SingleSlotCurrent() {
    const int sel = sSelectedItem.load();
    if (SingleSlotFilled(sel)) {
        sBrowseSlot.store(sel);
        return sel;
    }
    const int b = sBrowseSlot.load();
    if (SingleSlotFilled(b)) {
        return b;
    }
    for (int i = 0; i < 7; i++) {
        if (SingleSlotFilled(i)) {
            sBrowseSlot.store(i);
            return i;
        }
    }
    sBrowseSlot.store(-1);
    return -1;
}

// Used by the HUD (z_parameter.c): the slot whose item the single icon shows, or -1 for the normal HUD
// (mode off, pause menu open, or no item equipped at all).
extern "C" int TouchActions_SingleItemSlot(void) {
    if (!SingleItemEnabled() || gPlayState == nullptr || gPlayState->pauseCtx.state != 0) {
        return -1;
    }
    return SingleSlotCurrent();
}
''', 'sSelectedItem')
t = rep(t, '''extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemSelectEnabled(JNIEnv*, jobject) {
    return ItemSelectEnabled() ? JNI_TRUE : JNI_FALSE;
}
''', '''extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemSelectEnabled(JNIEnv*, jobject) {
    return ItemSelectEnabled() ? JNI_TRUE : JNI_FALSE;
}

// THAI: single item slot mode
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsSingleItemMode(JNIEnv*, jobject) {
    return SingleItemEnabled() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeGetSingleItemSlot(JNIEnv*, jobject) {
    return SingleItemEnabled() ? SingleSlotCurrent() : -1;
}

// dir > 0: next item, dir < 0: previous. Returns the new slot (0-6), or -1 when there is nothing to switch to.
extern "C" JNIEXPORT jint JNICALL Java_com_dishii_soh_MainActivity_nativeCycleItem(JNIEnv*, jobject, jint dir) {
    if (!SingleItemEnabled()) {
        return -1;
    }
    const int cur = SingleSlotCurrent();
    if (cur < 0) {
        return -1;
    }
    const int step = dir < 0 ? -1 : 1;
    for (int i = 1; i <= 7; i++) {
        const int n = (((cur + step * i) % 7) + 7) % 7;
        if (SingleSlotFilled(n)) {
            sBrowseSlot.store(n);
            return n;
        }
    }
    return cur;
}
''', 'nativeIsItemSelectEnabled')
save(TA, t, c)

# ---------------------------------------------------------------- z_parameter.c (HUD)
t, c = load(ZP)
t = rep(t, '#include <libultraship/bridge/consolevariablebridge.h>\n', '''#include <libultraship/bridge/consolevariablebridge.h>

// THAI: single item slot mode (see TouchActions.cpp). -1 = normal HUD, 0-6 = the slot shown in the C-down spot.
extern int TouchActions_SingleItemSlot(void);

static s16 TouchSingleItemAlpha(InterfaceContext* ic, int slot) {
    s16 a[7] = { ic->cLeftAlpha,  ic->cDownAlpha,   ic->cRightAlpha,  ic->dpadUpAlpha,
                 ic->dpadDownAlpha, ic->dpadLeftAlpha, ic->dpadRightAlpha };
    return a[slot];
}
''', 'include')

# circles behind the C buttons
t = rep(t, '    OPEN_DISPS(play->state.gfxCtx);\n\n    // B Button Color & Texture\n',
        '    int touchSingleSlot = TouchActions_SingleItemSlot();\n    s16 touchSingleAlpha = (touchSingleSlot >= 0) ? TouchSingleItemAlpha(interfaceCtx, touchSingleSlot) : 0;\n\n    OPEN_DISPS(play->state.gfxCtx);\n\n    // B Button Color & Texture\n', 'circles decl')
t = rep(t, 'cLeftButtonColor.b,\n                    interfaceCtx->cLeftAlpha);',
        'cLeftButtonColor.b,\n                    (touchSingleSlot >= 0) ? 0 : interfaceCtx->cLeftAlpha);', 'circle left')
t = rep(t, 'cDownButtonColor.b,\n                    interfaceCtx->cDownAlpha);',
        'cDownButtonColor.b,\n                    (touchSingleSlot >= 0) ? touchSingleAlpha : interfaceCtx->cDownAlpha);', 'circle down')
t = rep(t, 'cRightButtonColor.b,\n                    interfaceCtx->cRightAlpha);',
        'cRightButtonColor.b,\n                    (touchSingleSlot >= 0) ? 0 : interfaceCtx->cRightAlpha);', 'circle right')

# item icons
t = rep(t, '        // C-Left Button Icon & Ammo Count\n        if (gSaveContext.equips.buttonItems[1] < 0xF0) {',
        '        int touchSingle = TouchActions_SingleItemSlot();\n\n        // C-Left Button Icon & Ammo Count\n        if (gSaveContext.equips.buttonItems[1] < 0xF0 && touchSingle < 0) {', 'icon left')
t = rep(t, '        // C-Down Button Icon & Ammo Count\n        if (gSaveContext.equips.buttonItems[2] < 0xF0) {\n            gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, interfaceCtx->cDownAlpha);',
        '''        // C-Down Button Icon & Ammo Count
        // THAI: single item slot - the C-down spot shows the item picked by swiping (swapped in only while drawing)
        u8 touchSavedCDown = gSaveContext.equips.buttonItems[2];
        s16 touchDownAlpha = interfaceCtx->cDownAlpha;
        if (touchSingle >= 0) {
            gSaveContext.equips.buttonItems[2] = gSaveContext.equips.buttonItems[touchSingle + 1];
            touchDownAlpha = TouchSingleItemAlpha(interfaceCtx, touchSingle);
        }
        if (gSaveContext.equips.buttonItems[2] < 0xF0) {
            gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, touchDownAlpha);''', 'icon down')
t = rep(t, '            Interface_DrawAmmoCount(play, 2, interfaceCtx->cDownAlpha);\n        }\n',
        '            Interface_DrawAmmoCount(play, 2, touchDownAlpha);\n        }\n        gSaveContext.equips.buttonItems[2] = touchSavedCDown;\n', 'ammo down')
t = rep(t, '        // C-Right Button Icon & Ammo Count\n        if (gSaveContext.equips.buttonItems[3] < 0xF0) {',
        '        // C-Right Button Icon & Ammo Count\n        if (gSaveContext.equips.buttonItems[3] < 0xF0 && touchSingle < 0) {', 'icon right')
t = rep(t, '        if (CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"), 0) != 0) {\n            // DPad is only greyed-out',
        '        if (CVarGetInteger(CVAR_ENHANCEMENT("DpadEquips"), 0) != 0 && touchSingle < 0) {\n            // DPad is only greyed-out', 'dpad')
save(ZP, t, c)

# ---------------------------------------------------------------- MainActivity.java
t, c = load(JV)
t = rep(t, '    public native boolean nativeIsItemSelectEnabled();\n',
        '''    public native boolean nativeIsItemSelectEnabled();
    public native boolean nativeIsSingleItemMode();
    public native int nativeGetSingleItemSlot();
    public native int nativeCycleItem(int dir);
''', 'natives')
t = rep(t, '''            b.setOnTouchListener((v, event) -> {
                if (isGameMenuTapActive()) {
                    handleGameMenuTap(event);
                    return true;
                }
                return false;
            });
            b.setOnClickListener(v -> selectItemSlot(selectedItemSlot == slot ? -1 : slot));''',
'''            b.setOnTouchListener((v, event) -> {
                if (isGameMenuTapActive()) {
                    handleGameMenuTap(event);
                    return true;
                }
                // Single item slot: swipe left / right on the one visible icon to change the item, tap to select.
                if (slot == 1 && singleItemUiActive()) {
                    switch (event.getActionMasked()) {
                        case MotionEvent.ACTION_DOWN:
                            singleSwipeDownX = event.getRawX();
                            singleSwipeDownY = event.getRawY();
                            singleSwiped = false;
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            float dx = event.getRawX() - singleSwipeDownX;
                            float dy = event.getRawY() - singleSwipeDownY;
                            if (Math.abs(dx) > dpToPixels(32) && Math.abs(dx) > Math.abs(dy)) {
                                cycleSingleItem(dx < 0 ? 1 : -1);
                                // restart from here so one long drag can step through several items
                                singleSwipeDownX = event.getRawX();
                                singleSwipeDownY = event.getRawY();
                                singleSwiped = true;
                            }
                            return true;
                        }
                        case MotionEvent.ACTION_UP:
                            if (!singleSwiped && Math.hypot(event.getRawX() - singleSwipeDownX,
                                    event.getRawY() - singleSwipeDownY) < dpToPixels(16)) {
                                v.performClick();
                            }
                            return true;
                        default:
                            return true;
                    }
                }
                return false;
            });
            b.setOnClickListener(v -> {
                if (slot != 7 && singleItemUiActive()) {
                    int cur;
                    try {
                        cur = nativeGetSingleItemSlot();
                    } catch (Throwable t) {
                        return;
                    }
                    if (cur >= 0) selectItemSlot(selectedItemSlot == cur ? -1 : cur);
                } else {
                    selectItemSlot(selectedItemSlot == slot ? -1 : slot);
                }
            });''', 'listeners')
t = rep(t, '    // Transparent normally, a yellow ring on the selected icon',
'''    private float singleSwipeDownX, singleSwipeDownY;
    private boolean singleSwiped;

    // True while the single item slot mode is on (and the pause menu is closed): only the C-down tap area is used.
    private boolean singleItemUiActive() {
        try {
            return nativeIsSingleItemMode() && !nativeIsGamePaused();
        } catch (Throwable t) {
            return false;
        }
    }

    // Swipe on the single item icon: dir > 0 next item, dir < 0 previous. The new item is selected straight away.
    private void cycleSingleItem(int dir) {
        int n;
        try {
            n = nativeCycleItem(dir);
        } catch (Throwable t) {
            return;
        }
        if (n >= 0) {
            selectItemSlot(n);
            if (overlayView != null) {
                overlayView.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
            }
        }
    }

    // Transparent normally, a yellow ring on the selected icon''', 'helpers')
t = rep(t, '            } else if (i == selectedItemSlot) {',
        '            } else if (i == selectedItemSlot\n                    || (i == 1 && selectedItemSlot >= 0 && selectedItemSlot <= 6 && singleItemUiActive())) {', 'ring')
t = rep(t, '        boolean dpad = nativeIsDpadEquipsEnabled();\n        for (int i = 0; i < itemSlots.length; i++) {\n            Button b = itemSlots[i];\n            if (b != null) {\n                boolean show = (i < 3 || i == 7 || dpad) && enabled;\n',
        '        boolean dpad = nativeIsDpadEquipsEnabled();\n        boolean single = singleItemUiActive();\n        for (int i = 0; i < itemSlots.length; i++) {\n            Button b = itemSlots[i];\n            if (b != null) {\n                boolean show = (i < 3 || i == 7 || dpad) && enabled;\n                if (single && i != 1 && i != 7) show = false;\n', 'sync')
save(JV, t, c)

# ---------------------------------------------------------------- settings checkbox
t, c = load(SM)
t = rep(t, '    AddWidget(path, T("Item Tap Areas Follow HUD"), WIDGET_CVAR_CHECKBOX)',
'''    AddWidget(path, T("Single Item Slot (Swipe)"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchSingleItemSlot"))
        .Options(CheckboxOptions().Tooltip(
            T("Needs 'Tap Item Icons, A Uses Item'. The HUD shows one item icon (at the C-down spot). Swipe left / "
              "right on it to switch between the items on C-left / C-down / C-right and the D-pad (empty slots are "
              "skipped). Tap it to select / deselect; while selected, A uses the item. The normal HUD comes back in "
              "the pause menu.")));
    AddWidget(path, T("Item Tap Areas Follow HUD"), WIDGET_CVAR_CHECKBOX)''', 'settings')
save(SM, t, c)
print('ok  เพิ่มโหมดช่องไอเทมเดียวแล้ว (เปิดที่ Settings > "Single Item Slot (Swipe)")')
