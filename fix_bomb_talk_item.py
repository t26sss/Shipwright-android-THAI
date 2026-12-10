#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_bomb_talk_item.py
# 1) เลื่อนไอเทมไปเจอระเบิด/บอมบ์ชู ไม่จุดเองอีก (ต้องกด A ก่อน)
# 2) ใกล้ NPC/ป้าย: A ใช้ไอเทมได้ (หน้ากาก ไอเทมแลกเปลี่ยน ขวดมีของ และเครื่องมือที่ถืออยู่) ส่วนประตู/ปีน/หยิบ A ยังเป็นคำสั่งเกมเหมือนเดิม
import sys

def load(p):
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    return raw.replace('\r\n', '\n'), '\r\n' in raw

def save(p, t, crlf):
    open(p, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))

TA = 'soh/soh/Enhancements/TouchActions/TouchActions.cpp'
t, c = load(TA)
if 'IsExchangeItem' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')

old = """        case ITEM_BOMB:
        case ITEM_BOMBCHU:
        case ITEM_BOTTLE:"""
if t.count(old) != 1: sys.exit('!! หาจุดแก้ไม่เจอ: bomb')
t = t.replace(old, """        // THAI: ระเบิด/บอมบ์ชูไม่อยู่ในรายการนี้ เพราะหยิบออกมาแล้วจุดทันที ต้องกด A ก่อนถึงจะใช้
        case ITEM_BOTTLE:""")

i = t.find('// A keeps its own job while the game offers something')
j = t.find('extern "C" void TouchActions_RemapPlayerInput')
if i < 0 or j < i: sys.exit('!! หาจุดแก้ไม่เจอ: AHasContextAction')
NEW = r'''// THAI: items that are offered to an NPC / object (trade items, masks, letters, filled bottles). Near a person or a
// sign these must be used with A, otherwise A would only talk / check and the item could never be given.
static bool IsExchangeItem(s32 item) {
    switch (item) {
        case ITEM_MASK_KEATON:
        case ITEM_MASK_SKULL:
        case ITEM_MASK_SPOOKY:
        case ITEM_MASK_BUNNY:
        case ITEM_MASK_GORON:
        case ITEM_MASK_ZORA:
        case ITEM_MASK_GERUDO:
        case ITEM_MASK_TRUTH:
        case ITEM_LETTER_ZELDA:
        case ITEM_WEIRD_EGG:
        case ITEM_CHICKEN:
        case ITEM_POCKET_EGG:
        case ITEM_POCKET_CUCCO:
        case ITEM_COJIRO:
        case ITEM_ODD_MUSHROOM:
        case ITEM_ODD_POTION:
        case ITEM_SAW:
        case ITEM_SWORD_BROKEN:
        case ITEM_PRESCRIPTION:
        case ITEM_FROG:
        case ITEM_EYEDROPS:
        case ITEM_CLAIM_CHECK:
        case ITEM_POTION_RED:
        case ITEM_POTION_GREEN:
        case ITEM_POTION_BLUE:
        case ITEM_FAIRY:
        case ITEM_FISH:
        case ITEM_MILK_BOTTLE:
        case ITEM_MILK_HALF:
        case ITEM_LETTER_RUTO:
        case ITEM_BLUE_FIRE:
        case ITEM_BUG:
        case ITEM_POE:
        case ITEM_BIG_POE:
            return true;
        default:
            return false;
    }
}

// A keeps its own job while the game offers something to do with it, so a selected item is not used instead
// (e.g. a lit Deku Stick being swung at a door and going out).
//  - door / climb / grab etc.: A always does the game's action.
//  - talk / check (NPCs, signs): the selected item wins when it is something you hand over (IsExchangeItem) or a tool
//    that is already out in Link's hand (bow, slingshot, a lit bomb...), so it can be used near people.
//    The Deku Stick and the sword still let A talk. Tap the item box to deselect when you just want to talk.
static bool AHasContextAction(int slot) {
    if (gPlayState == nullptr) {
        return false;
    }
    switch (gPlayState->interfaceCtx.unk_1F0) {
        case DO_ACTION_OPEN:
        case DO_ACTION_ENTER:
        case DO_ACTION_CLIMB:
        case DO_ACTION_DOWN:
        case DO_ACTION_GRAB:
            return true;
        case DO_ACTION_CHECK:
        case DO_ACTION_SPEAK: {
            Player* player = GET_PLAYER(gPlayState);
            if (player == nullptr || slot < 0 || slot > 6) {
                return true;
            }
            const s32 item = Player_GetItemOnButton(gPlayState, SlotToButtonIndex(slot));
            if (item >= ITEM_NONE_FE) {
                return true;
            }
            if (IsExchangeItem(item)) {
                return false;
            }
            if (item != ITEM_STICK && IsTakeOutItem(item) && Player_ItemIsInUse(player, item)) {
                return false;
            }
            if (item == ITEM_BOMB || item == ITEM_BOMBCHU) {
                return !Player_ItemIsInUse(player, item); // bomb already in hand: A throws it
            }
            return true;
        }
        default:
            return false;
    }
}

'''
t = t[:i] + NEW + t[j:]

old = 'if (slot >= 0 && slot <= 6 && !AHasContextAction()) {'
if t.count(old) != 1: sys.exit('!! หาจุดแก้ไม่เจอ: call')
t = t.replace(old, 'if (slot >= 0 && slot <= 6 && !AHasContextAction(slot)) {')
save(TA, t, c)
print('เรียบร้อย')
