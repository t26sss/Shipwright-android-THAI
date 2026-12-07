#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931) หลังรัน tap_lockon.py, tap_lockon_fix.py, tap_lockon_v3.py, tap_lockon_v4.py แล้ว:
#   python3 tap_lockon_v7.py
# แตะที่ตัวที่ปุ่ม A กำลังขึ้นคำว่า "คุย / เปิด / อ่าน / หยิบ" (NPC, หีบ, ป้าย ฯลฯ) = เกมกด A ให้
# (ต้องเดินเข้าไปจนปุ่ม A ขึ้นคำนั้นก่อน) เปิด/ปิดได้ในเมนู "แตะเพื่อคุย/เปิด/อ่าน"
import sys
FILES = {
 'ta': 'soh/soh/Enhancements/TouchActions/TouchActions.cpp',
 'sm': 'soh/soh/SohGui/SohMenuSettings.cpp',
 'tt': 'soh/soh/SohGui/ThaiTable.inc',
}
data = {}; crlf = {}
for k, p in FILES.items():
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    crlf[k] = '\r\n' in raw; data[k] = raw.replace('\r\n', '\n')
if 'TouchTapLockOnHaptic' not in data['ta'] or 'TouchTapLockOnRadius' not in data['ta']:
    sys.exit('!! ยังไม่ได้รัน tap_lockon_v3.py และ tap_lockon_v4.py  รันตัวก่อนหน้าให้ครบก่อน')
if 'TouchTapInteract' in data['ta']:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')
bad = []
def rep(k, o, n, tag):
    if data[k].count(o) != 1:
        bad.append(tag); print('!! หาจุดแก้ไม่เจอ:', tag, data[k].count(o)); return
    data[k] = data[k].replace(o, n)

# ------------------------------------------------------------------ TouchActions.cpp
rep('ta', '#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")\n',
 '#define CVAR_TOUCH_TAP_LOCKON_Z_RELEASE CVAR_ENHANCEMENT("TouchTapLockOnZRelease")\n'
 '#define CVAR_TOUCH_TAP_INTERACT CVAR_ENHANCEMENT("TouchTapInteract")\n', 'cvar')

rep('ta', 'extern "C" void TouchActions_RemapPlayerInput(Input* input) {\n',
 'static void TapInteractInject(Input* input);\n\nextern "C" void TouchActions_RemapPlayerInput(Input* input) {\n', 'forward')

# the A press is added last, after the item-select remap, so it stays an A press even with an item selected
rep('ta', '''                    pad->button = (pad->button & ~BTN_A) | cButtons[slot];
                }
            }
        }
    }
}
''', '''                    pad->button = (pad->button & ~BTN_A) | cButtons[slot];
                }
            }
        }
    }

    TapInteractInject(input);
}
''', 'inject-call')

