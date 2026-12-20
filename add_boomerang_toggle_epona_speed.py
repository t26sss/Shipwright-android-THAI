#!/usr/bin/env python3
# 1) Boomerang free camera can be switched on/off: Enhancements > Items > Boomerang
#    ("Free Camera While Boomerang is Thrown", default ON).
# 2) Cheats > Speed Modifier gets an "Epona Multiplier" slider (default 100% = normal).
# Works whether or not fix_boomerang_camera.py was already applied.
# Run from the repo root (~/soh-931):  python3 add_boomerang_toggle_epona_speed.py
import sys

PLAYER = "soh/src/overlays/actors/ovl_player_actor/z_player.c"
HORSE = "soh/src/overlays/actors/ovl_En_Horse/z_en_horse.c"
MENU = "soh/soh/SohGui/SohMenuEnhancements.cpp"
THAI = "soh/soh/SohGui/ThaiTable.inc"


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def write(p, s):
    with open(p, "w", encoding="utf-8") as f:
        f.write(s)
    print("patched", p)


def once(s, old, new, where):
    if s.count(old) != 1:
        sys.exit(f"ERROR: pattern found {s.count(old)}x (need 1) in {where}:\n{old[:140]}")
    return s.replace(old, new)


# ---------------------------------------------------------------- z_player.c: boomerang camera
s = read(PLAYER)
if "Ship_Mobile_HasTouchCameraInput" not in s:
    # the earlier fix_boomerang_camera.py has not been applied yet: apply it now
    s = once(s, "extern void Ship_Mobile_HandleTouchCamera(f32* camX, f32* camY);\n",
             "extern void Ship_Mobile_HandleTouchCamera(f32* camX, f32* camY);\n"
             "extern bool Ship_Mobile_HasTouchCameraInput(void);\n", PLAYER)
    s = once(
        s,
        "                Camera_SetParam(Play_GetCamera(play, CAM_ID_MAIN), 8, this->boomerangActor);\n",
        "#ifdef __ANDROID__\n"
        "                // THAI: the follow-boomerang camera ignores the finger-drag camera. If the finger is turning\n"
        "                // the camera (or free look is already on), use the normal free-look camera instead.\n"
        "                if (camMode == CAM_MODE_FOLLOWBOOMERANG &&\n"
        "                    (play->manualCamera || Ship_Mobile_HasTouchCameraInput())) {\n"
        "                    camMode = CAM_MODE_NORMAL;\n"
        "                }\n"
        "#endif\n"
        "                if (camMode == CAM_MODE_FOLLOWBOOMERANG) {\n"
        "                    Camera_SetParam(Play_GetCamera(play, CAM_ID_MAIN), 8, this->boomerangActor);\n"
        "                }\n", PLAYER)

if 'CVAR_ENHANCEMENT("BoomerangFreeCamera")' not in s:
    s = once(
        s,
        "                if (camMode == CAM_MODE_FOLLOWBOOMERANG &&\n"
        "                    (play->manualCamera || Ship_Mobile_HasTouchCameraInput())) {\n",
        "                if (CVarGetInteger(CVAR_ENHANCEMENT(\"BoomerangFreeCamera\"), 1) &&\n"
        "                    camMode == CAM_MODE_FOLLOWBOOMERANG &&\n"
        "                    (play->manualCamera || Ship_Mobile_HasTouchCameraInput())) {\n", PLAYER)
write(PLAYER, s)

# ---------------------------------------------------------------- z_en_horse.c: Epona speed
h = read(HORSE)
if "SpeedModifier.EponaValue" not in h:
    start = h.index("void EnHorse_UpdateSpeed(EnHorse* this, PlayState* play, f32 brakeDecel")
    end = h.index("void EnHorse_StartMountedIdleResetAnim(EnHorse* this) {", start)
    body = h[start:end]
    body = once(body, "    s16 turn;\n\n    if (!EnHorse_PlayerCanMove(this, play)) {",
                "    s16 turn;\n"
                "    // THAI: Epona speed multiplier (Cheats > Speed Modifier). 1.0 = vanilla.\n"
                "    f32 eponaMult = CVarGetFloat(CVAR_CHEAT(\"SpeedModifier.EponaValue\"), 1.0f);\n"
                "    f32 boostSpeed = this->boostSpeed * eponaMult;\n\n"
                "    if (!EnHorse_PlayerCanMove(this, play)) {", "EnHorse_UpdateSpeed")
    body = once(body, "    baseSpeed *= EnHorse_SlopeSpeedMultiplier(this, play);\n",
                "    baseSpeed *= EnHorse_SlopeSpeedMultiplier(this, play) * eponaMult;\n", "EnHorse_UpdateSpeed")
    if body.count("this->boostSpeed") != 5:  # 1 in the new line + 4 uses
        sys.exit(f"ERROR: expected 5 'this->boostSpeed' in EnHorse_UpdateSpeed, found {body.count('this->boostSpeed')}")
    head, sep, rest = body.partition("f32 boostSpeed = this->boostSpeed * eponaMult;\n")
    rest = rest.replace("this->boostSpeed", "boostSpeed")
    body = head + sep + rest
    h = h[:start] + body + h[end:]
    h = once(h, "    speed = this->actor.speedXZ / this->boostSpeed;\n    turnVel = this->actor.shape.rot.y - this->lastYaw;",
             "    speed = this->actor.speedXZ / (this->boostSpeed * CVarGetFloat(CVAR_CHEAT(\"SpeedModifier.EponaValue\"), 1.0f));\n"
             "    turnVel = this->actor.shape.rot.y - this->lastYaw;", "EnHorse_TiltBody")
    write(HORSE, h)
