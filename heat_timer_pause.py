# -*- coding: utf-8 -*-
# แพตช์: เวลานับถอยหลัง (เช่นเวลาทนความร้อนในวิหารไฟ) ยังนับอยู่ตอนเปิดหน้าไอเทม/แผนที่ใหญ่ -> ให้หยุดนับ
# วิธีใช้: รันในโฟลเดอร์ repo (ที่มีโฟลเดอร์ soh/)   python heat_timer_pause.py
import sys

P = 'soh/src/code/z_parameter.c'
try:
    raw = open(P, 'rb').read().decode('utf-8')
except OSError:
    sys.exit('!! ไม่พบ ' + P + ' (ต้องรันในโฟลเดอร์ repo)')
crlf = '\r\n' in raw
t = raw.replace('\r\n', '\n')

if 'TouchActions_MinimapBigOpen' in t:
    sys.exit('เคยแก้แล้ว')

ext = 'extern int TouchActions_ItemPageOpen(void);\n'
old = ('        if ((play->pauseCtx.state == 0) && (play->pauseCtx.debugState == 0) &&\n'
       '            (play->gameOverCtx.state == GAMEOVER_INACTIVE) && (msgCtx->msgMode == MSGMODE_NONE) &&\n'
       '            !(player->stateFlags2 & PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR) &&\n')
if t.count(ext) != 1 or t.count(old) != 1:
    sys.exit('!! หาจุดแก้ใน z_parameter.c ไม่เจอ (ext=%d, cond=%d)' % (t.count(ext), t.count(old)))

new = ('        // THAI: the timers (heat / countdown) also stop while the item list page or big map is open\n'
       '        if ((play->pauseCtx.state == 0) && (play->pauseCtx.debugState == 0) && !TouchActions_ItemPageOpen() &&\n'
       '            !TouchActions_MinimapBigOpen() &&\n'
       '            (play->gameOverCtx.state == GAMEOVER_INACTIVE) && (msgCtx->msgMode == MSGMODE_NONE) &&\n'
       '            !(player->stateFlags2 & PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR) &&\n')
t = t.replace(ext, ext + 'extern int TouchActions_MinimapBigOpen(void);\n', 1)
t = t.replace(old, new, 1)
if crlf:
    t = t.replace('\n', '\r\n')
open(P, 'wb').write(t.encode('utf-8'))
print('ok')