NEW_BLOCK = r'''// ---------------------------------------------------------------------------------------------
// Tap the thing Link is offered an A action for (talk to an NPC, read a sign, open a chest, pick something up):
// the game presses A for him. This runs at the start of Player_Update, when the game still knows which actor it
// is offering the action for (it forgets at the end of the update). Taps that miss it go on to lock on as usual.
// ---------------------------------------------------------------------------------------------
static std::atomic<int> sTapAFrames{ 0 };
static constexpr int TAP_A_FRAMES = 3; // A stays down this many updates, like a short real tap

static bool TapInteractEnabled() {
    return TapLockOnEnabled() && CVarGetInteger(CVAR_TOUCH_TAP_INTERACT, 1);
}

static bool TapIsNearPos(PlayState* play, Vec3f* at, float nx, float ny, float aspect, float radius) {
    const float edgeLeft = OTRGetDimensionFromLeftEdge(0.0f);
    const float edgeWidth = OTRGetDimensionFromRightEdge(320.0f) - edgeLeft;
    if (edgeWidth < 1.0f) {
        return false;
    }
    Vec3f pos;
    f32 w;
    Actor_ProjectPos(play, at, &pos, &w);
    if (pos.z <= 0.0f) {
        return false; // behind the camera
    }
    const float sx = (pos.x * w * 160.0f + 160.0f - edgeLeft) / edgeWidth; // 0 = left edge, 1 = right edge
    const float sy = (1.0f - pos.y * w) * 0.5f;                            // 0 = top, 1 = bottom
    const float dx = (sx - nx) * aspect;
    const float dy = sy - ny;
    return sqrtf(dx * dx + dy * dy) <= radius;
}

static void TapInteractInject(Input* input) {
    const int left = sTapAFrames.load();
    if (left > 0) {
        sTapAFrames.store(left - 1);
        input->cur.button |= BTN_A;
        return;
    }
    if (!sLockTapPending.load() || !TapInteractEnabled() || gPlayState == nullptr) {
        return;
    }
    PlayState* play = gPlayState;
    Player* player = GET_PLAYER(play);
    if (player == nullptr || play->pauseCtx.state != 0 || play->msgCtx.msgMode != 0 || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_IN_CUTSCENE))) {
        return;
    }
    if (uint32_t(SDL_GetTicks() - sLockTapTime.load()) > LOCK_TAP_MAX_MS) {
        return;
    }

    // The actor the A button is offering something for right now.
    Actor* offered = nullptr;
    if ((player->stateFlags2 & PLAYER_STATE2_CAN_ACCEPT_TALK_OFFER) && player->talkActor != nullptr) {
        offered = player->talkActor;
    } else if (player->interactRangeActor != nullptr && player->heldActor == nullptr) {
        offered = player->interactRangeActor;
    }
    if (offered == nullptr || offered->update == nullptr) {
        return;
    }

    const float nx = sLockTapX.load();
    const float ny = sLockTapY.load();
    const float aspect = sLockTapAspect.load();
    const float radius = fmaxf(CLAMP(CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_RADIUS, 14), 5, 30) / 100.0f * 1.5f, 0.1f);
    Vec3f raised = offered->world.pos;
    raised.y += 25.0f; // a chest or a sign is tapped on its body, not on the ground under it
    if (!TapIsNearPos(play, &offered->focus.pos, nx, ny, aspect, radius) &&
        !TapIsNearPos(play, &offered->world.pos, nx, ny, aspect, radius) &&
        !TapIsNearPos(play, &raised, nx, ny, aspect, radius)) {
        return;
    }

    // Hit: press A now, and do not also lock on or re-centre the camera for this tap.
    sLockTapPending.store(false);
    sRecenterDeferred.store(false);
    input->press.button |= BTN_A;
    input->cur.button |= BTN_A;
    sTapAFrames.store(TAP_A_FRAMES - 1);
    if (CVarGetInteger(CVAR_TOUCH_TAP_LOCKON_HAPTIC, 1)) {
        sTapLockResult.store(1);
    }
}

'''
rep('ta', 'static void OnPlayerUpdateTouchActions() {\n', NEW_BLOCK + 'static void OnPlayerUpdateTouchActions() {\n', 'block')

# ------------------------------------------------------------------ menu + Thai
rep('sm', '    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)',
 '''    AddWidget(path, T("Tap to Talk / Open / Read"), WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_ENHANCEMENT("TouchTapInteract"))
        .Options(CheckboxOptions().DefaultValue(true).Tooltip(
            T("When the A button shows an action (Speak, Check, Open, Grab...), tap the character, sign or chest on "
              "the screen to do it. You still have to walk up to it first. Needs Tap to Lock On.")));
    AddWidget(path, T("Sprint Button (Stamina)"), WIDGET_CVAR_CHECKBOX)''', 'menu')

rep('tt', '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n',
 '{ "Tap to Lock On", "แตะเพื่อล็อกเป้า" },\n'
 '{ "Tap to Talk / Open / Read", "แตะเพื่อคุย/เปิด/อ่าน" },\n'
 '{ "When the A button shows an action (Speak, Check, Open, Grab...), tap the character, sign or chest on the screen to do it. You still have to walk up to it first. Needs Tap to Lock On.", '
 '"เมื่อปุ่ม A ขึ้นคำสั่ง (คุย ดู เปิด หยิบ...) ให้แตะที่ตัวละคร ป้าย หรือหีบบนจอเพื่อทำคำสั่งนั้น ยังต้องเดินเข้าไปใกล้ก่อน ต้องเปิด \\"แตะเพื่อล็อกเป้า\\" ด้วย" },\n', 'thai')

if bad:
    sys.exit('แก้ไม่ครบ (%d จุด) ยังไม่ได้เขียนไฟล์ใดๆ' % len(bad))
for k, p in FILES.items():
    out = data[k].replace('\n', '\r\n') if crlf[k] else data[k]
    open(p, 'wb').write(out.encode('utf-8'))
print('เรียบร้อย: เปิด/ปิด "แตะเพื่อคุย/เปิด/อ่าน" ได้ในเมนู')