else:
    print("horse already patched")

# ---------------------------------------------------------------- menu
m = read(MENU)
if "BoomerangFreeCamera" not in m:
    m = once(
        m,
        "                                           \"it's in the air.\")));\n",
        "                                           \"it's in the air.\")));\n"
        "    AddWidget(path, T(\"Free Camera While Boomerang is Thrown\"), WIDGET_CVAR_CHECKBOX)\n"
        "        .CVar(CVAR_ENHANCEMENT(\"BoomerangFreeCamera\"))\n"
        "        .Options(CheckboxOptions().DefaultValue(true).Tooltip(\n"
        "            T(\"While the Boomerang is in the air, dragging a finger on the screen turns the camera freely \"\n"
        "              \"instead of being stuck on the Boomerang. If you do not touch the camera it still follows the \"\n"
        "              \"Boomerang. Touch screen only.\")));\n", MENU)
if "SpeedModifier.EponaValue" not in m:
    m = once(m, "    { \"SpeedModifier.Value\", true },\n",
             "    { \"SpeedModifier.Value\", true },\n    { \"SpeedModifier.EponaValue\", true },\n", MENU)
    m = once(
        m,
        "            \"%.0f%%\"));\n    AddWidget(path, T(\"Button Combination:\"), WIDGET_CVAR_BTN_SELECTOR)\n",
        "            \"%.0f%%\"));\n"
        "    AddWidget(path, T(\"Epona Multiplier:\"), WIDGET_CVAR_SLIDER_FLOAT)\n"
        "        .CVar(CVAR_CHEAT(\"SpeedModifier.EponaValue\"))\n"
        "        .Options(FloatSliderOptions()\n"
        "                     .IsPercentage()\n"
        "                     .Min(0.5f)\n"
        "                     .Max(5.0f)\n"
        "                     .DefaultValue(1.0f)\n"
        "                     .ShowButtons(true)\n"
        "                     .Format(\"%.0f%%\")\n"
        "                     .Tooltip(T(\"Multiplies Epona's speed while riding (walking, trotting and galloping). 100% is \"\n"
        "                                \"normal. Always on, no button needed.\")));\n"
        "    AddWidget(path, T(\"Button Combination:\"), WIDGET_CVAR_BTN_SELECTOR)\n", MENU)
write(MENU, m)

# ---------------------------------------------------------------- Thai strings
t = read(THAI)
add = [
    ("Free Camera While Boomerang is Thrown", "หมุนกล้องได้ขณะบูมเมอแรงบิน"),
    ("While the Boomerang is in the air, dragging a finger on the screen turns the camera freely instead of being "
     "stuck on the Boomerang. If you do not touch the camera it still follows the Boomerang. Touch screen only.",
     "ขณะบูมเมอแรงอยู่กลางอากาศ การลากนิ้วบนหน้าจอจะหมุนกล้องได้อิสระ ไม่ติดอยู่กับบูมเมอแรง ถ้าไม่แตะกล้อง "
     "กล้องยังตามบูมเมอแรงเหมือนเดิม ใช้ได้เฉพาะหน้าจอสัมผัส"),
    ("Epona Multiplier:", "ตัวคูณความเร็วเอโพนา:"),
    ("Multiplies Epona's speed while riding (walking, trotting and galloping). 100% is normal. Always on, no button "
     "needed.",
     "คูณความเร็วเอโพนาขณะขี่ (เดิน วิ่งเหยาะ และควบ) 100% คือปกติ ทำงานตลอด ไม่ต้องกดปุ่ม"),
]
if not t.endswith("\n"):
    t += "\n"
for en, th in add:
    if f'{{ "{en}"' in t:
        continue
    t += f'{{ "{en}", "{th}" }},\n'
write(THAI, t)
print("done")
