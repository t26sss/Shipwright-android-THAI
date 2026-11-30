import sys
p='Android/app/src/main/res/layout/touchcontrol_overlay.xml'
raw=open(p,'rb').read().decode('utf-8'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
pairs=[('app:layout_constraintGuide_percent="0.46"','app:layout_constraintGuide_percent="0.50"'),
       ('app:layout_constraintGuide_percent="0.52"','app:layout_constraintGuide_percent="0.50"')]
done=0
for old,new in pairs:
    if t.count(old)==1: t=t.replace(old,new); done+=1
    elif t.count(old)>1: sys.exit('!! พบ %s มากกว่า 1 จุด'%old)
if done==0: sys.exit('ไม่พบค่าที่จะแก้ (อาจแก้ไปแล้ว)')
if crlf: t=t.replace('\n','\r\n')
open(p,'wb').write(t.encode('utf-8')); print('ok แก้ %d จุด'%done)
