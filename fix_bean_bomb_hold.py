#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน fix_bomb_talk_item.py แล้ว: python3 fix_bean_bomb_hold.py
# - ถั่ววิเศษ: เลื่อนไปเจอแล้วแค่ถือไว้ (เหมือนหน้ากาก/ขวด) กด A ค่อยใช้
# - ระเบิด/บอมบ์ชู: เลื่อนไปเจอแล้วแสดงโมเดลระเบิดในมือ แต่ยังไม่จุด กด A ค่อยจุด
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
ZP = 'soh/src/overlays/actors/ovl_player_actor/z_player.c'

t, c = load(TA)
if 'TouchActions_SelectedExplosiveGid' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
if 'IsExchangeItem' not in t: sys.exit('!! ต้องรัน fix_bomb_talk_item.py ก่อน')

# 1) bean: from "take out" to "hold only"
t = rep(t, "        case ITEM_BEAN:    // magic bean: held, A plants it\n", "", 'bean take-out')
t = rep(t, "        case ITEM_NUT:\n        case ITEM_LENS:\n",
        "        case ITEM_BEAN: // magic bean: only held when selected, A plants it\n        case ITEM_NUT:\n        case ITEM_LENS:\n",
        'bean hold-only')
# bean is handed to the soft soil spot, so A must use it there
t = rep(t, "static bool IsExchangeItem(s32 item) {\n    switch (item) {\n",
        "static bool IsExchangeItem(s32 item) {\n    switch (item) {\n        case ITEM_BEAN:\n", 'bean exchange')

# 2) bomb / bombchu preview model
t = rep(t, "// Slot whose item we have taken out because it was selected (-1 = none)\n",
'''// THAI: a bomb / bombchu cannot be "held" without lighting it (taking one out spawns a lit bomb), so while one is
// selected and Link's hands are free, z_player.c just draws the bomb model in his hand. A spawns the real bomb.
// Returns the GID_* to draw, or -1.
extern "C" int TouchActions_SelectedExplosiveGid(void) {
    if (!ItemSelectEnabled() || gPlayState == nullptr) {
        return -1;
    }
    const int slot = sSelectedItem.load();
    if (slot < 0 || slot > 6) {
        return -1;
    }
    const s32 item = Player_GetItemOnButton(gPlayState, SlotToButtonIndex(slot));
    if (item == ITEM_BOMB && AMMO(ITEM_BOMB) > 0) {
        return GID_BOMB;
    }
    if (item == ITEM_BOMBCHU && AMMO(ITEM_BOMBCHU) > 0) {
        return GID_BOMBCHU;
    }
    return -1;
}

// Slot whose item we have taken out because it was selected (-1 = none)
''', 'explosive gid')
save(TA, t, c)

t, c = load(ZP)
t = rep(t, "s32 Player_TouchHeldModelGid(Player* this);\nvoid Player_TouchHoldItem(",
        "s32 Player_TouchHeldModelGid(Player* this);\nextern int TouchActions_SelectedExplosiveGid(void);\nvoid Player_TouchHoldItem(", 'decl')
t = rep(t, "    switch (this->heldItemAction) {\n        case PLAYER_IA_DEKU_NUT:\n            if (AMMO(ITEM_NUT) == 0) {",
'''    // a selected bomb / bombchu: hands free -> show it in the hand without lighting it
    if (!(this->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) && this->heldItemAction == PLAYER_IA_NONE) {
        s32 explosiveGid = TouchActions_SelectedExplosiveGid();
        if (explosiveGid >= 0) {
            return explosiveGid;
        }
    }

    switch (this->heldItemAction) {
        case PLAYER_IA_MAGIC_BEAN:
            return AMMO(ITEM_BEAN) > 0 ? GID_BEAN : -1;
        case PLAYER_IA_DEKU_NUT:
            if (AMMO(ITEM_NUT) == 0) {''', 'gid switch')
save(ZP, t, c)
print('เรียบร้อย')
