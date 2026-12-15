# -*- coding: utf-8 -*-
# แพตช์: หมุนกล้องเยอะๆ แล้วมองทะลุผนัง/พื้น
# สาเหตุ: กล้องอิสระ (Camera_Free) ดันกล้องออกจากผนังแค่ 1 หน่วย แต่ระยะตัดภาพใกล้ (near plane) คือ 10 หน่วย
#         ผนังที่อยู่ติดกล้องเลยถูกตัดทิ้งจนเห็นทะลุไปด้านหลัง
# แก้: ถ้ากล้องชนผนัง ให้ดันกล้องออกจากผนังตามแนวฉากของผนังอีก 20 หน่วย ถ้าดันแล้วไปติดผนังอีกด้าน
#      (มุมห้อง) ให้ขยับเข้าหาตัวละครแทน
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python camera_wall_fix.py
import sys

P = 'soh/src/code/z_camera.c'
try:
    raw = open(P, 'rb').read().decode('utf-8')
except OSError:
    sys.exit('!! ไม่พบ ' + P + ' (ต้องรันในโฟลเดอร์ repo)')
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')

if 'THAI: keep the free camera' in t:
    sys.exit('เคยแก้แล้ว')

old = ('    if (camera->status == CAM_STAT_ACTIVE) {\n'
       '        sp6C.pos = *eyeNext;\n'
       '        Camera_BGCheckInfo(camera, at, &sp6C);\n'
       '        *eye = sp6C.pos;\n'
       '    }\n')
if t.count(old) != 1:
    sys.exit('!! หาจุดแก้ใน Camera_Free ไม่เจอ (พบ %d)' % t.count(old))

new = ('    if (camera->status == CAM_STAT_ACTIVE) {\n'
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
t = t.replace(old, new, 1)
if crlf:
    t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('ok')
