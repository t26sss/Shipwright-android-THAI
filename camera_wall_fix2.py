# -*- coding: utf-8 -*-
# แพตช์แก้ camera_wall_fix.py: ตอนยืนชิดกำแพงแล้วหมุนกล้อง กล้องไปอยู่อีกฝั่งของตัวละคร (ด้านหลัง) แล้วหมุนกลับด้าน
# สาเหตุ: เดิมดันกล้องออกจากผนัง 20 หน่วยตามแนวฉากของผนัง ถ้าตัวละครอยู่ใกล้ผนังมาก กล้องจะข้ามไปอีกฝั่งของตัวละคร
# แก้: ดันตามแนวฉากเฉพาะเมื่อกล้องยังอยู่ฝั่งเดิมของตัวละคร (มุมต่างจากทิศที่ต้องการไม่เกิน 45 องศา)
#      ถ้าไม่ใช่ ให้ขยับกล้องเข้าหาตัวละครตามแนวสายตาแทน (ทิศไม่เปลี่ยน จึงไม่กลับด้าน)
# ใช้ได้ทั้งตอนที่เคยรัน camera_wall_fix.py แล้ว และตอนที่ยังไม่เคยรัน
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python camera_wall_fix2.py
import sys

P = 'soh/src/code/z_camera.c'
try:
    raw = open(P, 'rb').read().decode('utf-8')
except OSError:
    sys.exit('!! ไม่พบ ' + P + ' (ต้องรันในโฟลเดอร์ repo)')
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')

if 'THAI: v2 same-side' in t:
    sys.exit('เคยแก้แล้ว')

ORIG = ('    if (camera->status == CAM_STAT_ACTIVE) {\n'
        '        sp6C.pos = *eyeNext;\n'
        '        Camera_BGCheckInfo(camera, at, &sp6C);\n'
        '        *eye = sp6C.pos;\n'
        '    }\n')

V1 = ('    if (camera->status == CAM_STAT_ACTIVE) {\n'
      '        sp6C.pos = *eyeNext;\n'
      '        s32 thaiHit = Camera_BGCheckInfo(camera, at, &sp6C);\n'
      '        // THAI: keep the free camera away from walls/floors. It was only pushed 1 unit off the surface, but the\n'
      '        // near plane is 10 units, so the wall got clipped and you could see through it.\n'
      '        if (thaiHit != 0) {\n'
      '            CamColChk pushed;\n'
      '            pushed.pos.x = sp6C.pos.x + sp6C.norm.x * 20.0f;\n'
      '            pushed.pos.y = sp6C.pos.y + sp6C.norm.y * 20.0f;\n'
      '            pushed.pos.z = sp6C.pos.z + sp6C.norm.z * 20.0f;\n'
      '            if (Camera_BGCheckInfo(camera, at, &pushed) == 0) {\n'
      '                // nothing between the player and the pushed position\n'
      '                sp6C.pos = pushed.pos;\n'
      '            } else {\n'
      '                // corner: move toward the player along the view line instead\n'
      '                VecSph thaiOff;\n'
      '                OLib_Vec3fDiffToVecSphGeo(&thaiOff, at, &sp6C.pos);\n'
      '                thaiOff.r = fmaxf(thaiOff.r - 20.0f, thaiOff.r * 0.5f);\n'
      '                Camera_Vec3fVecSphGeoAdd(&sp6C.pos, at, &thaiOff);\n'
      '            }\n'
      '        }\n'
      '        *eye = sp6C.pos;\n'
      '    }\n')

V2 = ('    if (camera->status == CAM_STAT_ACTIVE) {\n'
      '        sp6C.pos = *eyeNext;\n'
      '        s32 thaiHit = Camera_BGCheckInfo(camera, at, &sp6C);\n'
      '        // THAI: keep the free camera away from walls/floors. It was only pushed 1 unit off the surface, but the\n'
      '        // near plane is 10 units, so the wall got clipped and you could see through it.\n'
      '        // THAI: v2 same-side check: never let the push move the camera to the other side of the player,\n'
      '        // otherwise the camera flips behind the player and turns the wrong way.\n'
      '        if (thaiHit != 0) {\n'
      '            Vec3f thaiWant = { eyeNext->x - at->x, eyeNext->y - at->y, eyeNext->z - at->z };\n'
      '            CamColChk pushed;\n'
      '            pushed.pos.x = sp6C.pos.x + sp6C.norm.x * 20.0f;\n'
      '            pushed.pos.y = sp6C.pos.y + sp6C.norm.y * 20.0f;\n'
      '            pushed.pos.z = sp6C.pos.z + sp6C.norm.z * 20.0f;\n'
      '            Vec3f thaiNew = { pushed.pos.x - at->x, pushed.pos.y - at->y, pushed.pos.z - at->z };\n'
      '            f32 thaiWantLen = sqrtf(thaiWant.x * thaiWant.x + thaiWant.y * thaiWant.y + thaiWant.z * thaiWant.z);\n'
      '            f32 thaiNewLen = sqrtf(thaiNew.x * thaiNew.x + thaiNew.y * thaiNew.y + thaiNew.z * thaiNew.z);\n'
      '            f32 thaiDot = thaiWant.x * thaiNew.x + thaiWant.y * thaiNew.y + thaiWant.z * thaiNew.z;\n'
      '            s32 thaiSameSide = (thaiWantLen > 1.0f) && (thaiNewLen > 1.0f) && (thaiDot > 0.7f * thaiWantLen * thaiNewLen);\n'
      '            if (thaiSameSide && Camera_BGCheckInfo(camera, at, &pushed) == 0) {\n'
      '                // nothing between the player and the pushed position\n'
      '                sp6C.pos = pushed.pos;\n'
      '            } else {\n'
      '                // too close to the wall / corner: move toward the player along the view line instead\n'
      '                VecSph thaiOff;\n'
      '                OLib_Vec3fDiffToVecSphGeo(&thaiOff, at, &sp6C.pos);\n'
      '                thaiOff.r = fmaxf(thaiOff.r - 20.0f, thaiOff.r * 0.5f);\n'
      '                Camera_Vec3fVecSphGeoAdd(&sp6C.pos, at, &thaiOff);\n'
      '            }\n'
      '        }\n'
      '        *eye = sp6C.pos;\n'
      '    }\n')

if t.count(V1) == 1:
    t = t.replace(V1, V2, 1)
elif t.count(ORIG) == 1:
    t = t.replace(ORIG, V2, 1)
else:
    sys.exit('!! หาจุดแก้ใน Camera_Free ไม่เจอ (V1=%d, เดิม=%d)' % (t.count(V1), t.count(ORIG)))
if crlf:
    t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('ok')
