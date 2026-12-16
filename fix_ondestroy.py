#!/usr/bin/env python3
# Merges the two onDestroy() methods in MainActivity.java into one.
p = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
s = open(p, encoding='utf-8').read()

thai = '''    // SDL keeps the process alive after the game quits (Apply & Close in the mod menu, the Quit button). The native
    // code's statics are then stale and the next launch in that same process crashes, so the game had to be opened
    // twice. End the process once the activity is really finishing; the next launch starts clean.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) {
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

'''
gate = '''    @Override
    protected void onDestroy() {
        activitySetupGate.close();
        super.onDestroy();
    }
'''
merged = '''    // SDL keeps the process alive after the game quits (Apply & Close in the mod menu, the Quit button). The native
    // code's statics are then stale and the next launch in that same process crashes, so the game had to be opened
    // twice. End the process once the activity is really finishing; the next launch starts clean.
    @Override
    protected void onDestroy() {
        activitySetupGate.close();
        super.onDestroy();
        if (isFinishing()) {
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }
'''
if s.count(thai) != 1 or s.count(gate) != 1:
    raise SystemExit('ERROR: expected text not found exactly once (thai=%d, gate=%d). Nothing written.' % (s.count(thai), s.count(gate)))
s = s.replace(thai, '').replace(gate, merged)
assert s.count('void onDestroy()') == 1
open(p, 'w', encoding='utf-8').write(s)
print('fixed: onDestroy() merged into one method')
