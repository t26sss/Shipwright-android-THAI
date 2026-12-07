import sys
p='Android/app/src/main/java/com/dishii/soh/MainActivity.java'
raw=open(p,'rb').read().decode('utf-8'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
old='''                        if (dx * dx + dy * dy > hitRadius * hitRadius) {
                            return false;
                        }
'''
new='''                        if (dx * dx + dy * dy > hitRadius * hitRadius) {
                            // Not on the stick: do not start it, but keep receiving this touch so that taps on game
                            // menus (handleGameMenuTap, which needs the finger-up event) still work.
                            return true;
                        }
'''
if 'keep receiving this touch' in t: sys.exit('เคยแก้แล้ว')
if t.count(old)!=1: sys.exit('!! ไม่พบจุดที่จะแก้ (%d)'%t.count(old))
t=t.replace(old,new)
if crlf: t=t.replace('\n','\r\n')
open(p,'wb').write(t.encode('utf-8')); print('ok')
