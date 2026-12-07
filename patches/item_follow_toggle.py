#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลัง item_follow.py: python3 item_follow_toggle.py
# เพิ่มตัวเลือก "จุดแตะไอเทมย้ายตาม HUD" เปิด/ปิดได้ (เปิดเป็นค่าเริ่มต้น). ปิด = ย้ายเองด้วยโหมดแก้ไขตำแหน่งปุ่ม
import sys
F = {'j': 'Android/app/src/main/java/com/dishii/soh/MainActivity.java',
     'ta': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
     'sm': 'soh/soh/SohGui/SohMenuSettings.cpp',
     'tt': 'soh/soh/SohGui/ThaiTable.inc'}
data = {}; crlf = {}
for k, p in F.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'nativeIsItemFollowHud' in data['ta']: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
if 'nativeGetItemSpots' not in data['j']: sys.exit('!! ต้องรัน item_follow.py ก่อน')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

rep('ta', 'extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemSelectEnabled(JNIEnv*, jobject) {',
'''// Option "item tap targets follow the HUD" (on by default).
extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemFollowHud(JNIEnv*, jobject) {
    return CVarGetInteger(CVAR_ENHANCEMENT("TouchItemFollowHud"), 1) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dishii_soh_MainActivity_nativeIsItemSelectEnabled(JNIEnv*, jobject) {''', 'jni')

rep('j', '    public native float[] nativeGetItemSpots();', '    public native float[] nativeGetItemSpots();\n    public native boolean nativeIsItemFollowHud();\n    private boolean itemSlotsWereFollowing = false;', 'decl')
rep('j', '''        if (overlayView == null || touchEditMode || overlayView.getHeight() <= 0) return;
        float[] s;
        try {
            s = nativeGetItemSpots();''', '''        if (overlayView == null || touchEditMode || overlayView.getHeight() <= 0) return;
        boolean follow;
        try {
            follow = nativeIsItemFollowHud();
        } catch (Throwable t) {
            return;
        }
        if (!follow) {
            if (itemSlotsWereFollowing) {
                // Option turned off: back to the default spots plus the positions the user moved them to
                itemSlotsWereFollowing = false;
                positionItemSlots();
                applySavedButtonPositions();
            }
            return;
        }
        itemSlotsWereFollowing = true;
        float[] s;
        try {
            s = nativeGetItemSpots();''', 'follow')

rep('sm', '''    AddWidget(path, T("Z (No Target) Recenters Camera (Vanilla)"), WIDGET_CVAR_CHECKBOX)''',
'''    AddWidget(path, T("Item Tap Areas Follow HUD"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchItemFollowHud"))
        .Options(CheckboxOptions().Tooltip(
            T("On (default): the tap areas over the sword, C and D-pad icons move to wherever the HUD draws them. "
              "Off: place them yourself with 'Edit Touch Button Positions'.")).DefaultValue(true));
    AddWidget(path, T("Z (No Target) Recenters Camera (Vanilla)"), WIDGET_CVAR_CHECKBOX)''', 'menu')
rep('tt', '{ "Tap Item Icons, A Uses Item", "แตะไอคอนไอเทม, A ใช้ไอเทม" },',
 '{ "Tap Item Icons, A Uses Item", "แตะไอคอนไอเทม, A ใช้ไอเทม" },\n{ "Item Tap Areas Follow HUD", "จุดแตะไอเทมย้ายตาม HUD" },\n{ "On (default): the tap areas over the sword, C and D-pad icons move to wherever the HUD draws them. Off: place them yourself with \'Edit Touch Button Positions\'.", "เปิด (ค่าเริ่มต้น): จุดแตะบนไอคอนดาบ, C และ D-pad ย้ายตามตำแหน่งที่ HUD วาดไว้ ปิด: ย้ายเองด้วย \'แก้ไขตำแหน่งปุ่มสัมผัส\'" },', 'tt')
if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for k, p in F.items():
    s = data[k]
    if crlf[k]: s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('ok  เพิ่มตัวเลือก "จุดแตะไอเทมย้ายตาม HUD" แล้ว')
