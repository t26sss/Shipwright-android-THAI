import sys
p='Android/app/src/main/java/com/dishii/soh/MainActivity.java'
raw=open(p,'rb').read().decode('utf-8'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
old='''                    leftStickPointerId = event.getPointerId(actionIndex);
                    float downX = event.getX(actionIndex);
                    float downY = event.getY(actionIndex);
                    boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
'''
new='''                    float downX = event.getX(actionIndex);
                    float downY = event.getY(actionIndex);
                    boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
                    if (!floating) {
                        // Fixed stick: only start when the finger lands on the stick itself (ring + small margin)
                        float ringCx = leftJoystick.getX() + leftJoystick.getWidth() / 2.0f;
                        float ringCy = leftJoystick.getY() + leftJoystick.getHeight() / 2.0f;
                        float hitRadius = leftJoystick.getWidth() / 2.0f * getStickScale() + dpToPixels(12);
                        float dx = downX - ringCx;
                        float dy = downY - ringCy;
                        if (dx * dx + dy * dy > hitRadius * hitRadius) {
                            return false;
                        }
                    }
                    leftStickPointerId = event.getPointerId(actionIndex);
'''
if 'Fixed stick: only start' in t: sys.exit('เคยแก้แล้ว')
if t.count(old)!=1: sys.exit('!! ไม่พบจุดที่จะแก้ (%d)'%t.count(old))
t=t.replace(old,new)
if crlf: t=t.replace('\n','\r\n')
open(p,'wb').write(t.encode('utf-8')); print('ok')
