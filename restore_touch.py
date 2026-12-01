#!/usr/bin/env python3
# รันในโฟลเดอร์ repo:  python3 restore_touch.py
# คอมมิต d9149730 ("Keep Z bars...") เอาไฟล์เวอร์ชันเก่ามาทับ MainActivity.java, touchcontrol_overlay.xml
# และ SohMenuSettings.cpp ทำให้ระบบแตะเมนู / แก้อนาล็อก / รูปปุ่ม / ความชัดปุ่ม หายไปหมด
# สคริปต์นี้ดึงไฟล์ 3 ตัวนั้นกลับมาจากคอมมิตก่อนหน้า แล้วเติมส่วน "จุดแตะดาบ (B)" ที่คอมมิตนั้นเพิ่มไว้กลับเข้าไป
import subprocess, sys, os
BAD = 'd9149730'
J = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
X = 'Android/app/src/main/res/layout/touchcontrol_overlay.xml'
C = 'soh/soh/SohGui/SohMenuSettings.cpp'

def sh(*a):
    r = subprocess.run(a, capture_output=True)
    if r.returncode != 0:
        sys.exit('!! คำสั่ง git ไม่สำเร็จ: %s\n%s' % (' '.join(a), r.stderr.decode('utf-8', 'replace')))
    return r.stdout
if not os.path.exists(J): sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % J)
r = subprocess.run(['git', 'cat-file', '-e', BAD], capture_output=True)
if r.returncode != 0:
    print('ยังไม่มีคอมมิต %s ในเครื่อง กำลัง git fetch ...' % BAD)
    sh('git', 'fetch', 'origin', 'thai-9.3.1')

def old(path):
    return sh('git', 'show', '%s^:%s' % (BAD, path)).decode('utf-8')

cur = open(J, 'rb').read().decode('utf-8')
if 'handleGameMenuTap' in cur and 'applyTouchButtonStyle' in cur:
    sys.exit('ไฟล์ MainActivity.java มีระบบแตะเมนูอยู่แล้ว ไม่ต้องกู้คืน')

bad = []
def rep(t, o, n, tag):
    if t.count(o) != 1:
        bad.append(tag); print('  !! หาจุดที่จะแก้ไม่เจอ:', tag, '(%d)' % t.count(o)); return t
    return t.replace(o, n)
def crlf_of(p):
    return b'\r\n' in open(p, 'rb').read()

# ---- MainActivity.java ----
t = old(J).replace('\r\n', '\n')
t = rep(t, '''    // Tap targets over the HUD's item icons: 0-2 = C-left/down/right, 3-6 = D-pad up/down/left/right.
    private final Button[] itemSlots = new Button[7];''',
'''    // Tap targets over the HUD's item icons: 0-2 = C-left/down/right, 3-6 = D-pad up/down/left/right, 7 = B (sword).
    private final Button[] itemSlots = new Button[8];''', 'slots')
t = rep(t, '            case "itemDR": return "จุดแตะไอเทม D-pad ขวา";\n',
 '            case "itemDR": return "จุดแตะไอเทม D-pad ขวา";\n            case "itemB": return "จุดแตะไอคอนดาบ (B)";\n', 'name')
t = rep(t, '        itemSlots[6] = overlayView.findViewById(R.id.buttonItemDpadRight);\n',
 '        itemSlots[6] = overlayView.findViewById(R.id.buttonItemDpadRight);\n        itemSlots[7] = overlayView.findViewById(R.id.buttonItemB);\n', 'find')
t = rep(t, '"itemDL", "itemDR"};', '"itemDL", "itemDR", "itemB"};', 'names')
t = rep(t, '                {0.1375f, 0.2292f}, {0.1375f, 0.3625f}, {0.2042f, 0.2958f}, {0.0708f, 0.2958f}};',
 '                {0.1375f, 0.2292f}, {0.1375f, 0.3625f}, {0.2042f, 0.2958f}, {0.0708f, 0.2958f},\n                {0.6037f, 0.1343f}};', 'spots')
