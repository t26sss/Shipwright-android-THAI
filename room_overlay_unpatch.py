#!/usr/bin/env python3
"""room_overlay_unpatch.py
Undoes room_overlay_patch.py: removes the room overlay code from
  soh/src/code/z_room.c, soh/soh/ResourceManagerHelpers.h, soh/soh/ResourceManagerHelpers.cpp
Run it from the repo root (the folder that contains soh/ and Android/), then rebuild the game.
Safe to run more than once. Only the lines added by room_overlay_patch.py are removed.
"""
import os, sys

def edit(path, fn):
    if not os.path.exists(path):
        print("NOT FOUND:", path, "- run this script from the repo root (the folder that contains soh/ and Android/)")
        return False
    with open(path, "rb") as f:
        raw = f.read().decode("utf-8")
    crlf = "\r\n" in raw
    src = raw.replace("\r\n", "\n")
    new = fn(src)
    if new == src:
        print("nothing to remove:", path)
        return True
    if crlf:
        new = new.replace("\n", "\r\n")
    with open(path, "wb") as f:
        f.write(new.encode("utf-8"))
    print("restored:", path)
    return True

def z_room(src):
    call = "        Room_DrawOverlay(play, room, flags);\n"
    src = src.replace(call, "", 1)
    a = src.find("\n// room overlay (added by room_overlay_patch.py)")
    b = src.find("void Room_Draw(PlayState* play, Room* room, u32 flags) {")
    if a != -1 and b != -1 and a < b:
        src = src[:a] + src[b:]
    src = src.replace("#include <string.h>\n#include <stdio.h>\n", "#include <string.h>\n", 1)
    return src

def header(src):
    return src.replace("void ResourceMgr_ApplyRoomHide(const char* hidePath);\n", "", 1)

def cpp(src):
    a = src.find("\n// ---- room overlay: hide original room pieces listed in")
    if a != -1:
        src = src[:a]
    extra = "#include <climits>\n#include <cstring>\n#include <string>\n#include <unordered_map>\n#include <unordered_set>\n"
    return src.replace(extra, "", 1)

ok = True
ok &= edit(os.path.join("soh", "src", "code", "z_room.c"), z_room)
ok &= edit(os.path.join("soh", "soh", "ResourceManagerHelpers.h"), header)
ok &= edit(os.path.join("soh", "soh", "ResourceManagerHelpers.cpp"), cpp)
print("done - rebuild the game" if ok else "some files were not found - check you are in the repo root")
sys.exit(0 if ok else 1)
