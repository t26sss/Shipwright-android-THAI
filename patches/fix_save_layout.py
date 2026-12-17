#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 fix_save_layout.py
# สำรองตำแหน่งปุ่มทัช / ขนาด / การตั้งค่าทัช ไว้ในโฟลเดอร์ SOH (ไฟล์ touch_prefs_backup.json)
# ลบแอปลงใหม่แล้วเปิดครั้งแรก (หลังให้สิทธิ์ไฟล์) จะดึงกลับมาให้เอง
import sys

def load(p):
    try: raw = open(p, 'rb').read().decode('utf-8')
    except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % p)
    return raw.replace('\r\n', '\n'), '\r\n' in raw

def save(p, t, crlf):
    open(p, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('utf-8'))

def rep(t, o, n, name):
    if t.count(o) != 1: sys.exit('!! หาจุดแก้ไม่เจอ/ซ้ำ: %s (%d)' % (name, t.count(o)))
    return t.replace(o, n)

JV = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
t, c = load(JV)
if 'PREFS_BACKUP_FILE' in t: sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')

NEW = r'''    // THAI: backup of the touch layout + settings. The prefs live in the app's private storage, which a reinstall
    // wipes, so a copy is kept in the SOH data folder (touch_prefs_backup.json) and put back on the first start
    // after a reinstall (once the storage permission is granted).
    private static final String PREFS_BACKUP_FILE = "touch_prefs_backup.json";
    private static final String PREF_BACKUP_CHECKED = "prefsBackupChecked";
    private boolean prefsBackupReady = false;
    private final Handler prefsBackupHandler = new Handler(Looper.getMainLooper());
    private final Runnable prefsBackupRunnable = new Runnable() {
        @Override
        public void run() {
            writePrefsBackup();
        }
    };
    private final SharedPreferences.OnSharedPreferenceChangeListener prefsBackupListener =
            new SharedPreferences.OnSharedPreferenceChangeListener() {
                @Override
                public void onSharedPreferenceChanged(SharedPreferences sp, String key) {
                    if (!prefsBackupReady || isPrefsBackupExcluded(key)) return;
                    prefsBackupHandler.removeCallbacks(prefsBackupRunnable);
                    prefsBackupHandler.postDelayed(prefsBackupRunnable, 1500);
                }
            };

    private static boolean isPrefsBackupExcluded(String key) {
        return PREF_DATA_ROOT_PATH.equals(key) || PREF_LEGACY_DATA_MIGRATION_COMPLETE.equals(key)
                || PREF_BACKUP_CHECKED.equals(key) || "appVersion".equals(key);
    }

    private void startPrefsBackup() {
        if (prefsBackupReady) return;
        prefsBackupReady = true;
        preferences.registerOnSharedPreferenceChangeListener(prefsBackupListener);
        // save what is already set up, so an existing layout is covered without having to change anything
        prefsBackupHandler.postDelayed(prefsBackupRunnable, 3000);
    }

    private void flushPrefsBackup() {
        if (!prefsBackupReady) return;
        prefsBackupHandler.removeCallbacks(prefsBackupRunnable);
        writePrefsBackup();
    }

    private void writePrefsBackup() {
        if (preferences == null || !hasStoragePermission()) return;
        final String json;
        try {
            org.json.JSONArray items = new org.json.JSONArray();
            for (Map.Entry<String, ?> e : preferences.getAll().entrySet()) {
                String k = e.getKey();
                Object v = e.getValue();
                if (k == null || v == null || isPrefsBackupExcluded(k)) continue;
                try {
                    org.json.JSONObject o = new org.json.JSONObject();
                    o.put("k", k);
                    if (v instanceof Boolean) {
                        o.put("t", "b");
                        o.put("v", ((Boolean) v).booleanValue());
                    } else if (v instanceof Integer) {
                        o.put("t", "i");
                        o.put("v", ((Integer) v).intValue());
                    } else if (v instanceof Long) {
                        o.put("t", "l");
                        o.put("v", ((Long) v).longValue());
                    } else if (v instanceof Float) {
                        o.put("t", "f");
                        o.put("v", (double) ((Float) v).floatValue());
                    } else if (v instanceof String) {
                        o.put("t", "s");
                        o.put("v", (String) v);
                    } else if (v instanceof java.util.Set) {
                        org.json.JSONArray arr = new org.json.JSONArray();
                        for (Object s : (java.util.Set<?>) v) arr.put(String.valueOf(s));
                        o.put("t", "ss");
                        o.put("v", arr);
                    } else {
                        continue;
                    }
                    items.put(o);
                } catch (Throwable ignored) {
                    // one bad value must not lose the rest
                }
            }
            org.json.JSONObject root = new org.json.JSONObject();
            root.put("version", 1);
            root.put("items", items);
            json = root.toString();
        } catch (Throwable t) {
            Log.e("SoH", "prefs backup failed", t);
            return;
        }

        final List<File> targets = new ArrayList<>();
        File current = getTargetRootFolder();
        targets.add(current);
        File def = getDefaultDataRootFolder();
        if (def.isDirectory() && !def.getAbsolutePath().equals(current.getAbsolutePath())) {
            targets.add(def);
        }
        new Thread(() -> {
            for (File dir : targets) {
                try {
                    if (!dir.isDirectory() && !dir.mkdirs()) continue;
                    File tmp = new File(dir, PREFS_BACKUP_FILE + ".tmp");
                    File out = new File(dir, PREFS_BACKUP_FILE);
                    java.io.FileOutputStream fos = new java.io.FileOutputStream(tmp);
                    try {
                        fos.write(json.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                        fos.flush();
                    } finally {
                        fos.close();
                    }
                    if (out.exists() && !out.delete()) continue;
                    tmp.renameTo(out);
                } catch (Throwable t) {
                    Log.e("SoH", "prefs backup write failed: " + dir, t);
                }
            }
        }).start();
    }

    private File findPrefsBackupFile() {
        File best = null;
        List<File> dirs = new ArrayList<>();
        dirs.add(getDefaultDataRootFolder());
        try {
            for (DataRootOption o : getDataRootOptions()) dirs.add(o.folder);
        } catch (Throwable ignored) {
        }
        for (File dir : dirs) {
            File f = new File(dir, PREFS_BACKUP_FILE);
            if (f.isFile() && f.length() > 0 && (best == null || f.lastModified() > best.lastModified())) {
                best = f;
            }
        }
        return best;
    }

    private boolean applyPrefsBackup(File file) throws Exception {
        java.io.ByteArrayOutputStream bos = new java.io.ByteArrayOutputStream();
        java.io.FileInputStream fis = new java.io.FileInputStream(file);
        try {
            byte[] buf = new byte[4096];
            int n;
            while ((n = fis.read(buf)) > 0) bos.write(buf, 0, n);
        } finally {
            fis.close();
        }
        org.json.JSONObject root = new org.json.JSONObject(new String(bos.toByteArray(),
                java.nio.charset.StandardCharsets.UTF_8));
        org.json.JSONArray items = root.getJSONArray("items");
        SharedPreferences.Editor ed = preferences.edit();
        int count = 0;
        for (int i = 0; i < items.length(); i++) {
            try {
                org.json.JSONObject o = items.getJSONObject(i);
                String k = o.getString("k");
                String type = o.getString("t");
                if (isPrefsBackupExcluded(k)) continue;
                if (type.equals("b")) ed.putBoolean(k, o.getBoolean("v"));
                else if (type.equals("i")) ed.putInt(k, o.getInt("v"));
                else if (type.equals("l")) ed.putLong(k, o.getLong("v"));
                else if (type.equals("f")) ed.putFloat(k, (float) o.getDouble("v"));
                else if (type.equals("s")) ed.putString(k, o.getString("v"));
                else if (type.equals("ss")) {
                    java.util.HashSet<String> set = new java.util.HashSet<>();
                    org.json.JSONArray arr = o.getJSONArray("v");
                    for (int j = 0; j < arr.length(); j++) set.add(arr.getString(j));
                    ed.putStringSet(k, set);
                } else continue;
                count++;
            } catch (Throwable ignored) {
            }
        }
        ed.commit();
        Log.i("SoH", "restored " + count + " prefs from " + file);
        return count > 0;
    }

    // True when the layout was restored after the touch overlay had already been built: the activity restarts so the
    // buttons are laid out again from the restored values (the game has not started yet at this point).
    private boolean restorePrefsBackupIfNeeded() {
        if (preferences.getBoolean(PREF_BACKUP_CHECKED, false)) return false;
        boolean restored = false;
        try {
            File f = findPrefsBackupFile();
            if (f != null) restored = applyPrefsBackup(f);
        } catch (Throwable t) {
            Log.e("SoH", "prefs restore failed", t);
        }
        preferences.edit().putBoolean(PREF_BACKUP_CHECKED, true).commit();
        if (restored && overlayView != null) {
            prefsBackupHandler.post(new Runnable() {
                @Override
                public void run() {
                    recreate();
                }
            });
            return true;
        }
        return false;
    }

    private void beginSetupOrChooseDataRoot() {
        if (restorePrefsBackupIfNeeded()) {
            return;
        }
        startPrefsBackup();
        if (!preferences.contains(PREF_DATA_ROOT_PATH)) {
'''
t = rep(t, '''    private void beginSetupOrChooseDataRoot() {
        if (!preferences.contains(PREF_DATA_ROOT_PATH)) {
''', NEW, 'beginSetupOrChooseDataRoot')

t = rep(t, '''        super.onPause();
        setItemButtonHeld(false);
        mIsAiming = false;
''', '''        super.onPause();
        setItemButtonHeld(false);
        mIsAiming = false;
        flushPrefsBackup();
''', 'onPause')
save(JV, t, c)
print('เรียบร้อย')