t = rep(t, 'int size = (i < 3) ? dpToPixels(56) : dpToPixels(48);', 'int size = (i < 3 || i == 7) ? dpToPixels(56) : dpToPixels(48);', 'size')
t = rep(t, 'boolean show = (i < 3 || dpad) && enabled;', 'boolean show = (i < 3 || i == 7 || dpad) && enabled;', 'show')

# ---- touchcontrol_overlay.xml ----
x = old(X).replace('\r\n', '\n')
if 'buttonItemB' not in x:
    last = x.rstrip().rfind('</androidx.constraintlayout.widget.ConstraintLayout>')
    if last < 0:
        last = x.rstrip().rfind('</')
    x = x[:last] + '''    <Button
        android:id="@+id/buttonItemB"
        android:layout_width="56dp"
        android:layout_height="56dp"
        android:background="@android:color/transparent"
        android:stateListAnimator="@null"
        android:visibility="gone"
        app:layout_constraintTop_toTopOf="parent"
        app:layout_constraintEnd_toEndOf="parent"/>
''' + x[last:]
c = old(C).replace('\r\n', '\n')

if bad: sys.exit('มีจุดที่แก้ไม่สำเร็จ: %s (ยังไม่ได้เขียนไฟล์ใด ๆ)' % bad)
for p, s in ((J, t), (X, x), (C, c)):
    if crlf_of(p): s = s.replace('\n', '\r\n')
    open(p, 'wb').write(s.encode('utf-8'))
print('ok  กู้คืน 3 ไฟล์แล้ว (เพิ่มจุดแตะดาบ B กลับให้ด้วย)')

# ---- ยืนยันลบ/คัดลอก: ใช้ buttonIndex ----
F='soh/src/overlays/gamestates/ovl_file_choose/z_file_choose.c'
raw=open(F,'rb').read().decode('utf-8')
a=raw.find('case CM_COPY_CONFIRM:\n        case CM_ERASE_CONFIRM: {') 
if a<0: a=raw.find('case CM_COPY_CONFIRM:\r\n        case CM_ERASE_CONFIRM: {')
if a>=0:
    b=raw.find('this->confirmButtonIndex = sel;',a)
    if b>=0 and b-a<900:
        raw=raw[:b]+'this->buttonIndex = sel;'+raw[b+len('this->confirmButtonIndex = sel;'):]
        open(F,'wb').write(raw.encode('utf-8')); print('ok  แก้ปุ่มยืนยันลบ/คัดลอกแล้ว')
    else: print('ข้าม: หาจุดแก้ confirm ไม่เจอ (อาจแก้แล้ว)')
else: print('ข้าม: หาจุดแก้ confirm ไม่เจอ')

# ---- หน้า PRESS START: ตัวรับปุ่ม Start อยู่ใน En_Mag (โลโก้ Zelda) ----
M='soh/src/overlays/actors/ovl_En_Mag/z_en_mag.c'
m=open(M,'rb').read().decode('utf-8'); nl='\r\n' if '\r\n' in m else '\n'
m=m.replace('\r\n','\n')
if 'TouchMenu_ConsumeTap' in m:
    print('ข้าม: En_Mag มีตัวรับแตะแล้ว')
else:
    a='#include <string.h>\n'
    b='    if (gSaveContext.fileNum != 0xFEDC) {\n        if (this->globalState < MAG_STATE_DISPLAY) {'
    if m.count(a)!=1 or m.count(b)!=1:
        print('!! หาจุดแก้ En_Mag ไม่เจอ')
    else:
        m=m.replace(a,a+'#include "soh/Enhancements/TouchMenu/TouchMenu.h"\n')
        m=m.replace(b,'''    // THAI: tap the screen on the PRESS START title to press Start.
    {
        float touchHx, touchHy;
        TouchMenu_MarkActive();
        if (TouchMenu_ConsumeTap(&touchHx, &touchHy)) {
            play->state.input[0].press.button |= BTN_START;
        }
    }

'''+b)
        open(M,'wb').write(m.replace('\n',nl).encode('utf-8')); print('ok  เพิ่มแตะหน้า PRESS START (En_Mag)')
