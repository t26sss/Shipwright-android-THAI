
package com.dishii.soh;
import org.libsdl.app.SDLActivity;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;

import android.provider.Settings;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.FileOutputStream;
import java.io.FileInputStream;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.HashMap;
import android.widget.SeekBar;

import android.Manifest;
import android.content.pm.PackageManager;
import androidx.core.app.ActivityCompat;
import androidx.core.content.ContextCompat;
import android.os.Build;
import android.view.WindowManager;
import android.widget.Toast;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import android.util.Log;

import android.view.KeyEvent;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.graphics.Rect;
import android.graphics.Color;
import android.graphics.PorterDuff;
import android.os.Looper;
import android.os.Handler;
import android.view.LayoutInflater;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewTreeObserver;
import android.widget.ImageView;
import java.util.Arrays;

import java.util.concurrent.Executors;
import android.app.AlertDialog;

import android.view.InputDevice;
import android.os.Vibrator;
import android.os.VibrationEffect;

//This class is the main SDLActivity and just sets up a bunch of default files
public class MainActivity extends SDLActivity{
    private ControllerMotion controllerMotion;

    // Called by the native gyro mapping for the controller assigned to its port.
    public float[] getControllerGyro(String name) {
        return controllerMotion == null ? null : controllerMotion.read(name);
    }
    public boolean hasControllerGyro(String name) {
        return controllerMotion != null && controllerMotion.has(name);
    }

    SharedPreferences preferences;
    private final SetupGate activitySetupGate = new SetupGate();
    private static volatile SetupGate setupGate = new SetupGate();
    private SetupDiagnostics setupDiagnostics;
    private volatile boolean mIsAiming = false;
    // First-person look started with the Navi (C-up) button: no item is being aimed, so the touch must not fire one.
    private volatile boolean aimFromNavi = false;
    private volatile long naviPressTime = 0;
    private static final int COPY_BUFFER_SIZE = 65536;
    private static final int RUMBLE_MAX_DURATION_MS = 5000;
    private static final String DATA_FOLDER_NAME = BuildConfig.DEBUG ? "SOH93-Test" : "SOH";
    private static String currentDataRootPath = "/storage/emulated/0/" + DATA_FOLDER_NAME;
    private static final String PREF_DATA_ROOT_PATH = "dataRootPath";
    private static final String PREF_LEGACY_DATA_MIGRATION_COMPLETE = "legacyDataMigrationComplete";
    private static final String PREF_TOUCH_CONTROLS_DISABLED = "touchControlsDisabled";
    // Legacy key name: true means the touch controls are hidden, not visible.
    private static final String PREF_TOUCH_CONTROLS_HIDDEN = "controlsVisible";
    private static final String PREF_TOUCH_FACE_BUTTON_LAYOUT = "touchFaceButtonLayout";
    private static final String PREF_TOUCH_LEFT_STICK_FLOATING = "touchLeftStickFloating";
    private static final String PREF_TOUCH_BUTTON_IMAGES = "touchButtonImages";
    private static final String PREF_TOUCH_BUTTON_OPACITY = "touchButtonOpacity";
    private static final int TOUCH_FACE_BUTTON_LAYOUT_ABXY = 0;
    private static final int TOUCH_FACE_BUTTON_LAYOUT_BAYX = 1;
    private static final int TOUCH_FACE_BUTTON_LAYOUT_GAMECUBE = 2;
    private static final String SUPPORT_FILES_VERSION_MARKER = ".android_support_files_version";
    // Bump only for support archive/layout changes. Extractor YAML is content-versioned separately.
    private static final String SUPPORT_FILES_VERSION = "soh-9.3.2-controller-hud-support-2-thai1";
    private AlertDialog dataRootMigrationDialog;
    private AlertDialog setupProgressDialog;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        setupGate = activitySetupGate;
        super.onCreate(savedInstanceState);

        Log.i("SoH", "onCreate start");

        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // Apply Android's immersive window style while support files are prepared,
        // before the native renderer creates its fullscreen window.
        setWindowStyle(true);

        preferences = getSharedPreferences("com.dishii.soh.prefs", Context.MODE_PRIVATE);
        updateCurrentDataRootPath();

        Log.i("SoH", "hasStoragePermission=" + hasStoragePermission());

        // Check if storage permissions are granted
        if (hasStoragePermission()) {
            beginSetupOrChooseDataRoot();
        } else {
            requestStoragePermission();
        }

        setupControllerOverlay();
        attachController();

        Log.i("SoH", "onCreate complete");
    }

    public static boolean waitForSetupFromNative() {
        return setupGate.awaitReady();
    }

    public static String getDataRootPathFromNative() {
        return currentDataRootPath;
    }

    private void doVersionCheck() {
        int currentVersion = BuildConfig.VERSION_CODE;
        int storedVersion = preferences.getInt("appVersion", 1);

        if (currentVersion > storedVersion) {
            preferences.edit().putInt("appVersion", currentVersion).apply();
        }
    }

    private void refreshBundledSupportFiles() throws IOException {
        File targetRootFolder = getTargetRootFolder();

        // These files come from the APK. ROM archives are user-generated and
        // are retained across support updates; native version checks request
        // re-extraction only when their format is actually incompatible.
        deleteRequiredFile(new File(targetRootFolder, "soh.otr"));
        deleteRequiredFile(new File(targetRootFolder, "soh.o2r"));
        deleteRequiredFile(getSupportFilesMarkerFile(targetRootFolder));
    }

    private File getSupportFilesMarkerFile(File targetRootFolder) {
        return new File(targetRootFolder, SUPPORT_FILES_VERSION_MARKER);
    }

    private boolean isSupportFilesMarkerCurrent() {
        File markerFile = getSupportFilesMarkerFile(getTargetRootFolder());
        if (!markerFile.exists()) {
            return false;
        }

        try (InputStream in = new FileInputStream(markerFile)) {
            byte[] buffer = new byte[(int) markerFile.length()];
            int read = in.read(buffer);
            if (read <= 0) {
                return false;
            }
            String markerVersion = new String(buffer, 0, read).trim();
            return markerVersion.equals(SUPPORT_FILES_VERSION);
        } catch (IOException e) {
            Log.w("setupFiles", "Unable to read support files marker", e);
            return false;
        }
    }

    private void writeSupportFilesMarker(File targetRootFolder) throws IOException {
        File markerFile = getSupportFilesMarkerFile(targetRootFolder);
        try (OutputStream out = new FileOutputStream(markerFile)) {
            out.write(SUPPORT_FILES_VERSION.getBytes());
        }
    }

    private void deleteIfExists(File file) {
        if (file.exists()) {
            if (file.delete()) {
                Log.i("deleteAssets", "Deleted file: " + file.getAbsolutePath());
            } else {
                Log.w("deleteAssets", "Failed to delete file: " + file.getAbsolutePath());
            }
        } else {
            Log.i("deleteAssets", "File not found (skipped): " + file.getAbsolutePath());
        }
    }

    private void deleteRecursiveIfExists(File dir) throws IOException {
        if (dir.exists()) {
            deleteRecursive(dir);
            Log.i("deleteAssets", "Deleted directory: " + dir.getAbsolutePath());
        } else {
            Log.i("deleteAssets", "Directory not found (skipped): " + dir.getAbsolutePath());
        }
    }

    private void deleteRecursive(File fileOrDirectory) throws IOException {
        if (fileOrDirectory.isDirectory()) {
            File[] children = fileOrDirectory.listFiles();
            if (children == null) {
                throw new IOException("Unable to list bundled asset directory: " + fileOrDirectory);
            }
            for (File child : children) {
                deleteRecursive(child);
            }
        }
        deleteRequiredFile(fileOrDirectory);
    }

    private void deleteRequiredFile(File file) throws IOException {
        if (file.exists() && !file.delete()) {
            throw new IOException("Unable to refresh bundled support file: " + file);
        }
    }

    private File getTargetRootFolder() {
        String configuredPath = preferences.getString(PREF_DATA_ROOT_PATH, null);
        if (configuredPath == null || configuredPath.isEmpty()) {
            return getDefaultDataRootFolder();
        }

        return new File(configuredPath);
    }

    private File getDefaultDataRootFolder() {
        return new File(Environment.getExternalStorageDirectory(), DATA_FOLDER_NAME);
    }

    private void updateCurrentDataRootPath() {
        currentDataRootPath = getTargetRootFolder().getAbsolutePath();
        Log.i("setupFiles", "Current data root: " + currentDataRootPath);
    }

    // THAI: backup of the touch layout + settings. The prefs live in the app's private storage, which a reinstall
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
            preferences.edit().putString(PREF_DATA_ROOT_PATH, getDefaultDataRootFolder().getAbsolutePath()).apply();
        }
        beginSetupIfStorageReady();
    }

    private static class DataRootOption {
        final String label;
        final File folder;

        DataRootOption(String label, File folder) {
            this.label = label;
            this.folder = folder;
        }
    }

    private List<DataRootOption> getDataRootOptions() {
        Map<String, DataRootOption> options = new LinkedHashMap<>();
        File defaultFolder = getDefaultDataRootFolder();
        options.put(defaultFolder.getAbsolutePath(),
                new DataRootOption("Internal storage: " + defaultFolder.getAbsolutePath(), defaultFolder));

        File[] externalDirs = getExternalFilesDirs(null);
        if (externalDirs != null) {
            for (File externalDir : externalDirs) {
                if (externalDir == null || !Environment.isExternalStorageRemovable(externalDir)) {
                    continue;
                }

                File volumeRoot = getVolumeRootFromExternalFilesDir(externalDir);
                if (volumeRoot == null) {
                    continue;
                }

                File sdFolder = new File(volumeRoot, DATA_FOLDER_NAME);
                options.put(sdFolder.getAbsolutePath(),
                        new DataRootOption("SD card: " + sdFolder.getAbsolutePath(), sdFolder));
            }
        }

        return new ArrayList<>(options.values());
    }

    private File getVolumeRootFromExternalFilesDir(File externalDir) {
        String path = externalDir.getAbsolutePath();
        String suffix = "/Android/data/" + getPackageName() + "/files";
        int suffixIndex = path.indexOf(suffix);
        if (suffixIndex > 0) {
            return new File(path.substring(0, suffixIndex));
        }

        File parent = externalDir;
        for (int i = 0; i < 4 && parent != null; i++) {
            parent = parent.getParentFile();
        }
        return parent;
    }

    private void showDataRootChooser(boolean restartRequired) {
        List<DataRootOption> options = getDataRootOptions();

        if (options.size() < 2) {
            runOnUiThread(() -> new AlertDialog.Builder(this)
                    .setTitle("Change Data Folder")
                    .setMessage("No alternate writable data folder was found. Insert or mount an SD card and try again.")
                    .setPositiveButton("OK", null)
                    .setCancelable(true)
                    .show());
            return;
        }

        runOnUiThread(() -> {
            LinearLayout layout = new LinearLayout(this);
            layout.setOrientation(LinearLayout.VERTICAL);
            int padding = (int) (20 * getResources().getDisplayMetrics().density);
            layout.setPadding(padding, padding, padding, padding);

            TextView message = new TextView(this);
            message.setText("Choose where Ship of Harkinian stores saves, mods, settings, and support files.");
            message.setTextColor(Color.BLACK);
            layout.addView(message);

            AlertDialog dialog = new AlertDialog.Builder(this)
                    .setTitle("Change Data Folder")
                    .setView(layout)
                    .setNegativeButton("Cancel", null)
                    .setCancelable(true)
                    .create();

            for (DataRootOption option : options) {
                Button optionButton = new Button(this);
                optionButton.setAllCaps(false);
                optionButton.setText(option.label);
                optionButton.setTextColor(Color.BLACK);
                optionButton.setOnClickListener((view) -> {
                    dialog.dismiss();
                    Executors.newSingleThreadExecutor()
                            .execute(() -> applyDataRootSelection(option.folder, restartRequired));
                });
                layout.addView(optionButton);
            }

            dialog.show();
        });
    }

    private void applyDataRootSelection(File targetRootFolder, boolean restartRequired) {
        File previousRoot = getTargetRootFolder();
        Log.i("setupFiles", "Changing data root from " + previousRoot.getAbsolutePath() +
                " to " + targetRootFolder.getAbsolutePath());
        preferences.edit().putString(PREF_DATA_ROOT_PATH, targetRootFolder.getAbsolutePath()).apply();
        updateCurrentDataRootPath();

        if (!ensureTargetRootFolderReady(targetRootFolder)) {
            preferences.edit().putString(PREF_DATA_ROOT_PATH, previousRoot.getAbsolutePath()).apply();
            updateCurrentDataRootPath();
            showSetupFailure("The selected data folder is not writable.");
            return;
        }

        boolean willMigrateData = shouldMigrateExistingRoot(previousRoot, targetRootFolder) ||
                shouldMigrateExistingRoot(getDefaultDataRootFolder(), targetRootFolder);
        if (willMigrateData) {
            showDataRootMigrationDialog();
        }
        migrateExistingRootIfNeeded(previousRoot, targetRootFolder);
        migrateExistingRootIfNeeded(getDefaultDataRootFolder(), targetRootFolder);
        if (willMigrateData) {
            dismissDataRootMigrationDialog();
        }

        if (restartRequired) {
            runOnUiThread(() -> new AlertDialog.Builder(this)
                    .setTitle("Restart Required")
                    .setMessage("Ship of Harkinian will use the new data folder after restarting. Existing data was copied when needed; the old folder was left in place.")
                    .setCancelable(false)
                    .setPositiveButton("Close App", (dialog, which) -> finish())
                    .show());
            return;
        }

        beginSetupIfStorageReady();
    }

    private void showDataRootMigrationDialog() {
        runOnUiThread(() -> {
            if (dataRootMigrationDialog != null && dataRootMigrationDialog.isShowing()) {
                return;
            }

            LinearLayout layout = new LinearLayout(this);
            layout.setOrientation(LinearLayout.VERTICAL);
            int padding = (int) (20 * getResources().getDisplayMetrics().density);
            layout.setPadding(padding, padding, padding, padding);

            ProgressBar progressBar = new ProgressBar(this);
            progressBar.setIndeterminate(true);
            layout.addView(progressBar);

            TextView message = new TextView(this);
            message.setText("Copying saves, mods, settings, and support files. This may take a few minutes.");
            message.setTextColor(Color.BLACK);
            layout.addView(message);

            dataRootMigrationDialog = new AlertDialog.Builder(this)
                    .setTitle("Moving Data Folder")
                    .setView(layout)
                    .setCancelable(false)
                    .create();
            dataRootMigrationDialog.show();
        });
    }

    private void dismissDataRootMigrationDialog() {
        runOnUiThread(() -> {
            if (dataRootMigrationDialog != null && dataRootMigrationDialog.isShowing()) {
                dataRootMigrationDialog.dismiss();
            }
            dataRootMigrationDialog = null;
        });
    }

    private void showSetupProgressDialog(String title, String text) {
        runOnUiThread(() -> {
            if (setupProgressDialog != null && setupProgressDialog.isShowing()) {
                return;
            }

            LinearLayout layout = new LinearLayout(this);
            layout.setOrientation(LinearLayout.VERTICAL);
            int padding = (int) (20 * getResources().getDisplayMetrics().density);
            layout.setPadding(padding, padding, padding, padding);

            ProgressBar progressBar = new ProgressBar(this);
            progressBar.setIndeterminate(true);
            layout.addView(progressBar);

            TextView message = new TextView(this);
            message.setText(text);
            message.setTextColor(Color.BLACK);
            layout.addView(message);

            setupProgressDialog = new AlertDialog.Builder(this)
                    .setTitle(title)
                    .setView(layout)
                    .setCancelable(false)
                    .create();
            setupProgressDialog.show();
        });
    }

    private void dismissSetupProgressDialog() {
        runOnUiThread(() -> {
            if (setupProgressDialog != null && setupProgressDialog.isShowing()) {
                setupProgressDialog.dismiss();
            }
            setupProgressDialog = null;
        });
    }

    private void migrateExistingRootIfNeeded(File sourceRoot, File targetRoot) {
        if (!shouldMigrateExistingRoot(sourceRoot, targetRoot)) {
            return;
        }

        try {
            Log.i("setupFiles", "Copying existing data from " + sourceRoot.getAbsolutePath() +
                    " to " + targetRoot.getAbsolutePath());
            AssetCopyUtil.copyDirectoryContentsNoOverwrite(sourceRoot, targetRoot);
            Log.i("setupFiles", "Copied existing data from: " + sourceRoot.getAbsolutePath());
        } catch (IOException e) {
            Log.e("setupFiles", "Failed to copy existing data from: " + sourceRoot.getAbsolutePath(), e);
            runOnUiThread(() -> Toast.makeText(this, "Could not copy existing data", Toast.LENGTH_LONG).show());
        }
    }

    private boolean shouldMigrateExistingRoot(File sourceRoot, File targetRoot) {
        return sourceRoot != null && targetRoot != null &&
                !sourceRoot.getAbsolutePath().equals(targetRoot.getAbsolutePath()) &&
                sourceRoot.isDirectory() && isDirectoryEmpty(targetRoot);
    }

    private boolean isDirectoryEmpty(File directory) {
        File[] files = directory.listFiles();
        return files == null || files.length == 0;
    }



    // Check if storage permission is granted
    private boolean hasStoragePermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // Android 11 and above
            return Environment.isExternalStorageManager();
        } else {
            // Android 10 and below
            return ContextCompat.checkSelfPermission(this, Manifest.permission.READ_EXTERNAL_STORAGE)
                    == PackageManager.PERMISSION_GRANTED &&
                    ContextCompat.checkSelfPermission(this, Manifest.permission.WRITE_EXTERNAL_STORAGE)
                            == PackageManager.PERMISSION_GRANTED;
        }
    }

    private static final int STORAGE_PERMISSION_REQUEST_CODE = 2296;
    private static final int FILE_PICKER_REQUEST_CODE = 0;

    private void requestStoragePermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // Android 11+ → MANAGE_EXTERNAL_STORAGE
            if (!Environment.isExternalStorageManager()) {
                Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                intent.setData(Uri.parse("package:" + getPackageName()));
                startActivityForResult(intent, STORAGE_PERMISSION_REQUEST_CODE);
            } else {
                beginSetupOrChooseDataRoot();
            }
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            // Android 6–10 → request READ/WRITE at runtime
            ActivityCompat.requestPermissions(this,
                    new String[]{
                            Manifest.permission.READ_EXTERNAL_STORAGE,
                            Manifest.permission.WRITE_EXTERNAL_STORAGE
                    },
                    STORAGE_PERMISSION_REQUEST_CODE);
        } else {
            // Below Android 6 → permissions granted at install time
            beginSetupOrChooseDataRoot();
        }
    }

    private void beginSetupIfStorageReady() {
        updateCurrentDataRootPath();
        File targetRootFolder = getTargetRootFolder();
        Log.i("setupFiles", "Beginning setup for data root: " + targetRootFolder.getAbsolutePath());
        if (!ensureTargetRootFolderReady(targetRootFolder)) {
            showStorageAccessFailure();
            return;
        }

        doVersionCheck();
        checkAndSetupFiles();
    }

    private boolean ensureTargetRootFolderReady(File targetRootFolder) {
        if (!isExternalStorageWritable() || !hasStoragePermission()) {
            return false;
        }

        if (!targetRootFolder.exists() && !targetRootFolder.mkdirs()) {
            Log.e("setupFiles", "Failed to create root folder: " + targetRootFolder.getAbsolutePath());
            return false;
        }

        if (!targetRootFolder.isDirectory() || !targetRootFolder.canWrite()) {
            Log.e("setupFiles", "Root folder is not writable: " + targetRootFolder.getAbsolutePath());
            return false;
        }

        File probeFile = new File(targetRootFolder, ".write_test");
        try (OutputStream out = new FileOutputStream(probeFile)) {
            out.write(0);
        } catch (IOException e) {
            Log.e("setupFiles", "Write probe failed for: " + targetRootFolder.getAbsolutePath(), e);
            return false;
        }

        if (probeFile.exists() && !probeFile.delete()) {
            Log.w("setupFiles", "Failed to delete write probe: " + probeFile.getAbsolutePath());
        }

        return true;
    }

    public void checkAndSetupFiles() {
        File targetRootFolder = getTargetRootFolder();
        setupDiagnostics = new SetupDiagnostics(targetRootFolder, getFilesDir());
        setupDiagnostics.add("App: " + BuildConfig.VERSION_NAME + " (" + BuildConfig.VERSION_CODE + ")");
        setupDiagnostics.add("Android: " + Build.VERSION.RELEASE + " / API " + Build.VERSION.SDK_INT);
        setupDiagnostics.add("Device: " + Build.MANUFACTURER + " " + Build.MODEL);
        setupDiagnostics.add("Storage: " + (targetRootFolder.getAbsolutePath().startsWith(
                Environment.getExternalStorageDirectory().getAbsolutePath()) ? "internal/shared" : "other volume"));
        setupDiagnostics.add("Available bytes: " + targetRootFolder.getUsableSpace());
        File assetsFolder = new File(targetRootFolder, "assets");
        File sohOtrFile = new File(targetRootFolder, "soh.o2r");

        boolean isMissingAssets = !assetsFolder.exists() || assetsFolder.listFiles() == null || assetsFolder.listFiles().length == 0;
        boolean isMissingSohOtr = !sohOtrFile.isFile() || sohOtrFile.length() == 0;

        if ((BuildConfig.DEBUG && getIntent().getBooleanExtra("soh_setup_failure", false)) ||
                !targetRootFolder.exists() || isMissingAssets || isMissingSohOtr || !isSupportFilesMarkerCurrent()
                || !ExtractorAssetState.isCurrent(targetRootFolder, getBundledExtractorVersion())) {
            showSetupProgressDialog("Preparing Data Folder",
                    "Copying required support files. Please keep Ship of Harkinian open; SD cards may take a few minutes.");
            Executors.newSingleThreadExecutor().execute(() -> setupFilesInBackground(targetRootFolder));
        } else {
            activitySetupGate.succeed();
        }
    }

    private String getBundledExtractorVersion() {
        try (InputStream input = getAssets().open("extractor.version")) {
            byte[] bytes = new byte[128];
            int count = input.read(bytes);
            String revision = count > 0 ? new String(bytes, 0, count, java.nio.charset.StandardCharsets.UTF_8).trim() : "";
            return revision.matches("[0-9a-f]{64}") ? revision : null;
        } catch (IOException e) {
            Log.e("setupFiles", "Missing bundled extractor revision", e);
            return null;
        }
    }

    private void setupFilesInBackground(File targetRootFolder) {
        try {
            setupDiagnostics.step("Check data-folder access");
            if (!ensureTargetRootFolderReady(targetRootFolder))
                throw new IOException("The SOH folder is not writable. Check file access and storage availability.");

            if (BuildConfig.DEBUG && getIntent().getBooleanExtra("soh_setup_failure", false)) {
                setupDiagnostics.step("Copy extractor support files");
                throw new IOException("Diagnostic test: cannot write " +
                        new File(targetRootFolder, "assets/diagnostic-test.yaml"));
            }

            setupDiagnostics.step("Read bundled extractor revision");
            String extractorVersion = getBundledExtractorVersion();
            if (extractorVersion == null)
                throw new IOException("The APK is missing a valid extractor.version file.");
            boolean copyExtractor = ExtractorAssetState.needsCopy(targetRootFolder, extractorVersion);
            setupDiagnostics.add("Extractor copy needed: " + copyExtractor);

            if (!isSupportFilesMarkerCurrent()) {
                setupDiagnostics.step("Refresh bundled support archive");
                refreshBundledSupportFiles();
            }

            setupDiagnostics.step("Check legacy data");
            migrateLegacyAppDataIfNeeded(targetRootFolder);
            setupDiagnostics.step("Create mods folder");
            File targetModsDir = new File(targetRootFolder, "mods");
            if (!targetModsDir.isDirectory() && !targetModsDir.mkdirs())
                throw new IOException("Cannot create " + targetModsDir);

            File targetAssetsDir = new File(targetRootFolder, "assets");
            if (copyExtractor) {
                setupDiagnostics.step("Invalidate extractor completion markers");
                deleteRequiredFile(getSupportFilesMarkerFile(targetRootFolder));
                deleteRequiredFile(new File(targetRootFolder, ExtractorAssetState.MARKER));
                setupDiagnostics.step("Remove outdated extractor support files");
                deleteRecursiveIfExists(targetAssetsDir);
                setupDiagnostics.step("Create extractor support folder");
                if (!targetAssetsDir.mkdirs() && !targetAssetsDir.isDirectory())
                    throw new IOException("Cannot create " + targetAssetsDir);
                setupDiagnostics.step("Copy extractor support files");
                AssetCopyUtil.copyAssetsToExternal(this, "assets", targetAssetsDir.getAbsolutePath());
            }
            setupDiagnostics.step("Write extractor completion marker");
            ExtractorAssetState.markComplete(targetRootFolder, extractorVersion);

            File supportArchive = new File(targetRootFolder, "soh.o2r");
            if (!isSupportFilesMarkerCurrent() || !supportArchive.isFile() || supportArchive.length() == 0) {
                setupDiagnostics.step("Copy bundled soh.o2r");
                try (InputStream in = getAssets().open("soh.o2r");
                     OutputStream out = new FileOutputStream(supportArchive)) {
                    byte[] buffer = new byte[COPY_BUFFER_SIZE];
                    int read;
                    while ((read = in.read(buffer)) != -1) out.write(buffer, 0, read);
                }
            }
            setupDiagnostics.step("Write support completion marker");
            writeSupportFilesMarker(targetRootFolder);
            setupDiagnostics.add("Result: success");
            saveSetupDiagnostics();
            dismissSetupProgressDialog();
            activitySetupGate.succeed();
        } catch (IOException | SecurityException e) {
            setupDiagnostics.add("Available bytes at failure: " + targetRootFolder.getUsableSpace());
            showSetupFailure(setupDiagnostics.failure(e));
        }
    }

    private void migrateLegacyAppDataIfNeeded(File targetRootFolder) {
        if (preferences.getBoolean(PREF_LEGACY_DATA_MIGRATION_COMPLETE, false)) {
            return;
        }

        File sourceOldRoot = getExternalFilesDir(null);
        File sourceSavesDir = sourceOldRoot == null ? null : new File(sourceOldRoot, "Save");
        if (sourceOldRoot == null || sourceSavesDir == null || !sourceSavesDir.isDirectory()) {
            preferences.edit().putBoolean(PREF_LEGACY_DATA_MIGRATION_COMPLETE, true).apply();
            return;
        }

        Log.i("setupFiles", "Migrating old data without overwriting current files: " + sourceOldRoot.getAbsolutePath());

        File[] sourceFiles = sourceOldRoot.listFiles();
        if (sourceFiles != null) {
            for (File file : sourceFiles) {
                String name = file.getName();
                if (name.equals("assets") || name.equals("soh.otr") || name.equals("oot-mq.otr") ||
                        name.equals("oot.otr") || name.equals("soh.o2r") || name.equals("oot-mq.o2r") ||
                        name.equals("oot.o2r")) {
                    continue;
                }

                File dest = new File(targetRootFolder, name);
                try {
                    if (file.isDirectory()) {
                        AssetCopyUtil.copyDirectoryNoOverwrite(file, dest);
                    } else {
                        AssetCopyUtil.copyFileNoOverwrite(file, dest);
                    }
                    Log.i("setupFiles", "Migrated missing legacy data: " + name);
                } catch (IOException e) {
                    Log.e("setupFiles", "Failed to migrate legacy data: " + name, e);
                }
            }
        }

        preferences.edit().putBoolean(PREF_LEGACY_DATA_MIGRATION_COMPLETE, true).apply();
        runOnUiThread(() -> Toast.makeText(this, "Existing save data checked", Toast.LENGTH_SHORT).show());
    }

    private void saveSetupDiagnostics() {
        if (setupDiagnostics == null) return;
        try {
            setupDiagnostics.write(new File(getFilesDir(), "setup-diagnostics.log"));
        } catch (IOException | SecurityException e) {
            Log.w("setupFiles", "Could not save private setup report", e);
        }
        try {
            setupDiagnostics.write(new File(getTargetRootFolder(), "setup-diagnostics.log"));
        } catch (IOException | SecurityException e) {
            Log.w("setupFiles", "Could not save report in SOH folder");
        }
    }

    private void showSetupFailure(String message) {
        boolean beforeStartup = !activitySetupGate.isReady();
        activitySetupGate.fail();
        dismissSetupProgressDialog();
        if (setupDiagnostics == null) {
            setupDiagnostics = new SetupDiagnostics(getTargetRootFolder(), getFilesDir());
            setupDiagnostics.add(message);
        }
        saveSetupDiagnostics();
        runOnUiThread(() -> {
            AlertDialog dialog = new AlertDialog.Builder(this)
                    .setTitle("Setup Failed")
                    .setMessage(message + (beforeStartup ? "\n\nROM extraction has not started. " : "\n\n") +
                            "Your saves and mods have not been removed. " +
                            "Use Share details or Copy details to send the setup report.")
                    .setCancelable(false)
                    .setPositiveButton("Close", (d, which) -> {
                        activitySetupGate.close();
                        finish();
                    })
                    .setNegativeButton("Share details", null)
                    .setNeutralButton("Copy details", null)
                    .create();
            dialog.setOnShowListener(d -> {
                dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(v -> {
                    Intent share = new Intent(Intent.ACTION_SEND);
                    share.setType("text/plain");
                    share.putExtra(Intent.EXTRA_SUBJECT, "SOH setup diagnostic");
                    share.putExtra(Intent.EXTRA_TEXT, setupDiagnostics.text());
                    try {
                        startActivity(Intent.createChooser(share, "Share setup report"));
                    } catch (android.content.ActivityNotFoundException e) {
                        Toast.makeText(this, "No sharing app available. Use Copy details.", Toast.LENGTH_LONG).show();
                    }
                });
                dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v -> {
                    android.content.ClipboardManager clipboard =
                            (android.content.ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                    clipboard.setPrimaryClip(android.content.ClipData.newPlainText(
                            "SOH setup diagnostic", setupDiagnostics.text()));
                    Toast.makeText(this, "Setup details copied", Toast.LENGTH_SHORT).show();
                });
            });
            dialog.show();
        });
    }

    private native void nativeHandleSelectedFile(String filePath);
    private native void nativeDialogResult(int result);

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);

        if (requestCode == FILE_PICKER_REQUEST_CODE && resultCode == RESULT_OK && data != null) {
            // Handle file selection
            Uri selectedFileUri = data.getData();
            String fileName = "OOT.z64";

            File destinationDirectory = getTargetRootFolder();
            File destinationFile = new File(destinationDirectory, fileName);

            if (selectedFileUri != null && ensureTargetRootFolderReady(destinationDirectory)) {
                destinationFile.delete();
                try (InputStream in = getContentResolver().openInputStream(selectedFileUri);
                     OutputStream out = new FileOutputStream(destinationFile)) {
                    byte[] buffer = new byte[COPY_BUFFER_SIZE];
                    int bytesRead;
                    while ((bytesRead = in.read(buffer)) != -1) {
                        out.write(buffer, 0, bytesRead);
                    }
                } catch (IOException e) {
                    e.printStackTrace();
                    nativeHandleSelectedFile(null);
                    showSetupFailure("The selected file could not be copied into the SOH folder.");
                    return;
                }
            } else {
                showStorageAccessFailure();
                return;
            }

            if (destinationFile.exists() && destinationFile.length() > 0) {
                nativeHandleSelectedFile(destinationFile.getPath());
            } else {
                runOnUiThread(() -> Toast.makeText(this, "Failed to copy ROM file", Toast.LENGTH_LONG).show());
                nativeHandleSelectedFile(null);
            }

        } else if (requestCode == FILE_PICKER_REQUEST_CODE) {
            nativeHandleSelectedFile(null);
        } else if (requestCode == STORAGE_PERMISSION_REQUEST_CODE) {
            // Handle MANAGE_EXTERNAL_STORAGE result
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                if (Environment.isExternalStorageManager()) {
                    beginSetupOrChooseDataRoot();
                } else {
                    showStorageAccessFailure();
                }
            }
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);

        if (requestCode == STORAGE_PERMISSION_REQUEST_CODE) {
            if (hasStoragePermission()) {
                beginSetupOrChooseDataRoot();
            } else {
                showStorageAccessFailure();
            }
        }
    }

    public void showAlertDialog(String title, String message, String btn1, String btn2) {
        runOnUiThread(() -> {
            AlertDialog.Builder builder = new AlertDialog.Builder(this)
                    .setTitle(title)
                    .setMessage(message)
                    .setCancelable(false)
                    .setPositiveButton(btn1, (dialog, which) -> nativeDialogResult(0));
            if (btn2 != null && !btn2.isEmpty()) {
                builder.setNegativeButton(btn2, (dialog, which) -> nativeDialogResult(1));
            }
            AlertDialog dialog = builder.create();
            // FLAG_NOT_FOCUSABLE prevents stealing SDL window focus so onWindowFocusChanged
            // is never called — SDL never fires FOCUS_LOST, ImGui keeps gamepad state intact,
            // SELECT/BACK menu toggle continues to work after dialog dismissal.
            dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
            dialog.show();
        });
    }

    public void openFilePicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.setType("*/*");
        runOnUiThread(() -> startActivityForResult(intent, 0));
    }

    public void changeDataFolderFromNative() {
        showDataRootChooser(true);
    }

    public String getAndroidVersionFromNative() {
        String release = Build.VERSION.RELEASE;
        if (release == null || release.isEmpty()) {
            return "Android API " + Build.VERSION.SDK_INT;
        }

        return "Android " + release + " (API " + Build.VERSION.SDK_INT + ")";
    }

    // Check if external storage is available and writable
    private boolean isExternalStorageWritable() {
        String state = Environment.getExternalStorageState();
        return Environment.MEDIA_MOUNTED.equals(state);
    }

    private void showStorageAccessFailure() {
        runOnUiThread(() -> new AlertDialog.Builder(this)
                .setTitle("Storage Permission Required")
                .setMessage("The app needs file access to create and update the SOH folder. Please grant storage access and try again.")
                .setCancelable(false)
                .setPositiveButton("Open Settings", (dialog, which) -> requestStoragePermission())
                .setNegativeButton("Close", (dialog, which) -> finish())
                .show());
    }

    public native void attachController();
    public native void detachController();
    // Native method for setting button state
    public native void setButton(int button, boolean value);
    public native void setCameraState(int axis, float value);
    public native void setCameraTouchActive(boolean active);
    private native void setItemButtonPulse();
    private native void setItemButtonHeld(boolean held);

    // Native method for setting joystick axis value
    public native void setAxis(int axis, short value);

    // Signals C++ that the gamepad BACK/SELECT button was pressed, bypassing SDL.
    public native void nativeGamepadBackPressed();
    // Injects a directional menu nav key: dir 0=up 1=down 2=left 3=right.
    public native void nativeMenuNavKey(int dir, boolean pressed);
    // Touch "Jump" button -> Manual Jump (see ManualJump.cpp). Works without any key binding.
    public native void nativeTouchJump(boolean down);
    // Roll / sprint (see TouchActions.cpp)
    public native void nativeTouchRoll();
    public native boolean nativeIsSeparateRoll();
    public native void nativeTouchSprint(boolean down);
    public native int nativeGetStamina();
    // Tap an item icon to select it; A then uses it (see TouchActions.cpp). slot -1 = none.
    public native void nativeSetSelectedItem(int slot);
    public native boolean nativeIsItemSelectEnabled();
    // Separate "Use Item" button (see TouchActions.cpp): uses the selected item, A stays A.
    public native boolean nativeIsUseItemButtonEnabled();
    // Shooting gallery: -1 = not playing it, 0 = B aims, 1 = A aims (see TouchActions.cpp).
    public native int nativeGetGalleryAimButton();
    public native boolean nativeIsUseItemToggleMode();
    public native boolean nativeToggleUseItemMode();
    public native boolean nativeGetUseItemToggleOn();
    public native void nativeSetUseItemHeld(boolean held);
    public native void nativeSetItemBoxUseHeld(boolean held);
    public native boolean nativeIsSingleItemMode();
    public native int nativeGetSingleItemSlot();
    public native int nativeCycleItem(int dir);
    // Item box (see TouchActions.cpp): tap the sides of the item to switch, tap the middle to open the list page.
    public native boolean nativeIsItemBoxMode();
    public native boolean nativeOpenItemPage();
    // -2: nothing new, -1: the item was deselected, 0-6: the slot that was picked on the list page
    public native int nativeConsumeItemPageChoice();
    // Item box: where the box is on screen (centre x from the screen centre, centre y from the top, side length; all
    // in screen heights). The game draws the item inside it, sized to it.
    public native void nativeSetItemBoxRect(float hx, float hy, float hs);
    public native boolean nativeIsDpadEquipsEnabled();
    public native boolean nativeIsOcarinaDpadMode();
    public native void nativeTouchCUp(boolean down);
    // Double-tap on the right side: turn the camera behind the player (see TouchActions.cpp)
    public native void nativeRecenterCamera();
    // Finger-drag camera: how far the finger moved since the last event (see TouchActions.cpp).
    public native void nativeAddCameraDelta(float dx, float dy);
    public native boolean nativeIsGamePaused();
    // Tap the minimap to open the full map (see TouchActions.cpp): {active, left, top, width, height} as screen fractions.
    public native float[] nativeGetMinimapRect();
    public native void nativeMinimapTap();
    // Quick tap on the game screen: lock on to the target under the finger (see TouchActions.cpp).
    public native void nativeTouchLockOn(float nx, float ny, float aspect);
    public native int nativeConsumeLockResult();
    public native void nativeTouchSwitchTarget(float dx, float dy, float aspect);
    public native boolean nativeIsTapLockOnEnabled();
    public native boolean nativeIsMenuTouchMode();
    public native boolean nativeIsPauseTapMode();
    public native void nativeTouchMenuTap(float nx, float ny, float aspect);
    public native float[] nativeGetItemSpots();
    public native boolean nativeIsItemFollowHud();
    public native float[] nativeGetNaviPromptSpot();
    private Button buttonNaviPrompt;
    private boolean itemSlotsWereFollowing = false;

    public void SetFirstPersonAimingActive(boolean active) {
        if (active && !mIsAiming) {
            aimFromNavi = (System.currentTimeMillis() - naviPressTime) < 1500;
        } else if (!active) {
            aimFromNavi = false;
            setItemButtonHeld(false);
        }
        mIsAiming = active;
    }

    // SDL keeps the process alive after the game quits (Apply & Close in the mod menu, the Quit button). The native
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

    @Override
    protected void onPause() {
        if (controllerMotion != null) controllerMotion.pause();
        if (integratedTouchView != null) integratedTouchView.suspend();
        super.onPause();
        setItemButtonHeld(false);
        mIsAiming = false;
        flushPrefsBackup();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (controllerMotion == null) controllerMotion = new ControllerMotion(this);
        controllerMotion.resume();
        if (integratedTouchView != null) integratedTouchView.resume();
    }

    @Override
    public void onBackPressed() {
        if (integratedTouchView == null || !integratedTouchView.cancelEditing()) super.onBackPressed();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
            int keyCode = event.getKeyCode();
            // SDL loses controller tracking after activity transitions; catch BACK at the activity level.
            boolean isGamepad = (event.getSource() & android.view.InputDevice.SOURCE_GAMEPAD) != 0
                             || (event.getSource() & android.view.InputDevice.SOURCE_JOYSTICK) != 0;
            if (keyCode == KeyEvent.KEYCODE_BUTTON_SELECT ||
                    (keyCode == KeyEvent.KEYCODE_BACK && isGamepad)) {
                nativeGamepadBackPressed();
            }
        }
        return super.dispatchKeyEvent(event);
    }

    private Button button1, button2, button3, button4;
    private Button buttonA, buttonB, buttonX, buttonY;
    private Button buttonDpadUp, buttonDpadDown, buttonDpadLeft, buttonDpadRight;
    private Button buttonLB, buttonRB, buttonZL, buttonZR, buttonStart, buttonBack;
    private Button buttonJump, buttonRoll, buttonRun, buttonNavi, buttonZHold;
    private Button buttonUseItem;
    // "Z Hold" toggle: while on, Z (the ZL trigger) stays pressed until it is tapped again.
    private boolean zHoldOn = false;
    // Same for the ZR trigger (shield): hold it briefly, drag, and it stays pressed until pressed again.
    private boolean zrHoldOn = false;
    private static final long TRIGGER_LOCK_HOLD_MS = 200;
    private static final float TRIGGER_LOCK_DRAG_DP = 24f;
    // Double-tap detection on the right side of the screen
    private long tapDownTime = 0;
    private boolean tapMoved = false;
    private long lastTapTime = 0;
    private float lastTapX, lastTapY;
    // Tap targets over the HUD's item icons: 0-2 = C-left/down/right, 3-6 = D-pad up/down/left/right, 7 = B (sword).
    private final Button[] itemSlots = new Button[8];
    // Transparent tap area over the minimap; it follows wherever the game draws the minimap.
    private Button buttonMinimapTap;
    private int selectedItemSlot = -1;
    private volatile boolean itemSelectActive = false;
    private final Handler staminaHandler = new Handler(Looper.getMainLooper());
    private Button buttonToggle;
    private FrameLayout leftJoystick;
    private ImageView leftJoystickKnob;
    private View overlayView;
    private ViewGroup buttonGroup;
    private int leftStickPointerId = MotionEvent.INVALID_POINTER_ID;
    private int rightStickPointerId = MotionEvent.INVALID_POINTER_ID;
    private float leftStickStartX;
    private float leftStickStartY;
    private float rightStickStartX;
    private float rightLastX;
    private float rightLastY;
    // Camera units per dp of finger drag (about 0.3 degrees per dp). Raise for a faster turn.
    private static final float CAMERA_DRAG_GAIN = 10.9f;
    private float rightStickStartY;
    private boolean touchControlsMenuVisible = false;
    native void setRegularHudVisible(boolean visible);
    private IntegratedTouchView integratedTouchView;
    private boolean integratedLookHeld;
    native int integratedTouchState();
    native int[] integratedTouchBindings(int mode);
    native void integratedTouchButton(int mask, boolean down);
    native void integratedTouchStick(int x, int y);
    native void integratedTouchReset();
    native void integratedTouchLayout(float[] anchors, boolean active, boolean naviUtilityIcon);

    public void setIntegratedTouchFromNative(int mode, float scale, float opacity, boolean transparentSticks, boolean floatingRight) {
        preferences.edit().putInt("integratedTouchMode", Math.max(0, Math.min(3, mode)))
                .putFloat("integratedTouchScale", scale).putFloat("integratedTouchOpacity", opacity)
                .putBoolean("touchTransparentSticks", transparentSticks)
                .putBoolean("touchRightStickFloating", floatingRight).apply();
        runOnUiThread(this::applyTouchControlsVisibility);
    }
    public void editIntegratedTouchFromNative() {
        runOnUiThread(() -> {
            if (preferences.getInt("integratedTouchMode", 0) == 0 ||
                    preferences.getBoolean(PREF_TOUCH_CONTROLS_DISABLED, false)) {
                Toast.makeText(this, "Select an integrated touch preset and enable touch controls first.", Toast.LENGTH_LONG).show();
            } else if (integratedTouchView != null) integratedTouchView.startEditing();
        });
    }
    void integratedMenuButton(int mask, boolean down) {
        int direction = mask == 0x800 ? 0 : mask == 0x400 ? 1 : mask == 0x200 ? 2 :
                mask == 0x100 ? 3 : mask == 0x8000 ? 4 : mask == 0x4000 ? 5 : -1;
        if (direction >= 0) nativeMenuNavKey(direction, down);
    }
    native boolean integratedRightStick(int x, int y);
    void integratedLook(float x, float y, boolean active) {
        if (integratedRightStick(active ? Math.round(x*85) : 0, active ? Math.round(-y*85) : 0)) {
            resetRightTouch(); integratedLookHeld = false; return;
        }
        if (!active) { integratedLookHeld = false; resetRightTouch(); return; }
        if (mIsAiming) {
            if (!integratedLookHeld) { setItemButtonPulse(); setItemButtonHeld(true); }
            setAxis(ControllerButtons.AXIS_RX, (short) 0);
            setAxis(ControllerButtons.AXIS_RY, (short) 0);
            setCameraTouchActive(true);
            setCameraState(0, x * 170); setCameraState(1, y * 170);
        } else {
            setCameraTouchActive(false); setCameraState(0, 0); setCameraState(1, 0);
            setAxis(ControllerButtons.AXIS_RX, (short)(x * Short.MAX_VALUE));
            setAxis(ControllerButtons.AXIS_RY, (short)(y * Short.MAX_VALUE));
        }
        integratedLookHeld = true;
    }

    // ---- Movable touch-button layout ----
    private static final String PREF_STICK_X = "touchStickFixedX";
    private static final String PREF_STICK_Y = "touchStickFixedY";
    private boolean touchEditMode = false;
    private float leftStickDefaultX = Float.NaN;
    private float leftStickDefaultY = Float.NaN;
    private float leftStickFixedX = Float.NaN;
    private float leftStickFixedY = Float.NaN;

    private static class MoveGroup {
        final String name;
        final View[] moved;    // views whose translation is changed together
        final View[] targets;  // views that receive the drag touch listener
        final boolean hideable; // can be shown / hidden from the "show or hide buttons" list
        MoveGroup(String name, View[] moved, View[] targets, boolean hideable) {
            this.name = name;
            this.moved = moved;
            this.targets = targets;
            this.hideable = hideable;
        }
        MoveGroup(String name, View[] moved, View[] targets) {
            this(name, moved, targets, false);
        }
    }
    private final List<MoveGroup> moveGroups = new ArrayList<>();
    private final Map<View, Float> baseScale = new HashMap<>();
    private static final String PREF_STICK_SCALE = "touchScale_stick";
    private static final float SCALE_MIN = 0.5f;
    private static final float SCALE_MAX = 2.0f;

    private static String groupLabel(String name) {
        switch (name) {
            case "a": return "ปุ่ม A";
            case "b": return "ปุ่ม B";
            case "x": return "ปุ่ม X";
            case "y": return "ปุ่ม Y";
            case "dpad": return "ปุ่มลูกศร (D-pad) ทั้งชุด";
            case "lb": return "ปุ่ม L";
            case "rb": return "ปุ่ม R";
            case "zl": return "ปุ่ม ZL";
            case "zr": return "ปุ่ม ZR";
            case "start": return "ปุ่ม Start";
            case "back": return "ปุ่ม Back";
            case "jump": return "ปุ่มกระโดด (Jump)";
            case "roll": return "ปุ่มกลิ้ง (Roll)";
            case "run": return "ปุ่มวิ่ง (Run)";
            case "navi": return "ปุ่ม Navi (C-ขึ้น)";
            case "zhold": return "ปุ่มล็อก Z (แตะสลับ)";
            case "itemL": return "จุดแตะไอเทม C ซ้าย";
            case "itemD": return "กล่องไอเทม / จุดแตะไอเทม C ล่าง";
            case "itemR": return "จุดแตะไอเทม C ขวา";
            case "itemDU": return "จุดแตะไอเทม D-pad บน";
            case "itemDD": return "จุดแตะไอเทม D-pad ล่าง";
            case "itemDL": return "จุดแตะไอเทม D-pad ซ้าย";
            case "itemDR": return "จุดแตะไอเทม D-pad ขวา";
            case "itemB": return "จุดแตะไอคอนดาบ (B)";
            default: return name;
        }
    }

    // Function to set up the controller overlay (inflate layout and initialize buttons)
    private void setupControllerOverlay() {
        // Inflate the touchcontrol_overlay layout
        LayoutInflater inflater = (LayoutInflater) getSystemService(LAYOUT_INFLATER_SERVICE);
        overlayView = inflater.inflate(R.layout.touchcontrol_overlay, null);

        // Set layout params for overlayView to control positioning and sizing
        FrameLayout.LayoutParams layoutParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT
        );
        overlayView.setLayoutParams(layoutParams);
        // Add overlay view to the main layout (you may need to add it to a container like FrameLayout)
        ViewGroup view = (ViewGroup) findViewById(android.R.id.content);
        view.addView(overlayView);
        view.setKeepScreenOn(true);

        buttonGroup = overlayView.findViewById(R.id.button_group);

        buttonA = overlayView.findViewById(R.id.buttonA);
        buttonB = overlayView.findViewById(R.id.buttonB);
        buttonX = overlayView.findViewById(R.id.buttonX);
        buttonY = overlayView.findViewById(R.id.buttonY);
        applyTouchFaceButtonLayout(preferences.getInt(
                PREF_TOUCH_FACE_BUTTON_LAYOUT, TOUCH_FACE_BUTTON_LAYOUT_ABXY));

        buttonDpadUp = overlayView.findViewById(R.id.buttonDpadUp);
        buttonDpadDown = overlayView.findViewById(R.id.buttonDpadDown);
        buttonDpadLeft = overlayView.findViewById(R.id.buttonDpadLeft);
        buttonDpadRight = overlayView.findViewById(R.id.buttonDpadRight);

        buttonLB = overlayView.findViewById(R.id.buttonLB);
        buttonRB = overlayView.findViewById(R.id.buttonRB);
        buttonZL = overlayView.findViewById(R.id.buttonZL);
        buttonZR = overlayView.findViewById(R.id.buttonZR);

        buttonStart = overlayView.findViewById(R.id.buttonStart);
        buttonBack = overlayView.findViewById(R.id.buttonBack);

        buttonJump = overlayView.findViewById(R.id.buttonJump);
        buttonRoll = overlayView.findViewById(R.id.buttonRoll);
        buttonRun = overlayView.findViewById(R.id.buttonRun);
        buttonNavi = overlayView.findViewById(R.id.buttonNavi);
        buttonZHold = overlayView.findViewById(R.id.buttonZHold);
        buttonUseItem = overlayView.findViewById(R.id.buttonUseItem);
        itemSlots[0] = overlayView.findViewById(R.id.buttonItemLeft);
        itemSlots[1] = overlayView.findViewById(R.id.buttonItemDown);
        itemSlots[2] = overlayView.findViewById(R.id.buttonItemRight);
        itemSlots[3] = overlayView.findViewById(R.id.buttonItemDpadUp);
        itemSlots[4] = overlayView.findViewById(R.id.buttonItemDpadDown);
        itemSlots[5] = overlayView.findViewById(R.id.buttonItemDpadLeft);
        itemSlots[6] = overlayView.findViewById(R.id.buttonItemDpadRight);
        itemSlots[7] = overlayView.findViewById(R.id.buttonItemB);
        buttonNaviPrompt = overlayView.findViewById(R.id.buttonNaviPrompt);
        buttonMinimapTap = overlayView.findViewById(R.id.buttonMinimapTap);
        if (buttonMinimapTap != null) {
            buttonMinimapTap.setOnClickListener(v -> nativeMinimapTap());
        }

        buttonToggle = overlayView.findViewById(R.id.buttonToggle);

        // Initialize joysticks and joystick knobs from the inflated layout
        leftJoystick = overlayView.findViewById(R.id.left_joystick);
        leftJoystickKnob = overlayView.findViewById(R.id.left_joystick_knob);
        buttonBendUp = overlayView.findViewById(R.id.buttonBendUp);
        buttonBendDown = overlayView.findViewById(R.id.buttonBendDown);
        buttonVibLeft = overlayView.findViewById(R.id.buttonVibLeft);
        buttonVibRight = overlayView.findViewById(R.id.buttonVibRight);

        FrameLayout leftScreenArea = overlayView.findViewById(R.id.left_screen_area);
        FrameLayout rightScreenArea = overlayView.findViewById(R.id.right_screen_area);

        attachGameTouchListeners();
        buildMoveGroups();
        applySavedButtonPositions();
        positionItemSlotsWhenLaidOut();
        applyAllScalesWhenLaidOut();

        setupFloatingJoystick(leftScreenArea);
        setupLookAround(rightScreenArea);
        makeTouchOnlyButtonsPassSecondFinger(overlayView);

        setupToggleButton(buttonToggle,buttonGroup);
        startStaminaPolling();
        startOcarinaDpadPolling();
        integratedTouchView = new IntegratedTouchView(this);
        view.addView(integratedTouchView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        applyTouchLeftStickMode();
        applyTouchControlsVisibility();
        applyTouchButtonStyle();
        applyTouchButtonOpacity();
        // Start's size is only known after layout: draw its picture again once it has one.
        buttonStart.post(this::applyTouchButtonStyle);

        // Exclude Back/Start from gesture nav zones (they sit at screen edges in landscape).
        // Must be called on each button in its own local coordinates.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            ViewTreeObserver.OnGlobalLayoutListener gestureListener = new ViewTreeObserver.OnGlobalLayoutListener() {
                @Override
                public void onGlobalLayout() {
                    overlayView.getViewTreeObserver().removeOnGlobalLayoutListener(this);
                    Rect selfRect = new Rect(0, 0, buttonBack.getWidth(), buttonBack.getHeight());
                    buttonBack.setSystemGestureExclusionRects(Arrays.asList(selfRect));
                    selfRect = new Rect(0, 0, buttonStart.getWidth(), buttonStart.getHeight());
                    buttonStart.setSystemGestureExclusionRects(Arrays.asList(selfRect));
                }
            };
            overlayView.getViewTreeObserver().addOnGlobalLayoutListener(gestureListener);
        }

    }

    private void attachGameTouchListeners() {
        addJumpTouchListener(buttonJump);
        addRollTouchListener(buttonRoll);
        addSprintTouchListener(buttonRun);
        addCUpTouchListener(buttonNavi);
        addCUpTouchListener(buttonNaviPrompt);
        addZHoldToggleListener(buttonZHold);
        addUseItemTouchListener(buttonUseItem);
        attachItemSlotListeners();
        // Order matters: index 0..3 = up, down, left, right (same order as ControllerButtons.BUTTON_DPAD_*).
        setupDpadButton(buttonDpadUp, 0);
        setupDpadButton(buttonDpadDown, 1);
        setupDpadButton(buttonDpadLeft, 2);
        setupDpadButton(buttonDpadRight, 3);
        setupBendButton(buttonBendUp, ControllerButtons.AXIS_LY, (short) -Short.MAX_VALUE);   // stick up   = bend up
        setupBendButton(buttonBendDown, ControllerButtons.AXIS_LY, (short) Short.MAX_VALUE);  // stick down = bend down
        setupBendButton(buttonVibLeft, ControllerButtons.AXIS_LX, (short) -Short.MAX_VALUE);  // stick left / right = vibrato
        setupBendButton(buttonVibRight, ControllerButtons.AXIS_LX, (short) Short.MAX_VALUE);

        addTouchListener(buttonLB, ControllerButtons.BUTTON_LB);
        addTouchListener(buttonRB, ControllerButtons.BUTTON_RB);
        addTriggerLockTouchListener(buttonZL, ControllerButtons.AXIS_LT);
        addTriggerLockTouchListener(buttonZR, ControllerButtons.AXIS_RT);

        addTouchListener(buttonStart, ControllerButtons.BUTTON_START);
        // BACK uses nativeGamepadBackPressed directly; setButton(BUTTON_BACK) feeds ImGuiKey_GamepadBack, unreliable when SDL Gamepads list is empty.
        buttonBack.setOnTouchListener((v, event) -> {
            if (event.getAction() == MotionEvent.ACTION_DOWN) {
                nativeGamepadBackPressed();
            }
            return true;
        });
    }

    // ================= Movable touch buttons =================

    // ---------------- Button size ----------------

    private float getGroupScale(String name) {
        float v = preferences.getFloat("touchScale_" + name, 1.0f);
        return Math.max(SCALE_MIN, Math.min(SCALE_MAX, v));
    }

    private float getStickScale() {
        float v = preferences.getFloat(PREF_STICK_SCALE, 1.0f);
        return Math.max(SCALE_MIN, Math.min(SCALE_MAX, v));
    }

    private void applyStickScale() {
        if (leftJoystick == null) return;
        float sc = getStickScale();
        leftJoystick.setScaleX(sc);
        leftJoystick.setScaleY(sc);
    }

    private void applyGroupScale(MoveGroup g) {
        float sc = getGroupScale(g.name) * (g.name.equals("dpad") ? ocarinaDpadScaleBoost : 1.0f);
        // Scale around the centre of the whole group so the d-pad keeps its shape.
        float left = Float.MAX_VALUE, top = Float.MAX_VALUE;
        float right = -Float.MAX_VALUE, bottom = -Float.MAX_VALUE;
        for (View v : g.moved) {
            left = Math.min(left, v.getLeft());
            top = Math.min(top, v.getTop());
            right = Math.max(right, v.getRight());
            bottom = Math.max(bottom, v.getBottom());
        }
        float cx = (left + right) / 2f;
        float cy = (top + bottom) / 2f;
        for (View v : g.moved) {
            v.setPivotX(cx - v.getLeft());
            v.setPivotY(cy - v.getTop());
            v.setScaleX(sc);
            v.setScaleY(sc);
            baseScale.put(v, sc);
        }
        if (g.moved.length > 0 && g.moved[0] == itemSlots[1]) pushItemBoxRect();
    }

    private void applyAllScales() {
        for (MoveGroup g : moveGroups) {
            applyGroupScale(g);
        }
        applyStickScale();
    }

    private void applyAllScalesWhenLaidOut() {
        if (overlayView.getWidth() > 0 && buttonA.getWidth() > 0) {
            applyAllScales();
            return;
        }
        overlayView.getViewTreeObserver().addOnGlobalLayoutListener(
                new ViewTreeObserver.OnGlobalLayoutListener() {
                    @Override
                    public void onGlobalLayout() {
                        if (overlayView.getWidth() == 0 || buttonA.getWidth() == 0) return;
                        overlayView.getViewTreeObserver().removeOnGlobalLayoutListener(this);
                        applyAllScales();
                    }
                });
    }

    private void showScaleGroupPicker() {
        String[] names = new String[moveGroups.size() + 1];
        for (int i = 0; i < moveGroups.size(); i++) {
            names[i] = groupLabel(moveGroups.get(i).name);
        }
        names[moveGroups.size()] = "วงอนาล็อก";
        new AlertDialog.Builder(this)
                .setTitle("เลือกปุ่มที่จะปรับขนาด")
                .setItems(names, (d, i) -> showScaleSeekBar(i))
                .setNegativeButton("ปิด", null)
                .show();
    }

    private void showScaleSeekBar(int index) {
        final boolean isStick = index >= moveGroups.size();
        final MoveGroup group = isStick ? null : moveGroups.get(index);
        final String key = isStick ? PREF_STICK_SCALE : "touchScale_" + group.name;
        float current = isStick ? getStickScale() : getGroupScale(group.name);

        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        int pad = dpToPixels(20);
        layout.setPadding(pad, pad, pad, pad);

        final TextView label = new TextView(this);
        label.setText("ขนาด " + Math.round(current * 100) + "%");
        layout.addView(label);

        SeekBar bar = new SeekBar(this);
        final int minPct = Math.round(SCALE_MIN * 100);
        final int maxPct = Math.round(SCALE_MAX * 100);
        bar.setMax(maxPct - minPct);
        bar.setProgress(Math.round(current * 100) - minPct);
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar sb, int progress, boolean fromUser) {
                int pct = progress + minPct;
                label.setText("ขนาด " + pct + "%");
                preferences.edit().putFloat(key, pct / 100f).apply();
                if (isStick) applyStickScale(); else applyGroupScale(group);
            }
            @Override public void onStartTrackingTouch(SeekBar sb) {}
            @Override public void onStopTrackingTouch(SeekBar sb) {}
        });
        layout.addView(bar);

        new AlertDialog.Builder(this)
                .setTitle(isStick ? "วงอนาล็อก" : groupLabel(group.name))
                .setView(layout)
                .setPositiveButton("เสร็จสิ้น", null)
                .setNeutralButton("ค่าเริ่มต้น", (d, w) -> {
                    preferences.edit().remove(key).apply();
                    if (isStick) applyStickScale(); else applyGroupScale(group);
                })
                .show();
    }

    // Called from the in-game (ImGui) menu through JNI.
    public void openTouchLayoutEditorFromNative() {
        runOnUiThread(() -> {
            if (overlayView != null && !touchEditMode) enterTouchEditMode();
        });
    }

    public void openOcarinaLayoutEditorFromNative() {
        runOnUiThread(() -> {
            if (overlayView != null && !touchEditMode) enterOcarinaEditMode();
        });
    }

    public void openTouchSizeEditorFromNative() {
        runOnUiThread(() -> {
            if (overlayView != null) showScaleGroupPicker();
        });
    }

    public void openTouchVisibilityEditorFromNative() {
        runOnUiThread(() -> {
            if (overlayView != null) showButtonVisibilityDialog();
        });
    }

    public void resetTouchLayoutFromNative() {
        runOnUiThread(() -> {
            if (overlayView != null) resetButtonPositions();
        });
    }


    private void addHideableGroup(String name, View... views) {
        moveGroups.add(new MoveGroup(name, views, views, true));
    }

    private void buildMoveGroups() {
        moveGroups.clear();
        View cross = overlayView.findViewById(R.id.imageView);
        // Every button on its own...
        addHideableGroup("a", buttonA);
        addHideableGroup("b", buttonB);
        addHideableGroup("x", buttonX);
        addHideableGroup("y", buttonY);
        // ...except the D-pad, which stays one set (4 buttons + the cross).
        addHideableGroup("dpad", buttonDpadUp, buttonDpadDown, buttonDpadLeft, buttonDpadRight, cross);
        addHideableGroup("lb", buttonLB);
        addHideableGroup("rb", buttonRB);
        addHideableGroup("zl", buttonZL);
        addHideableGroup("zr", buttonZR);
        addHideableGroup("start", buttonStart);
        addHideableGroup("back", buttonBack);
        addHideableGroup("jump", buttonJump);
        addHideableGroup("roll", buttonRoll);
        addHideableGroup("run", buttonRun);
        addHideableGroup("navi", buttonNavi);
        addHideableGroup("zhold", buttonZHold);
        // Shown by its own setting ("Separate Use Item Button"), so movable but not in the show/hide list.
        moveGroups.add(new MoveGroup("useitem", new View[]{buttonUseItem}, new View[]{buttonUseItem}));
        // Tap areas over the HUD item icons (shown by their own setting, so not in the show/hide list).
        String[] slotNames = {"itemL", "itemD", "itemR", "itemDU", "itemDD", "itemDL", "itemDR", "itemB"};
        for (int i = 0; i < slotNames.length; i++) {
            moveGroups.add(new MoveGroup(slotNames[i], new View[]{itemSlots[i]}, new View[]{itemSlots[i]}));
        }
        migrateOldLayoutPrefs();
    }

    // Older versions moved / scaled A, B, X and Y together ("face"). Give each button that same offset once.
    private void migrateOldLayoutPrefs() {
        if (preferences.getBoolean("touchLayoutV2", false)) {
            return;
        }
        SharedPreferences.Editor ed = preferences.edit();
        if (preferences.contains("touchPos_face_x") || preferences.contains("touchScale_face")) {
            float x = preferences.getFloat("touchPos_face_x", 0f);
            float y = preferences.getFloat("touchPos_face_y", 0f);
            float sc = preferences.getFloat("touchScale_face", 1f);
            for (String n : new String[]{"a", "b", "x", "y"}) {
                ed.putFloat("touchPos_" + n + "_x", x).putFloat("touchPos_" + n + "_y", y);
                ed.putFloat("touchScale_" + n, sc);
            }
            ed.remove("touchPos_face_x").remove("touchPos_face_y").remove("touchScale_face");
        }
        ed.putBoolean("touchLayoutV2", true).apply();
    }

    private void applySavedButtonPositions() {
        for (MoveGroup g : moveGroups) {
            float tx = preferences.getFloat("touchPos_" + g.name + "_x", 0f);
            float ty = preferences.getFloat("touchPos_" + g.name + "_y", 0f);
            for (View v : g.moved) {
                v.setTranslationX(tx);
                v.setTranslationY(ty);
            }
        }
        applyButtonVisibility();
    }

    // ---------------- Show / hide each button ----------------

    private final Map<View, Float> viewBaseAlpha = new HashMap<>();

    // Hidden buttons are invisible (and cannot be touched) while playing; in the layout editor they are shown
    // dimmed so they can still be moved and shown again.
    private void applyButtonVisibility() {
        for (MoveGroup g : moveGroups) {
            if (!g.hideable) continue;
            boolean visible = preferences.getBoolean("touchVis_" + g.name, true);
            for (View v : g.moved) {
                if (v == null) continue;
                if (!viewBaseAlpha.containsKey(v)) viewBaseAlpha.put(v, v.getAlpha());
                float base = viewBaseAlpha.get(v);
                v.setVisibility(visible || touchEditMode ? View.VISIBLE : View.INVISIBLE);
                v.setAlpha(!visible && touchEditMode ? base * 0.35f : base);
            }
        }
    }

    private void showButtonVisibilityDialog() {
        final List<MoveGroup> list = new ArrayList<>();
        for (MoveGroup g : moveGroups) {
            if (g.hideable) list.add(g);
        }
        final String[] names = new String[list.size()];
        final boolean[] checked = new boolean[list.size()];
        for (int i = 0; i < list.size(); i++) {
            names[i] = groupLabel(list.get(i).name);
            checked[i] = preferences.getBoolean("touchVis_" + list.get(i).name, true);
        }
        new AlertDialog.Builder(this)
                .setTitle("แสดง / ซ่อนปุ่ม (ติ๊ก = แสดง)")
                .setMultiChoiceItems(names, checked, (d, which, isChecked) -> {
                    preferences.edit().putBoolean("touchVis_" + list.get(which).name, isChecked).apply();
                    applyButtonVisibility();
                })
                .setPositiveButton("เสร็จสิ้น", null)
                .setNeutralButton("แสดงทั้งหมด", (d, w) -> {
                    SharedPreferences.Editor ed = preferences.edit();
                    for (MoveGroup g : list) ed.remove("touchVis_" + g.name);
                    ed.apply();
                    applyButtonVisibility();
                })
                .show();
    }

    private void showTouchLayoutDialog() {
        if (ocarinaEditMode) {
            showOcarinaLayoutDialog();
            return;
        }
        String[] items = touchEditMode
                ? new String[]{"บันทึกและออกจากโหมดแก้ไข", "ปรับขนาดปุ่ม", "แสดง / ซ่อนปุ่ม", "รีเซ็ตทั้งหมด (ตำแหน่ง ขนาด การแสดง)"}
                : new String[]{"แก้ไขตำแหน่งปุ่ม (ลากปุ่มเพื่อย้าย)", "ปรับขนาดปุ่ม", "แสดง / ซ่อนปุ่ม", "รีเซ็ตทั้งหมด (ตำแหน่ง ขนาด การแสดง)",
                        "แก้ไขตำแหน่งปุ่มโอคาริน่า (แยกต่างหาก)"};
        new AlertDialog.Builder(this)
                .setTitle("ปุ่มควบคุมบนหน้าจอ")
                .setItems(items, (d, which) -> {
                    if (which == 0) {
                        if (touchEditMode) exitTouchEditMode(); else enterTouchEditMode();
                    } else if (which == 1) {
                        showScaleGroupPicker();
                    } else if (which == 2) {
                        showButtonVisibilityDialog();
                    } else if (which == 3) {
                        resetButtonPositions();
                    } else {
                        enterOcarinaEditMode();
                    }
                })
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    private void enterTouchEditMode() {
        if (overlayView == null) return;
        touchEditMode = true;
        // If the buttons were hidden with the eye button, show them or there is nothing to drag.
        preferences.edit().putBoolean(PREF_TOUCH_CONTROLS_HIDDEN, false).apply();
        resetLeftStick();
        applyTouchControlsVisibility();

        for (MoveGroup g : moveGroups) {
            View.OnTouchListener drag = new View.OnTouchListener() {
                float downRawX, downRawY, startTx, startTy;
                @Override
                public boolean onTouch(View v, MotionEvent ev) {
                    switch (ev.getActionMasked()) {
                        case MotionEvent.ACTION_DOWN:
                            downRawX = ev.getRawX();
                            downRawY = ev.getRawY();
                            startTx = g.moved[0].getTranslationX();
                            startTy = g.moved[0].getTranslationY();
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            float tx = startTx + (ev.getRawX() - downRawX);
                            float ty = startTy + (ev.getRawY() - downRawY);
                            for (View m : g.moved) {
                                m.setTranslationX(tx);
                                m.setTranslationY(ty);
                            }
                            if (g.moved[0] == itemSlots[1]) pushItemBoxRect(); // the game icon follows the box
                            return true;
                        }
                        case MotionEvent.ACTION_UP:
                        case MotionEvent.ACTION_CANCEL:
                            preferences.edit()
                                    .putFloat("touchPos_" + g.name + "_x", g.moved[0].getTranslationX())
                                    .putFloat("touchPos_" + g.name + "_y", g.moved[0].getTranslationY())
                                    .apply();
                            return true;
                    }
                    return true;
                }
            };
            for (View t : g.targets) {
                t.setOnTouchListener(drag);
            }
        }

        // Analog stick: shown and draggable (this sets the position used in "fixed" stick mode).
        if (!Float.isNaN(leftStickFixedX)) {
            leftJoystick.setX(leftStickFixedX);
            leftJoystick.setY(leftStickFixedY);
        }
        centerLeftKnob();
        leftJoystick.setVisibility(View.VISIBLE);
        leftJoystick.setOnTouchListener(new View.OnTouchListener() {
            float downRawX, downRawY, startX, startY;
            @Override
            public boolean onTouch(View v, MotionEvent ev) {
                switch (ev.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        downRawX = ev.getRawX();
                        downRawY = ev.getRawY();
                        startX = leftJoystick.getX();
                        startY = leftJoystick.getY();
                        return true;
                    case MotionEvent.ACTION_MOVE:
                        leftJoystick.setX(startX + (ev.getRawX() - downRawX));
                        leftJoystick.setY(startY + (ev.getRawY() - downRawY));
                        return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        leftStickFixedX = leftJoystick.getX();
                        leftStickFixedY = leftJoystick.getY();
                        preferences.edit()
                                .putFloat(PREF_STICK_X, leftStickFixedX)
                                .putFloat(PREF_STICK_Y, leftStickFixedY)
                                .apply();
                        return true;
                }
                return true;
            }
        });

        applyButtonVisibility();
        refreshItemSlotVisuals();
        syncItemSlotsWithSetting();
        Toast.makeText(this, "โหมดแก้ไข: ลากปุ่มเพื่อย้าย • แตะปุ่มรูปตาเพื่อบันทึกและออก",
                Toast.LENGTH_LONG).show();
    }

    private void exitTouchEditMode() {
        touchEditMode = false;
        leftJoystick.setOnTouchListener(null);
        applyButtonVisibility();
        refreshItemSlotVisuals();
        syncItemSlotsWithSetting();
        attachGameTouchListeners();
        applyTouchFaceButtonLayout(preferences.getInt(
                PREF_TOUCH_FACE_BUTTON_LAYOUT, TOUCH_FACE_BUTTON_LAYOUT_ABXY));
        // Non-button views (cluster, d-pad cross) must not keep a drag listener.
        for (MoveGroup g : moveGroups) {
            for (View t : g.targets) {
                if (!(t instanceof Button)) {
                    t.setOnTouchListener(null);
                }
            }
        }
        resetLeftStick();
        applyTouchLeftStickMode();
        applyTouchControlsVisibility();
    }

    private void resetButtonPositions() {
        SharedPreferences.Editor ed = preferences.edit();
        for (MoveGroup g : moveGroups) {
            ed.remove("touchPos_" + g.name + "_x").remove("touchPos_" + g.name + "_y");
        }
        for (MoveGroup g : moveGroups) {
            ed.remove("touchScale_" + g.name).remove("touchVis_" + g.name);
        }
        ed.remove(PREF_STICK_X).remove(PREF_STICK_Y).remove(PREF_STICK_SCALE).apply();
        applySavedButtonPositions();
        applyAllScales();
        applyButtonVisibility();
        if (!Float.isNaN(leftStickDefaultX)) {
            leftStickFixedX = leftStickDefaultX;
            leftStickFixedY = leftStickDefaultY;
            leftJoystick.setX(leftStickFixedX);
            leftJoystick.setY(leftStickFixedY);
        }
        applyTouchLeftStickMode();
    }

    public void setTouchControlsDisabledFromNative(boolean disabled) {
        preferences.edit().putBoolean(PREF_TOUCH_CONTROLS_DISABLED, disabled).apply();
        runOnUiThread(this::applyTouchControlsVisibility);
    }

    public void setTouchFaceButtonLayoutFromNative(int layout) {
        int normalizedLayout = layout >= TOUCH_FACE_BUTTON_LAYOUT_ABXY &&
                layout <= TOUCH_FACE_BUTTON_LAYOUT_GAMECUBE
                ? layout : TOUCH_FACE_BUTTON_LAYOUT_ABXY;
        preferences.edit().putInt(PREF_TOUCH_FACE_BUTTON_LAYOUT, normalizedLayout).apply();
        runOnUiThread(() -> applyTouchFaceButtonLayout(normalizedLayout));
    }

    // ---------------- Touch button pictures + opacity ----------------

    private final Map<Button, String> touchButtonOrigText = new HashMap<>();
    private final Map<View, Float> touchViewOrigAlpha = new HashMap<>();

    private boolean touchButtonImagesOn() {
        return preferences.getBoolean(PREF_TOUCH_BUTTON_IMAGES, true);
    }

    public void setTouchButtonImagesFromNative(int on) {
        preferences.edit().putBoolean(PREF_TOUCH_BUTTON_IMAGES, on != 0).apply();
        runOnUiThread(this::applyTouchButtonStyle);
    }

    public void setTouchButtonOpacityFromNative(int percent) {
        int p = Math.max(10, Math.min(100, percent));
        preferences.edit().putInt(PREF_TOUCH_BUTTON_OPACITY, p).apply();
        runOnUiThread(this::applyTouchButtonOpacity);
    }

    // Swaps the letters on A, B, Jump, Navi, Roll, Run, Start, ZL and ZR for the pictures in
    // res/drawable-nodpi/btn_img_*.png (or back to the original round buttons with letters).
    private void applyTouchButtonStyle() {
        if (overlayView == null) return;
        boolean images = touchButtonImagesOn();
        Button[] bs = {buttonA, buttonB, buttonJump, buttonNavi, buttonRoll, buttonRun, buttonStart, buttonZL, buttonZR};
        int[] img = {R.drawable.btn_img_a, R.drawable.btn_img_b, R.drawable.btn_img_jump, R.drawable.btn_img_navi,
                R.drawable.btn_img_roll, R.drawable.btn_img_run, R.drawable.btn_img_start, R.drawable.btn_img_zl,
                R.drawable.btn_img_zr};
        for (int i = 0; i < bs.length; i++) {
            Button b = bs[i];
            if (b == null) continue;
            if (!touchButtonOrigText.containsKey(b)) touchButtonOrigText.put(b, b.getText().toString());
            if (images) {
                android.graphics.drawable.Drawable d = androidx.core.content.ContextCompat.getDrawable(this, img[i]);
                if (d != null && b == buttonStart) {
                    // The picture is round but Start is a wide button: draw it as a square in the middle.
                    int side = Math.min(b.getWidth(), b.getHeight());
                    int inset = b.getWidth() > side ? (b.getWidth() - side) / 2 : dpToPixels(13);
                    d = new android.graphics.drawable.InsetDrawable(d, inset, 0, inset, 0);
                }
                b.setBackground(d);
                b.setText("");
            } else {
                b.setBackgroundResource(b == buttonStart ? R.drawable.ic_rectangular_button : R.drawable.ic_button);
                if (b != buttonRun) b.setText(touchButtonOrigText.get(b));
            }
        }
        refreshTriggerLockVisuals(); // ZL / ZR stay yellow while locked

        // The buttons that have no picture (X, Y, L, R, Back, Z Hold and the D-pad) were drawn almost see-through
        // next to the pictures. With pictures on they get a clear white ring / cross like the others, and the
        // opacity slider scales them the same way.
        Button[] plain = {buttonX, buttonY, buttonLB, buttonRB, buttonBack, buttonZHold, buttonUseItem};
        for (Button b : plain) {
            if (b == null) continue;
            if (b == buttonBack) {
                b.setBackgroundResource(images ? R.drawable.ic_rectangular_button_strong
                                               : R.drawable.ic_rectangular_button);
            } else {
                b.setBackgroundResource(images ? R.drawable.ic_button_strong : R.drawable.ic_button);
            }
            b.setTextColor(images ? 0xF2FFFFFF : 0x25FFFFFF);
        }
        refreshZHoldVisual();
        View cross = overlayView.findViewById(R.id.imageView);
        if (cross instanceof ImageView) {
            ((ImageView) cross).setImageResource(images ? R.drawable.ic_cross_strong : R.drawable.ic_cross);
            touchViewOrigAlpha.put(cross, images ? 1.0f : 0.45f);
        }
        applyTouchButtonOpacity();
    }

    // One slider for every touch button (the stick is left alone). 100% = the original look.
    private void applyTouchButtonOpacity() {
        if (overlayView == null) return;
        float op = preferences.getInt(PREF_TOUCH_BUTTON_OPACITY, 100) / 100f;
        for (MoveGroup g : moveGroups) {
            // The Use Item button is shown by its own setting (not in the show / hide list): applyUseItemOpacity().
            if (!g.hideable) continue;
            for (View v : g.moved) {
                if (v == null) continue;
                if (!touchViewOrigAlpha.containsKey(v)) {
                    Float known = viewBaseAlpha.get(v);
                    touchViewOrigAlpha.put(v, known != null ? known : v.getAlpha());
                }
                viewBaseAlpha.put(v, touchViewOrigAlpha.get(v) * op);
            }
        }
        applyButtonVisibility();
        applyUseItemOpacity();
    }

    // THAI: the Use Item button takes its see-through level straight from the slider every time (its original
    // alpha is 1.0), so nothing cached elsewhere can leave it fully solid while the other buttons are faded.
    private void applyUseItemOpacity() {
        if (buttonUseItem == null) return;
        float op = preferences.getInt(PREF_TOUCH_BUTTON_OPACITY, 100) / 100f;
        if (Math.abs(buttonUseItem.getAlpha() - op) > 0.001f) {
            buttonUseItem.setAlpha(op);
        }
    }

    public void setTouchLeftStickFloatingFromNative(boolean floating) {
        preferences.edit().putBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, floating).apply();
        runOnUiThread(() -> { applyTouchLeftStickMode(); applyTouchControlsVisibility(); });
    }

    public void setTouchControlsMenuVisibleFromNative(boolean visible) {
        runOnUiThread(() -> {
            if (touchControlsMenuVisible == visible) return;
            if (visible && overlayView != null) {
                MotionEvent cancel = MotionEvent.obtain(0, android.os.SystemClock.uptimeMillis(),
                        MotionEvent.ACTION_CANCEL, 0, 0, 0);
                overlayView.dispatchTouchEvent(cancel);
                cancel.recycle();
            }
            touchControlsMenuVisible = visible;
            applyTouchControlsVisibility();
            // the item / Navi tap targets sit over the settings menu, so they go away while it is open
            syncItemSlotsWithSetting();
            syncNaviPromptTarget();
            updateMinimapTapArea(); // hide the minimap tap area at once while the settings menu is open
        });
    }

    private void applyTouchLeftStickMode() {
        if (leftJoystick == null) {
            return;
        }
        applyStickScale();
        boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
        if (!floating) {
            // ConstraintLayout owns the fixed bottom-left anchor, even after resizing.
            leftJoystick.setTranslationX(0);
            leftJoystick.setTranslationY(0);
            leftJoystickKnob.setTranslationX(0);
            leftJoystickKnob.setTranslationY(0);
        }
        // Ocarina D-pad mode keeps the stick hidden (the D-pad stands in for it).
        leftJoystick.setVisibility((floating || ocarinaDpadActive) && !touchEditMode ? View.INVISIBLE : View.VISIBLE);
    }

    // The face buttons used to sit inside a small 132dp box, which clipped them (and blocked touches) as soon
    // as they were dragged out of it. The box now fills the screen, so each button is placed from the screen's
    // bottom-right corner at the same spot it had inside the old box.
    private static final int FACE_BOX_MARGIN_END_DP = 24;
    private static final int FACE_BOX_MARGIN_BOTTOM_DP = 35;
    private static final int ALIGN_START = 0; // also TOP
    private static final int ALIGN_CENTER = 1;
    private static final int ALIGN_END = 2;     // also BOTTOM

    private void applyTouchFaceButtonLayout(int layout) {
        if (buttonA == null || buttonB == null || buttonX == null || buttonY == null) {
            return;
        }

        if (layout == TOUCH_FACE_BUTTON_LAYOUT_GAMECUBE) {
            final int w = 200, h = 170; // the old box size for this layout
            configureFaceButton(buttonA, w, h, 70, 70, ALIGN_CENTER, ALIGN_END, 20, 0, 0, 20);
            configureFaceButton(buttonB, w, h, 46, 46, ALIGN_START, ALIGN_END, 30, 0, 0, 20);
            configureFaceButton(buttonX, w, h, 46, 46, ALIGN_END, ALIGN_START, 0, 37, 0, 0);
            configureFaceButton(buttonY, w, h, 46, 46, ALIGN_CENTER, ALIGN_START, 0, 15, 0, 0);
        } else if (layout == TOUCH_FACE_BUTTON_LAYOUT_BAYX) {
            final int w = 132, h = 132;
            configureFaceButton(buttonA, w, h, 44, 44, ALIGN_CENTER, ALIGN_END, 0, 0, 0, 0);
            configureFaceButton(buttonB, w, h, 44, 44, ALIGN_END, ALIGN_CENTER, 0, 0, 0, 0);
            configureFaceButton(buttonX, w, h, 44, 44, ALIGN_START, ALIGN_CENTER, 0, 0, 0, 0);
            configureFaceButton(buttonY, w, h, 44, 44, ALIGN_CENTER, ALIGN_START, 0, 0, 0, 0);
        } else {
            final int w = 132, h = 132;
            configureFaceButton(buttonB, w, h, 44, 44, ALIGN_CENTER, ALIGN_END, 0, 0, 0, 0);
            configureFaceButton(buttonA, w, h, 44, 44, ALIGN_END, ALIGN_CENTER, 0, 0, 0, 0);
            configureFaceButton(buttonY, w, h, 44, 44, ALIGN_START, ALIGN_CENTER, 0, 0, 0, 0);
            configureFaceButton(buttonX, w, h, 44, 44, ALIGN_CENTER, ALIGN_START, 0, 0, 0, 0);
        }

        // Layout selection only moves the buttons. A button displaying a letter must
        // always emit that same logical SDL button, regardless of its screen position.
        addTouchListener(buttonA, ControllerButtons.BUTTON_A);
        addTouchListener(buttonB, ControllerButtons.BUTTON_B);
        addTouchListener(buttonX, ControllerButtons.BUTTON_X);
        addTouchListener(buttonY, ControllerButtons.BUTTON_Y);
    }

    // boxW/boxH: size of the old box for this layout. hAlign/vAlign + margins describe where the button was in it.
    private void configureFaceButton(Button button, int boxW, int boxH, int widthDp, int heightDp,
                                     int hAlign, int vAlign, int marginStartDp, int marginTopDp,
                                     int marginEndDp, int marginBottomDp) {
        float left;
        if (hAlign == ALIGN_START) left = marginStartDp;
        else if (hAlign == ALIGN_END) left = boxW - widthDp - marginEndDp;
        else left = (boxW - widthDp) / 2f + (marginStartDp - marginEndDp) / 2f;
        float top;
        if (vAlign == ALIGN_START) top = marginTopDp;
        else if (vAlign == ALIGN_END) top = boxH - heightDp - marginBottomDp;
        else top = (boxH - heightDp) / 2f + (marginTopDp - marginBottomDp) / 2f;

        float fromRightDp = FACE_BOX_MARGIN_END_DP + (boxW - (left + widthDp));
        float fromBottomDp = FACE_BOX_MARGIN_BOTTOM_DP + (boxH - (top + heightDp));

        FrameLayout.LayoutParams params = (FrameLayout.LayoutParams) button.getLayoutParams();
        params.width = dpToPixels(widthDp);
        params.height = dpToPixels(heightDp);
        params.gravity = Gravity.BOTTOM | Gravity.END;
        params.setMargins(0, 0, dpToPixels(fromRightDp), dpToPixels(fromBottomDp));
        params.setMarginStart(0);
        params.setMarginEnd(dpToPixels(fromRightDp));
        button.setLayoutParams(params);
    }

    private void setViewSize(View view, int widthDp, int heightDp) {
        ViewGroup.LayoutParams params = view.getLayoutParams();
        params.width = dpToPixels(widthDp);
        params.height = dpToPixels(heightDp);
        view.setLayoutParams(params);
    }

    private int dpToPixels(float dp) {
        return Math.round(dp * getResources().getDisplayMetrics().density);
    }

    private void setTouchButtonPressed(Button button, boolean pressed) {
        button.setPressed(pressed);
        Float base = baseScale.get(button);
        float scale = (base == null ? 1.0f : base) * (pressed ? 0.92f : 1.0f);
        button.animate().scaleX(scale).scaleY(scale).setDuration(60).start();
    }

    private void applyTouchControlsVisibility() {
        if (overlayView == null) {
            return;
        }

        boolean touchControlsDisabled = preferences.getBoolean(PREF_TOUCH_CONTROLS_DISABLED, false);
        boolean transparentSticks = preferences.getBoolean("touchTransparentSticks", false);
        if (leftJoystick != null && leftJoystick.getBackground() != null) {
            leftJoystick.getBackground().mutate().setAlpha(
                    transparentSticks || preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true) ? 0 : 255);
        }
        int integratedMode = preferences.getInt("integratedTouchMode", 0);
        if (integratedTouchView != null) {
            integratedTouchView.configure(integratedMode, !touchControlsDisabled,
                    preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true),
                    preferences.getBoolean("touchRightStickFloating", true),
                    preferences.getFloat("integratedTouchScale", 1),
                    preferences.getFloat("integratedTouchOpacity", .55f), transparentSticks);
            if (integratedMode != 0) {
                overlayView.setVisibility(View.GONE);
                DisableTouchArea();
                return;
            }
        }
        setRegularHudVisible(!touchControlsDisabled && preferences.getBoolean(PREF_TOUCH_CONTROLS_HIDDEN, false));
        overlayView.setVisibility(touchControlsDisabled || touchControlsMenuVisible ? View.GONE : View.VISIBLE);

        if (buttonGroup != null) {
            boolean controlsHidden = preferences.getBoolean(PREF_TOUCH_CONTROLS_HIDDEN, false);
            buttonGroup.setVisibility(controlsHidden ? View.INVISIBLE : View.VISIBLE);
            if (touchEditMode && !controlsHidden && !touchControlsDisabled) {
                DisableTouchArea();
                overlayView.setOnTouchListener((view, e) -> true);
            } else if (controlsHidden || touchControlsDisabled || touchControlsMenuVisible) {
                DisableTouchArea();
                overlayView.setOnTouchListener(null);
            } else {
                EnableTouchArea();
                overlayView.setOnTouchListener((view, e) -> true);
            }
        }

        if (buttonToggle != null) {
            boolean toggleVisible = preferences.getBoolean("toggleButtonVisible", true);
            buttonToggle.setVisibility(!touchControlsDisabled && toggleVisible ? View.VISIBLE : View.GONE);
        }
    }

    private void setupToggleButton(Button button, ViewGroup uiGroup){
        button.setOnLongClickListener(v -> {
            showTouchLayoutDialog();
            return true;
        });
        button.setOnClickListener(v -> {
            if (touchEditMode) {
                // A single tap on the eye button saves and leaves the layout editor.
                if (ocarinaEditMode) exitOcarinaEditMode(); else exitTouchEditMode();
                Toast.makeText(this, "บันทึกตำแหน่งปุ่มแล้ว", Toast.LENGTH_SHORT).show();
                return;
            }
            boolean currentlyHidden = uiGroup.getVisibility() != View.VISIBLE;
            preferences.edit().putBoolean(PREF_TOUCH_CONTROLS_HIDDEN, !currentlyHidden).apply();
            applyTouchControlsVisibility();
        });
    }

    // Roll: a dedicated button when "Separate Roll Button" is on, otherwise it simply acts as A.
    private void addRollTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener(new View.OnTouchListener() {
            private boolean actsAsA = false;

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                switch (event.getAction()) {
                    case MotionEvent.ACTION_DOWN:
                        if (nativeIsSeparateRoll()) {
                            actsAsA = false;
                            nativeTouchRoll();
                        } else {
                            actsAsA = true;
                            setButton(ControllerButtons.BUTTON_A, true);
                            nativeMenuNavKey(4, true);
                        }
                        setTouchButtonPressed(button, true);
                        return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        if (actsAsA) {
                            setButton(ControllerButtons.BUTTON_A, false);
                            nativeMenuNavKey(4, false);
                            actsAsA = false;
                        }
                        setTouchButtonPressed(button, false);
                        return true;
                }
                return false;
            }
        });
    }

    // Sprint: hold to run faster while stamina lasts (needs "Sprint Button" enabled in Settings).
    private void addSprintTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener((v, event) -> {
            switch (event.getAction()) {
                case MotionEvent.ACTION_DOWN:
                    nativeTouchSprint(true);
                    setTouchButtonPressed(button, true);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    nativeTouchSprint(false);
                    setTouchButtonPressed(button, false);
                    return true;
            }
            return false;
        });
    }

    // ---------------- Ocarina D-pad mode ----------------
    // While the ocarina can be played (and the setting is on) the analog stick is hidden and the D-pad is shown in
    // its place, bigger. The game itself turns D-pad presses into ocarina notes (code_800EC960.c).
    private boolean ocarinaDpadActive = false;
    private boolean ocarinaEditMode = false;
    private float ocarinaDpadScaleBoost = 1.0f;
    private Button buttonBendUp, buttonBendDown, buttonVibLeft, buttonVibRight;
    private final Handler ocarinaHandler = new Handler(Looper.getMainLooper());
    // Buttons that have their own place in the ocarina layout (separate from the normal layout).
    private static final String[] OCARINA_GROUPS = {"dpad", "a", "b", "lb", "bendUp", "bendDown", "vibLeft", "vibRight"};
    // Normal buttons that stay on screen in the ocarina layout (everything else is hidden while it is used).
    private static final String[] OCARINA_KEEP_GROUPS = {"dpad", "a", "b", "lb", "start", "back"};

    private MoveGroup findMoveGroup(String name) {
        for (MoveGroup g : moveGroups) {
            if (g.name.equals(name)) return g;
        }
        return null;
    }

    private void startOcarinaDpadPolling() {
        ocarinaHandler.removeCallbacksAndMessages(null);
        ocarinaHandler.post(new Runnable() {
            @Override
            public void run() {
                try {
                    boolean controlsShown = overlayView != null
                            && !preferences.getBoolean(PREF_TOUCH_CONTROLS_DISABLED, false)
                            && !preferences.getBoolean(PREF_TOUCH_CONTROLS_HIDDEN, false);
                    boolean want = controlsShown && !touchEditMode && nativeIsOcarinaDpadMode();
                    if (want != ocarinaDpadActive) {
                        setOcarinaDpadMode(want);
                    }
                } catch (Throwable ignored) {
                    // Native side not ready yet; try again on the next tick.
                }
                ocarinaHandler.postDelayed(this, 50);
            }
        });
    }

    private boolean ocarinaLayoutReady() {
        return findMoveGroup("dpad") != null && leftJoystick != null && leftJoystick.getWidth() != 0
                && buttonBendUp != null && buttonBendUp.getWidth() != 0 && buttonVibLeft != null && buttonVibRight != null && !Float.isNaN(leftStickFixedX);
    }

    private void setOcarinaDpadMode(boolean on) {
        if (!ocarinaLayoutReady()) {
            return; // layout not ready; the poll tries again
        }
        ocarinaDpadActive = on;
        if (on) {
            // Release / hide the stick so it cannot keep walking Link.
            resetLeftStick();
            leftJoystick.setVisibility(View.INVISIBLE);
            applyOcarinaLayout(true);
        } else {
            applyOcarinaLayout(false);
            applyTouchLeftStickMode(); // stick back (fixed ring, or hidden until touched when floating)
        }
    }

    private View[] ocarinaViews(String name) {
        switch (name) {
            case "dpad": return findMoveGroup("dpad").moved;
            case "a": return new View[]{buttonA};
            case "b": return new View[]{buttonB};
            case "lb": return new View[]{buttonLB};
            case "bendUp": return new View[]{buttonBendUp};
            case "bendDown": return new View[]{buttonBendDown};
            case "vibLeft": return new View[]{buttonVibLeft};
            default: return new View[]{buttonVibRight};
        }
    }

    private float[] screenOrigin() {
        int[] l = new int[2];
        overlayView.getLocationOnScreen(l);
        return new float[]{l[0], l[1]};
    }

    // Where each ocarina button sits before the player's own offset (ocarinaPos_*) is added.
    // Right side: the note buttons (D-pad, A) and B. Left side: everything else (bend / vibrato diamond, L).
    private float[] ocarinaDefaultTranslation(String name) {
        float stickCy = leftStickFixedY + leftJoystick.getHeight() / 2.0f;
        float noteCx = overlayView.getWidth() - dpToPixels(105); // centre of the D-pad (layout coordinates)
        if (name.equals("dpad")) {
            float left = Float.MAX_VALUE, top = Float.MAX_VALUE, right = -Float.MAX_VALUE, bottom = -Float.MAX_VALUE;
            for (View v : findMoveGroup("dpad").moved) {
                left = Math.min(left, v.getLeft());
                top = Math.min(top, v.getTop());
                right = Math.max(right, v.getRight());
                bottom = Math.max(bottom, v.getBottom());
            }
            return new float[]{noteCx - (left + right) / 2f, stickCy - (top + bottom) / 2f};
        }
        float[] o = screenOrigin();
        float nx = o[0] + noteCx, ny = o[1] + stickCy;                        // right cluster anchor (notes)
        float lx = o[0] + dpToPixels(95);                                     // left cluster anchor (extras)
        float ly = o[1] + overlayView.getHeight() - dpToPixels(105);
        float tx, ty;
        switch (name) {
            case "a": tx = nx - dpToPixels(122); ty = ny + dpToPixels(38); break;
            case "b": tx = nx - dpToPixels(122); ty = ny - dpToPixels(34); break;
            case "lb": tx = lx; ty = ly - dpToPixels(118); break;
            case "bendUp": tx = lx; ty = ly - dpToPixels(44); break;
            case "bendDown": tx = lx; ty = ly + dpToPixels(44); break;
            case "vibLeft": tx = lx - dpToPixels(38); ty = ly; break;
            default: tx = lx + dpToPixels(38); ty = ly; break;
        }
        View v = ocarinaViews(name)[0];
        int[] loc = new int[2];
        v.getLocationOnScreen(loc);
        float cx = loc[0] + v.getWidth() * v.getScaleX() / 2f;
        float cy = loc[1] + v.getHeight() * v.getScaleY() / 2f;
        return new float[]{v.getTranslationX() + tx - cx, v.getTranslationY() + ty - cy};
    }

    private void applyOcarinaPositions() {
        for (String n : OCARINA_GROUPS) {
            float[] d = ocarinaDefaultTranslation(n);
            float tx = d[0] + preferences.getFloat("ocarinaPos_" + n + "_x", 0f);
            float ty = d[1] + preferences.getFloat("ocarinaPos_" + n + "_y", 0f);
            for (View v : ocarinaViews(n)) {
                v.setTranslationX(tx);
                v.setTranslationY(ty);
            }
        }
    }

    // on = the ocarina layout (own positions, bigger D-pad, bend / vibrato buttons); off = back to the normal layout.
    private void applyOcarinaLayout(boolean on) {
        MoveGroup g = findMoveGroup("dpad");
        if (g == null) return;
        ocarinaDpadScaleBoost = on ? 1.5f : 1.0f;
        applyGroupScale(g);
        Button[] extra = {buttonBendUp, buttonBendDown, buttonVibLeft, buttonVibRight};
        if (on) {
            applyOcarinaPositions();
            // Hide the buttons the ocarina does not use.
            for (MoveGroup m : moveGroups) {
                if (Arrays.asList(OCARINA_KEEP_GROUPS).contains(m.name)) continue;
                for (View v : m.moved) {
                    if (v != null) v.setVisibility(View.INVISIBLE);
                }
            }
            // Notes, B and L are always shown here, even if they were hidden in the layout settings.
            for (View v : g.moved) v.setVisibility(View.VISIBLE);
            buttonA.setVisibility(View.VISIBLE);
            buttonB.setVisibility(View.VISIBLE);
            buttonLB.setVisibility(View.VISIBLE);
            for (Button b : extra) b.setVisibility(View.VISIBLE);
        } else {
            for (Button b : extra) b.setVisibility(View.INVISIBLE);
            applySavedButtonPositions(); // normal translations + each button's own show / hide setting
        }
    }

    // Bend buttons act as the analog stick's up / down while the ocarina is played.
    private void setupBendButton(Button button, int axis, short axisValue) {
        if (button == null) return;
        button.setOnTouchListener((v, ev) -> {
            switch (ev.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    setAxis(axis, axisValue);
                    setTouchButtonPressed(button, true);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    setAxis(axis, (short) 0);
                    setTouchButtonPressed(button, false);
                    return true;
            }
            return true;
        });
    }

    // ---- D-pad buttons (index 0..3 = up, down, left, right) ----
    private Button[] dpadButtons() {
        return new Button[]{buttonDpadUp, buttonDpadDown, buttonDpadLeft, buttonDpadRight};
    }

    private void pressDpad(int idx, boolean down) {
        if (idx < 0) return;
        setButton(ControllerButtons.BUTTON_DPAD_UP + idx, down);
        nativeMenuNavKey(idx, down);
        setTouchButtonPressed(dpadButtons()[idx], down);
    }

    // Which D-pad button is under the finger (nearest one; -1 when the finger is far away from all of them).
    private int dpadIndexAt(float rawX, float rawY) {
        Button[] bs = dpadButtons();
        int best = -1;
        float bestDist = Float.MAX_VALUE;
        int[] loc = new int[2];
        for (int i = 0; i < bs.length; i++) {
            Button b = bs[i];
            b.getLocationOnScreen(loc);
            float w = b.getWidth() * b.getScaleX();
            float h = b.getHeight() * b.getScaleY();
            float dx = rawX - (loc[0] + w / 2f);
            float dy = rawY - (loc[1] + h / 2f);
            float dist = (float) Math.hypot(dx, dy);
            if (dist < w * 1.0f && dist < bestDist) {
                bestDist = dist;
                best = i;
            }
        }
        return best;
    }

    // Normal: press while touched. Ocarina mode: sliding the finger onto another button switches the note
    // without lifting (the old note is released first, then the new one is pressed).
    private void setupDpadButton(Button button, int idx) {
        button.setOnTouchListener(new View.OnTouchListener() {
            int cur = -1;
            @Override
            public boolean onTouch(View v, MotionEvent ev) {
                switch (ev.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        cur = idx;
                        pressDpad(cur, true);
                        return true;
                    case MotionEvent.ACTION_MOVE:
                        if (ocarinaDpadActive && cur >= 0) {
                            int n = dpadIndexAt(ev.getRawX(), ev.getRawY());
                            if (n >= 0 && n != cur) {
                                pressDpad(cur, false);
                                cur = n;
                                pressDpad(cur, true);
                            }
                        }
                        return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        if (cur >= 0) pressDpad(cur, false);
                        cur = -1;
                        return true;
                }
                return false;
            }
        });
    }

    // ---------------- Ocarina layout editor (separate from the normal one) ----------------

    private void enterOcarinaEditMode() {
        if (overlayView == null || touchEditMode || ocarinaEditMode) return;
        if (!ocarinaLayoutReady()) {
            Toast.makeText(this, "หน้าจอยังไม่พร้อม ลองอีกครั้ง", Toast.LENGTH_SHORT).show();
            return;
        }
        if (ocarinaDpadActive) setOcarinaDpadMode(false);
        ocarinaEditMode = true;
        touchEditMode = true;
        preferences.edit().putBoolean(PREF_TOUCH_CONTROLS_HIDDEN, false).apply();
        resetLeftStick();
        applyTouchControlsVisibility();
        leftJoystick.setVisibility(View.INVISIBLE);
        applyOcarinaLayout(true);

        for (String n : OCARINA_GROUPS) {
            final View[] moved = ocarinaViews(n);
            View.OnTouchListener drag = new View.OnTouchListener() {
                float downRawX, downRawY, startTx, startTy;
                @Override
                public boolean onTouch(View v, MotionEvent ev) {
                    switch (ev.getActionMasked()) {
                        case MotionEvent.ACTION_DOWN:
                            downRawX = ev.getRawX();
                            downRawY = ev.getRawY();
                            startTx = moved[0].getTranslationX();
                            startTy = moved[0].getTranslationY();
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            float tx = startTx + (ev.getRawX() - downRawX);
                            float ty = startTy + (ev.getRawY() - downRawY);
                            for (View m : moved) {
                                m.setTranslationX(tx);
                                m.setTranslationY(ty);
                            }
                            return true;
                        }
                        case MotionEvent.ACTION_UP:
                        case MotionEvent.ACTION_CANCEL: {
                            float[] d = ocarinaDefaultTranslation(n);
                            preferences.edit()
                                    .putFloat("ocarinaPos_" + n + "_x", moved[0].getTranslationX() - d[0])
                                    .putFloat("ocarinaPos_" + n + "_y", moved[0].getTranslationY() - d[1])
                                    .apply();
                            return true;
                        }
                    }
                    return true;
                }
            };
            if (n.equals("dpad")) {
                for (View t : findMoveGroup("dpad").targets) t.setOnTouchListener(drag);
            } else {
                for (View t : moved) t.setOnTouchListener(drag);
            }
        }
        Toast.makeText(this, "โหมดแก้ไขปุ่มโอคาริน่า: ลากปุ่มเพื่อย้าย • แตะปุ่มรูปตาเพื่อบันทึกและออก",
                Toast.LENGTH_LONG).show();
    }

    private void exitOcarinaEditMode() {
        if (!ocarinaEditMode) return;
        ocarinaEditMode = false;
        applyOcarinaLayout(false);
        exitTouchEditMode(); // restores the other buttons, listeners and the stick
    }

    private void resetOcarinaLayout() {
        SharedPreferences.Editor ed = preferences.edit();
        for (String n : OCARINA_GROUPS) {
            ed.remove("ocarinaPos_" + n + "_x").remove("ocarinaPos_" + n + "_y");
        }
        ed.apply();
        if (ocarinaEditMode) applyOcarinaPositions();
        Toast.makeText(this, "รีเซ็ตตำแหน่งปุ่มโอคาริน่าแล้ว", Toast.LENGTH_SHORT).show();
    }

    private void showOcarinaLayoutDialog() {
        new AlertDialog.Builder(this)
                .setTitle("ปุ่มโอคาริน่า")
                .setItems(new String[]{"บันทึกและออกจากโหมดแก้ไข", "รีเซ็ตตำแหน่งปุ่มโอคาริน่า"}, (d, which) -> {
                    if (which == 0) {
                        exitOcarinaEditMode();
                        Toast.makeText(this, "บันทึกตำแหน่งปุ่มแล้ว", Toast.LENGTH_SHORT).show();
                    } else {
                        resetOcarinaLayout();
                    }
                })
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    // Shows the stamina on the Run button: percent while fine, red "Tired" when out of breath.
    private void startStaminaPolling() {
        staminaHandler.removeCallbacksAndMessages(null);
        staminaHandler.post(new Runnable() {
            @Override
            public void run() {
                if (buttonRun != null && buttonRun.getVisibility() == View.VISIBLE) {
                    int v = nativeGetStamina();
                    if (v < 0) {
                        buttonRun.setText(touchButtonImagesOn() ? "" : "Run");
                        if (buttonRun.getBackground() != null) buttonRun.getBackground().clearColorFilter();
                    } else {
                        boolean tired = v >= 1000;
                        int pct = v % 1000;
                        buttonRun.setText(touchButtonImagesOn() ? "" : (tired ? "Tired" : "Run\n" + pct + "%"));
                        if (buttonRun.getBackground() != null) {
                            if (tired) {
                                buttonRun.getBackground().setColorFilter(0xAAFF3030, PorterDuff.Mode.SRC_ATOP);
                            } else {
                                buttonRun.getBackground().clearColorFilter();
                            }
                        }
                    }
                }
                syncItemSlotsWithSetting();
                followHudItemSpots();
                syncNaviPromptTarget();
                updateMinimapTapArea();
                pollItemPageChoice();
                pushItemBoxRect();
                staminaHandler.postDelayed(this, 200);
            }
        });
    }

    // ---------------- Tap an item icon to select it ----------------

    // Default spot of the HUD's C icons (right-anchored, scaled by screen height like the game HUD).
    private void positionItemSlots() {
        if (overlayView == null || overlayView.getHeight() <= 0) return;
        float h = overlayView.getHeight();
        // {distance of icon centre from the right edge, from the top} as a fraction of the screen height
        // C items, then D-pad items (default HUD spot: up, down, left, right of the D-pad icon).
        float[][] spots = {{0.3333f, 0.1315f}, {0.2407f, 0.1972f}, {0.1528f, 0.1315f},
                {0.1375f, 0.2292f}, {0.1375f, 0.3625f}, {0.2042f, 0.2958f}, {0.0708f, 0.2958f},
                {0.6037f, 0.1343f}};
        for (int i = 0; i < itemSlots.length; i++) {
            Button b = itemSlots[i];
            if (b == null) continue;
            android.view.ViewGroup.LayoutParams raw = b.getLayoutParams();
            if (raw instanceof androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) {
                androidx.constraintlayout.widget.ConstraintLayout.LayoutParams lp =
                        (androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) raw;
                int size = itemSlotSizePx(i);
                if (i == 1) {
                    lp.width = size;
                    lp.height = size;
                }
                lp.rightMargin = Math.max(0, Math.round(spots[i][0] * h - size / 2f));
                lp.topMargin = Math.max(0, Math.round(spots[i][1] * h - size / 2f));
                b.setLayoutParams(lp);
            }
        }
    }

    // Tap target on the HUD's "Navi" C-Up prompt (shown only while Navi is calling). Needs "Tap item icons".
    private void syncNaviPromptTarget() {
        if (buttonNaviPrompt == null || overlayView == null) return;
        float[] s = null;
        boolean want = !touchEditMode && !touchControlsMenuVisible && !ocarinaEditMode && !ocarinaDpadActive
                && overlayView.getHeight() > 0;
        if (want) {
            try {
                if (nativeIsItemSelectEnabled() && !isGameMenuTapActive()) {
                    s = nativeGetNaviPromptSpot();
                }
            } catch (Throwable ignored) {
            }
        }
        if (s == null || s.length < 2 || Float.isNaN(s[0]) || Float.isNaN(s[1])) {
            if (buttonNaviPrompt.getVisibility() != View.GONE) buttonNaviPrompt.setVisibility(View.GONE);
            return;
        }
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        int size = dpToPixels(64);
        android.view.ViewGroup.LayoutParams raw = buttonNaviPrompt.getLayoutParams();
        if (raw instanceof androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) {
            androidx.constraintlayout.widget.ConstraintLayout.LayoutParams lp =
                    (androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) raw;
            int right = Math.max(0, Math.round(w - (w / 2f + s[0] * h) - size / 2f));
            int top = Math.max(0, Math.round(s[1] * h - size / 2f));
            if (lp.rightMargin != right || lp.topMargin != top) {
                lp.rightMargin = right;
                lp.topMargin = top;
                buttonNaviPrompt.setLayoutParams(lp);
            }
        }
        if (buttonNaviPrompt.getVisibility() != View.VISIBLE) buttonNaviPrompt.setVisibility(View.VISIBLE);
    }

    // Moves the item tap targets onto the icons where the game's HUD currently draws them (HUD position settings).
    private void followHudItemSpots() {
        if (overlayView == null || touchEditMode || overlayView.getHeight() <= 0) return;
        boolean follow;
        try {
            follow = nativeIsItemFollowHud();
        } catch (Throwable t) {
            return;
        }
        if (!follow) {
            if (itemSlotsWereFollowing) {
                // Option turned off: back to the default spots plus the positions the user moved them to
                itemSlotsWereFollowing = false;
                positionItemSlots();
                applySavedButtonPositions();
            }
            return;
        }
        itemSlotsWereFollowing = true;
        float[] s;
        try {
            s = nativeGetItemSpots();
        } catch (Throwable t) {
            return;
        }
        if (s == null || s.length < 16) return;
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        for (int i = 0; i < itemSlots.length; i++) {
            Button b = itemSlots[i];
            float hx = s[i * 2];
            float hy = s[i * 2 + 1];
            if (b == null || Float.isNaN(hx) || Float.isNaN(hy)) continue;
            // Item box: the box stays where the user put it and the game draws the item there instead
            if (i == 1 && itemBoxWasActive) continue;
            android.view.ViewGroup.LayoutParams raw = b.getLayoutParams();
            if (!(raw instanceof androidx.constraintlayout.widget.ConstraintLayout.LayoutParams)) continue;
            androidx.constraintlayout.widget.ConstraintLayout.LayoutParams lp =
                    (androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) raw;
            int size = itemSlotSizePx(i);
            float cx = w / 2f + hx * h;
            float cy = hy * h;
            int right = Math.max(0, Math.round(w - cx - size / 2f));
            int top = Math.max(0, Math.round(cy - size / 2f));
            boolean resize = i == 1 && (lp.width != size || lp.height != size);
            if (lp.rightMargin != right || lp.topMargin != top || resize
                    || b.getTranslationX() != 0f || b.getTranslationY() != 0f) {
                if (i == 1) {
                    lp.width = size;
                    lp.height = size;
                }
                lp.rightMargin = right;
                lp.topMargin = top;
                b.setTranslationX(0f);
                b.setTranslationY(0f);
                b.setLayoutParams(lp);
            }
        }
    }

    private void positionItemSlotsWhenLaidOut() {
        if (overlayView.getHeight() > 0) {
            positionItemSlots();
            return;
        }
        overlayView.getViewTreeObserver().addOnGlobalLayoutListener(
                new ViewTreeObserver.OnGlobalLayoutListener() {
                    @Override
                    public void onGlobalLayout() {
                        if (overlayView.getHeight() == 0) return;
                        overlayView.getViewTreeObserver().removeOnGlobalLayoutListener(this);
                        positionItemSlots();
                    }
                });
    }

    private void attachItemSlotListeners() {
        if (touchEditMode) {
            return;
        }
        for (int i = 0; i < itemSlots.length; i++) {
            final int slot = i;
            Button b = itemSlots[i];
            if (b == null) continue;
            // While a game menu / the pause menu is open, forward taps to the game menus instead of selecting an item
            // (these transparent buttons sit right over the HUD's C / D-pad icons).
            b.setOnTouchListener((v, event) -> {
                if (isGameMenuTapActive()) {
                    handleGameMenuTap(event);
                    return true;
                }
                // Single item slot: swipe left / right on the one visible icon to change the item, tap to select.
                if (slot == 1 && singleItemUiActive()) {
                    switch (event.getActionMasked()) {
                        case MotionEvent.ACTION_DOWN:
                            singleSwipeDownX = event.getRawX();
                            singleSwipeDownY = event.getRawY();
                            singleSwiped = false;
                            startBoxHoldTimer(v, event);
                            return true;
                        case MotionEvent.ACTION_MOVE: {
                            if (boxUseActive) {
                                // holding to use the item: dragging turns the aim (same as the Use / A button)
                                float rx = event.getRawX();
                                float ry = event.getRawY();
                                float stepX = rx - boxUseLastX;
                                float stepY = ry - boxUseLastY;
                                boxUseLastX = rx;
                                boxUseLastY = ry;
                                if (mIsAiming && !nativeIsGamePaused()) {
                                    final float density = getResources().getDisplayMetrics().density;
                                    nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                            stepY / density * CAMERA_DRAG_GAIN);
                                }
                                return true;
                            }
                            if (Math.hypot(event.getRawX() - singleSwipeDownX,
                                    event.getRawY() - singleSwipeDownY) > dpToPixels(16)) {
                                cancelBoxHoldTimer(v);
                            }
                            float dx = event.getRawX() - singleSwipeDownX;
                            float dy = event.getRawY() - singleSwipeDownY;
                            if (Math.abs(dx) > dpToPixels(32) && Math.abs(dx) > Math.abs(dy)) {
                                cycleSingleItem(dx < 0 ? 1 : -1);
                                // restart from here so one long drag can step through several items
                                singleSwipeDownX = event.getRawX();
                                singleSwipeDownY = event.getRawY();
                                singleSwiped = true;
                            }
                            return true;
                        }
                        case MotionEvent.ACTION_UP:
                            cancelBoxHoldTimer(v);
                            if (boxUseActive) {
                                endBoxUse(v);
                                return true;
                            }
                            if (!singleSwiped && Math.hypot(event.getRawX() - singleSwipeDownX,
                                    event.getRawY() - singleSwipeDownY) < dpToPixels(16)) {
                                if (itemBoxUiActive()) {
                                    // Item box: bottom strip = deselect, left side = previous item, right side = next
                                    // item, middle = list page
                                    float fx = v.getWidth() > 0 ? event.getX() / v.getWidth() : 0.5f;
                                    float fy = v.getHeight() > 0 ? event.getY() / v.getHeight() : 0.5f;
                                    if (fy > 0.70f) {
                                        // bottom strip: toggle - select the shown item, or deselect if already selected
                                        boolean changed = false;
                                        if (selectedItemSlot >= 0) {
                                            selectItemSlot(-1);
                                            changed = true;
                                        } else {
                                            int shown = -1;
                                            try {
                                                shown = nativeGetSingleItemSlot();
                                            } catch (Throwable t) {
                                                shown = -1;
                                            }
                                            if (shown >= 0) {
                                                selectItemSlot(shown);
                                                changed = true;
                                            }
                                        }
                                        if (changed && overlayView != null) {
                                            overlayView.performHapticFeedback(
                                                    android.view.HapticFeedbackConstants.CLOCK_TICK);
                                        }
                                    } else if (fx < 0.34f) {
                                        cycleSingleItem(-1);
                                    } else if (fx > 0.66f) {
                                        cycleSingleItem(1);
                                    } else {
                                        openItemPage();
                                    }
                                } else {
                                    v.performClick();
                                }
                            }
                            return true;
                        case MotionEvent.ACTION_CANCEL:
                            cancelBoxHoldTimer(v);
                            if (boxUseActive) {
                                endBoxUse(v);
                            }
                            return true;
                        default:
                            return true;
                    }
                }
                return false;
            });
            b.setOnClickListener(v -> {
                if (slot != 7 && singleItemUiActive()) {
                    int cur;
                    try {
                        cur = nativeGetSingleItemSlot();
                    } catch (Throwable t) {
                        return;
                    }
                    if (cur >= 0) selectItemSlot(selectedItemSlot == cur ? -1 : cur);
                } else {
                    selectItemSlot(selectedItemSlot == slot ? -1 : slot);
                }
            });
        }
    }

    // THAI: item box long press. While an item is selected, holding the item box uses it (hold to aim, release to fire).
    private boolean boxUseActive = false;
    private float boxUseLastX, boxUseLastY;
    private Runnable boxHoldRunnable;

    private void startBoxHoldTimer(final View v, MotionEvent e) {
        cancelBoxHoldTimer(v);
        boxUseLastX = e.getRawX();
        boxUseLastY = e.getRawY();
        if (!itemBoxUiActive() || selectedItemSlot < 0) return;
        boxHoldRunnable = () -> {
            boxHoldRunnable = null;
            if (!itemBoxUiActive() || selectedItemSlot < 0) return;
            boxUseActive = true;
            singleSwiped = true; // no tap action when the finger lifts
            nativeSetItemBoxUseHeld(true);
            v.setPressed(true);
            v.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS);
        };
        v.postDelayed(boxHoldRunnable, 350);
    }

    private void cancelBoxHoldTimer(View v) {
        if (boxHoldRunnable != null) {
            v.removeCallbacks(boxHoldRunnable);
            boxHoldRunnable = null;
        }
    }

    private void endBoxUse(View v) {
        boxUseActive = false;
        nativeSetItemBoxUseHeld(false);
        v.setPressed(false);
    }

    private void selectItemSlot(int slot) {
        selectedItemSlot = slot;
        itemSelectActive = slot >= 0;
        setItemButtonHeld(false);
        nativeSetSelectedItem(slot);
        refreshItemSlotVisuals();
    }

    private float singleSwipeDownX, singleSwipeDownY;
    private boolean singleSwiped;

    // True while the single item slot mode is on (and the pause menu is closed): only the C-down tap area is used.
    private boolean singleItemUiActive() {
        try {
            return nativeIsSingleItemMode() && !nativeIsGamePaused();
        } catch (Throwable t) {
            return false;
        }
    }

    // True while the item box mode is on (and the pause menu is closed).
    private boolean itemBoxUiActive() {
        try {
            return nativeIsItemBoxMode() && !nativeIsGamePaused();
        } catch (Throwable t) {
            return false;
        }
    }

    private boolean itemBoxWasActive = false;

    // Item box: the middle tap opens the list page (the game pauses itself).
    private void openItemPage() {
        try {
            if (nativeOpenItemPage() && overlayView != null) {
                overlayView.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
            }
        } catch (Throwable ignored) {
        }
    }

    // What was picked on the list page: select that item (or deselect), so the ring and A follow.
    private void pollItemPageChoice() {
        int c;
        try {
            c = nativeConsumeItemPageChoice();
        } catch (Throwable ignored) {
            return;
        }
        if (c == -2) return;
        selectItemSlot(c >= 0 && c <= 6 ? c : -1);
    }

    // Tells the game where the item box is drawn on screen (position + size from the layout editor), so the item icon
    // is drawn inside it at the box's size. Uses the view's real on-screen rect (translation and scale included).
    private float lastBoxHx = Float.NaN, lastBoxHy = Float.NaN, lastBoxHs = Float.NaN;

    private void pushItemBoxRect() {
        Button b = itemSlots[1];
        if (b == null || overlayView == null || !itemBoxWasActive) return;
        float h = overlayView.getHeight();
        float w = overlayView.getWidth();
        if (h <= 0 || w <= 0 || b.getWidth() <= 0) return;
        // the box grows / shrinks around its own centre (its size can change after the pivot was set)
        if (b.getPivotX() != b.getWidth() / 2f) b.setPivotX(b.getWidth() / 2f);
        if (b.getPivotY() != b.getHeight() / 2f) b.setPivotY(b.getHeight() / 2f);
        float cx = b.getX() + b.getWidth() / 2f;
        float cy = b.getY() + b.getHeight() / 2f;
        float side = Math.min(b.getWidth() * b.getScaleX(), b.getHeight() * b.getScaleY());
        float hx = (cx - w / 2f) / h;
        float hy = cy / h;
        float hs = side / h;
        if (hx == lastBoxHx && hy == lastBoxHy && hs == lastBoxHs) return;
        lastBoxHx = hx;
        lastBoxHy = hy;
        lastBoxHs = hs;
        try {
            nativeSetItemBoxRect(hx, hy, hs);
        } catch (Throwable ignored) {
        }
    }

    // Item box tap area is bigger than the normal item tap areas.
    private int itemSlotSizePx(int i) {
        if (i == 1 && itemBoxWasActive) return dpToPixels(76);
        return (i < 3 || i == 7) ? dpToPixels(56) : dpToPixels(48);
    }

    // Swipe on the single item icon: dir > 0 next item, dir < 0 previous. The new item is selected straight away.
    private void cycleSingleItem(int dir) {
        int n;
        try {
            n = nativeCycleItem(dir);
        } catch (Throwable t) {
            return;
        }
        if (n >= 0) {
            selectItemSlot(n);
            if (overlayView != null) {
                overlayView.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
            }
        }
    }

    // Transparent normally, a yellow ring on the selected icon, a dashed outline while editing the layout.
    private void refreshItemSlotVisuals() {
        for (int i = 0; i < itemSlots.length; i++) {
            Button b = itemSlots[i];
            if (b == null) continue;
            android.graphics.drawable.GradientDrawable ring = null;
            if (i == 1 && itemBoxWasActive) {
                // Item box: a rounded square frame (yellow while an item is selected, dashed while editing the layout)
                boolean sel = selectedItemSlot >= 0 && selectedItemSlot <= 6;
                ring = new android.graphics.drawable.GradientDrawable();
                ring.setShape(android.graphics.drawable.GradientDrawable.RECTANGLE);
                ring.setCornerRadius(dpToPixels(14));
                ring.setColor(0x33000000);
                if (touchEditMode) {
                    ring.setStroke(dpToPixels(2), 0xCCFFFFFF, dpToPixels(6), dpToPixels(4));
                } else {
                    ring.setStroke(dpToPixels(sel ? 3 : 2), sel ? 0xFFFFD84A : 0xAAFFFFFF);
                }
            } else if (touchEditMode) {
                ring = new android.graphics.drawable.GradientDrawable();
                ring.setShape(android.graphics.drawable.GradientDrawable.OVAL);
                ring.setStroke(dpToPixels(2), 0xCCFFFFFF, dpToPixels(6), dpToPixels(4));
            } else if (i == selectedItemSlot
                    || (i == 1 && selectedItemSlot >= 0 && selectedItemSlot <= 6 && singleItemUiActive())) {
                ring = new android.graphics.drawable.GradientDrawable();
                ring.setShape(android.graphics.drawable.GradientDrawable.OVAL);
                ring.setStroke(dpToPixels(3), 0xFFFFD84A);
            }
            b.setBackground(ring);
        }
    }

    // Puts the minimap tap area exactly over the minimap (wherever the player moved it), or hides it when there is
    // no minimap to tap (menus, pause, scenes without one, editing the layout).
    private void updateMinimapTapArea() {
        if (buttonMinimapTap == null || overlayView == null) return;
        float[] r = null;
        if (!touchEditMode && !ocarinaEditMode && !ocarinaDpadActive && !touchControlsMenuVisible
                && overlayView.getWidth() > 0) {
            try {
                r = nativeGetMinimapRect();
            } catch (Throwable ignored) {
            }
        }
        if (r == null || r.length < 5 || r[0] < 0.5f || r[3] <= 0f || r[4] <= 0f) {
            if (buttonMinimapTap.getVisibility() != View.GONE) buttonMinimapTap.setVisibility(View.GONE);
            return;
        }
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        int left = Math.round(r[1] * w);
        int top = Math.round(r[2] * h);
        int bw = Math.max(dpToPixels(24), Math.round(r[3] * w));
        int bh = Math.max(dpToPixels(24), Math.round(r[4] * h));
        android.view.ViewGroup.LayoutParams raw = buttonMinimapTap.getLayoutParams();
        if (raw instanceof androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) {
            androidx.constraintlayout.widget.ConstraintLayout.LayoutParams lp =
                    (androidx.constraintlayout.widget.ConstraintLayout.LayoutParams) raw;
            if (lp.leftMargin != left || lp.topMargin != top || lp.width != bw || lp.height != bh) {
                lp.leftMargin = left;
                lp.topMargin = top;
                lp.width = bw;
                lp.height = bh;
                buttonMinimapTap.setLayoutParams(lp);
            }
        }
        if (buttonMinimapTap.getVisibility() != View.VISIBLE) buttonMinimapTap.setVisibility(View.VISIBLE);
    }

    // Slots only exist while the "Tap item icons" option is on (or while editing the layout).
    private void syncItemSlotsWithSetting() {
        syncUseItemButton();
        // While the settings menu is open the tap targets must not catch the taps meant for the menu
        if (touchControlsMenuVisible && !touchEditMode) {
            for (Button b : itemSlots) {
                if (b != null) b.setVisibility(View.GONE);
            }
            return;
        }
        if (ocarinaEditMode || ocarinaDpadActive) {
            for (Button b : itemSlots) {
                if (b != null) b.setVisibility(View.GONE);
            }
            return;
        }
        boolean enabled = nativeIsItemSelectEnabled();
        if (!enabled && selectedItemSlot >= 0) {
            selectItemSlot(-1);
        }
        boolean boxNow = itemBoxUiActive();
        if (boxNow != itemBoxWasActive) {
            // item box turned on / off: resize the tap area and redraw its frame
            itemBoxWasActive = boxNow;
            positionItemSlots();
            applySavedButtonPositions();
            refreshItemSlotVisuals();
            if (boxNow && itemSlots[1] != null) {
                lastBoxHx = Float.NaN; // force a resend after the new size is laid out
                itemSlots[1].post(this::pushItemBoxRect);
            }
        }
        boolean dpad = nativeIsDpadEquipsEnabled();
        boolean single = singleItemUiActive();
        for (int i = 0; i < itemSlots.length; i++) {
            Button b = itemSlots[i];
            if (b != null) {
                boolean show = (i < 3 || i == 7 || dpad) && enabled;
                if (single && i != 1 && i != 7) show = false;
                b.setVisibility(show || touchEditMode ? View.VISIBLE : View.GONE);
            }
        }
    }

    // Navi button: C-up (talk to Navi / first-person look).
    private void addCUpTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener((v, event) -> {
            switch (event.getAction()) {
                case MotionEvent.ACTION_DOWN:
                    naviPressTime = System.currentTimeMillis();
                    nativeTouchCUp(true);
                    setTouchButtonPressed(button, true);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    nativeTouchCUp(false);
                    setTouchButtonPressed(button, false);
                    return true;
            }
            return false;
        });
    }

    // ---------------- ZL / ZR: hold, drag, and the trigger stays pressed ----------------

    private boolean isTriggerLocked(int axis) {
        return axis == ControllerButtons.AXIS_LT ? zHoldOn : zrHoldOn;
    }

    private void setTriggerLock(int axis, boolean on) {
        if (axis == ControllerButtons.AXIS_LT) {
            zHoldOn = on;
        } else {
            zrHoldOn = on;
        }
        setButton(axis, on);
        refreshTriggerLockVisuals();
    }

    private void tintLockedButton(Button b, boolean locked) {
        if (b == null || b.getBackground() == null) return;
        if (locked) {
            b.getBackground().setColorFilter(0xAAFFD84A, PorterDuff.Mode.SRC_ATOP);
        } else {
            b.getBackground().clearColorFilter();
        }
    }

    private void refreshTriggerLockVisuals() {
        tintLockedButton(buttonZL, zHoldOn);
        tintLockedButton(buttonZR, zrHoldOn);
        refreshZHoldVisual();
    }

    // Press and hold: the trigger is pressed as usual. Keep holding for a moment, then drag in any direction
    // and it locks, staying pressed after you let go. Press the button again to release it.
    private void addTriggerLockTouchListener(Button button, int axis) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener(new View.OnTouchListener() {
            private float downX, downY;
            private long downTime;
            private boolean ignoreThisTouch = false;
            private boolean lockedThisTouch = false;

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                switch (event.getAction()) {
                    case MotionEvent.ACTION_DOWN:
                        downX = event.getRawX();
                        downY = event.getRawY();
                        downTime = android.os.SystemClock.uptimeMillis();
                        ignoreThisTouch = false;
                        lockedThisTouch = false;
                        if (isTriggerLocked(axis)) {
                            // Pressing it again while locked releases it
                            setTriggerLock(axis, false);
                            ignoreThisTouch = true;
                            return true;
                        }
                        setButton(axis, true);
                        setTouchButtonPressed(button, true);
                        return true;
                    case MotionEvent.ACTION_MOVE: {
                        if (ignoreThisTouch || lockedThisTouch) {
                            return true;
                        }
                        if (android.os.SystemClock.uptimeMillis() - downTime >= TRIGGER_LOCK_HOLD_MS) {
                            float dx = event.getRawX() - downX;
                            float dy = event.getRawY() - downY;
                            if (Math.hypot(dx, dy) >= dpToPixels(TRIGGER_LOCK_DRAG_DP)) {
                                lockedThisTouch = true;
                                setTriggerLock(axis, true);
                                button.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS);
                            }
                        }
                        return true;
                    }
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        if (!ignoreThisTouch && !lockedThisTouch && !isTriggerLocked(axis)) {
                            setButton(axis, false);
                        }
                        setTouchButtonPressed(button, false);
                        return true;
                }
                return false;
            }
        });
        refreshTriggerLockVisuals();
    }

    // A quick tap on the screen asks the game to lock on to the target under the finger.
    private void sendTapLockOn(View area, float x, float y) {
        final long now = System.currentTimeMillis();
        boolean isTap = !tapMoved && (now - tapDownTime) < 400 && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, x, y);
        }
    }

    // Same for a tap on the left half of the screen (where the floating stick is).
    private void sendLeftTapLockOn(View area, MotionEvent event) {
        final int idx = event.getActionIndex();
        if (event.getPointerId(idx) != leftTapPointerId) {
            return;
        }
        leftTapPointerId = MotionEvent.INVALID_POINTER_ID;
        final long now = System.currentTimeMillis();
        boolean isTap = !leftTapMoved && (now - leftTapDownTime) < 400 && !ocarinaDpadActive
                && !nativeIsGamePaused();
        if (isTap) {
            sendTapLockOnAt(area, event.getX(idx), event.getY(idx));
        }
    }

    // x, y are inside 'area'; the game wants them as fractions of the whole screen.
    private void sendTapLockOnAt(View area, float x, float y) {
        if (overlayView == null || overlayView.getWidth() <= 0 || overlayView.getHeight() <= 0) {
            return;
        }
        int[] areaLoc = new int[2];
        int[] overlayLoc = new int[2];
        area.getLocationOnScreen(areaLoc);
        overlayView.getLocationOnScreen(overlayLoc);
        float w = overlayView.getWidth();
        float h = overlayView.getHeight();
        nativeTouchLockOn((areaLoc[0] + x - overlayLoc[0]) / w, (areaLoc[1] + y - overlayLoc[1]) / h, w / h);
        pollLockHaptic(8);
    }

    // A quick flick on the right side while locked on switches to the next target in that direction.
    private void sendSwipeSwitchTarget(float dx, float dy) {
        final long now = System.currentTimeMillis();
        if (!tapMoved || (now - tapDownTime) > 260 || mIsAiming || nativeIsGamePaused()) {
            return;
        }
        if (Math.hypot(dx, dy) < dpToPixels(48)) {
            return;
        }
        if (overlayView == null || overlayView.getHeight() <= 0) {
            return;
        }
        nativeTouchSwitchTarget(dx, dy, (float) overlayView.getWidth() / overlayView.getHeight());
        pollLockHaptic(8);
    }

    // Short buzz when a tap locked on to a target (the game decides; the menu has an on/off switch).
    private void pollLockHaptic(final int triesLeft) {
        if (overlayView == null) {
            return;
        }
        overlayView.postDelayed(() -> {
            if (nativeConsumeLockResult() == 1) {
                vibrateLockOn();
            } else if (triesLeft > 1) {
                pollLockHaptic(triesLeft - 1);
            }
        }, 40);
    }

    private void vibrateLockOn() {
        Vibrator sv = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (sv == null || !sv.hasVibrator()) {
            return;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            sv.vibrate(VibrationEffect.createOneShot(30, VibrationEffect.DEFAULT_AMPLITUDE));
        } else {
            sv.vibrate(30);
        }
    }

    // Two quick taps on the right side of the screen turn the camera to the way the player is facing.
    private void registerRightTap(float x, float y) {
        final long now = System.currentTimeMillis();
        boolean isTap = !tapMoved && (now - tapDownTime) < 250 && !mIsAiming && !nativeIsGamePaused();
        if (!isTap) {
            lastTapTime = 0;
            return;
        }
        if (lastTapTime > 0 && now - lastTapTime < 350
                && Math.hypot(x - lastTapX, y - lastTapY) < dpToPixels(80)) {
            nativeRecenterCamera();
            lastTapTime = 0;
        } else {
            lastTapTime = now;
            lastTapX = x;
            lastTapY = y;
        }
    }

    // Use Item: press / hold / release the selected item's button (A keeps its own job).
    private void addUseItemTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener(new View.OnTouchListener() {
            // THAI: last finger position, to turn the aim by dragging the finger that holds Use (same as the A button)
            private float useLastRawX, useLastRawY;

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                final int action = event.getActionMasked();
                if (action == MotionEvent.ACTION_DOWN) {
                    useLastRawX = event.getRawX();
                    useLastRawY = event.getRawY();
                } else if (action == MotionEvent.ACTION_MOVE) {
                    float rx = event.getRawX();
                    float ry = event.getRawY();
                    float stepX = rx - useLastRawX;
                    float stepY = ry - useLastRawY;
                    useLastRawX = rx;
                    useLastRawY = ry;
                    if (mIsAiming && !nativeIsGamePaused()) {
                        final float density = getResources().getDisplayMetrics().density;
                        nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                stepY / density * CAMERA_DRAG_GAIN);
                    }
                    return true;
                }
                if (nativeIsUseItemToggleMode()) {
                    // Toggle mode: each tap switches A between "uses the selected item only" and normal A.
                    if (action == MotionEvent.ACTION_DOWN) {
                        v.setPressed(nativeToggleUseItemMode());
                    }
                    return true;
                }
                switch (action) {
                    case MotionEvent.ACTION_DOWN:
                        nativeSetUseItemHeld(true);
                        v.setPressed(true);
                        break;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        nativeSetUseItemHeld(false);
                        v.setPressed(false);
                        break;
                }
                return true;
            }
        });
    }

    private void syncUseItemButton() {
        if (buttonUseItem == null) {
            return;
        }
        boolean show = !ocarinaEditMode && !ocarinaDpadActive && nativeIsUseItemButtonEnabled();
        if (!show && buttonUseItem.getVisibility() == View.VISIBLE) {
            nativeSetUseItemHeld(false);
            buttonUseItem.setPressed(false);
        }
        if (show && nativeIsUseItemToggleMode()) {
            buttonUseItem.setPressed(nativeGetUseItemToggleOn());
        }
        buttonUseItem.setVisibility(show || touchEditMode ? View.VISIBLE : View.GONE);
        applyUseItemOpacity();
    }

    // Z Hold: tap once to keep Z pressed, tap again to let go.
    private void addZHoldToggleListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener(null);
        button.setOnClickListener(v -> setZHold(!zHoldOn));
        refreshZHoldVisual();
    }

    private void setZHold(boolean on) {
        setTriggerLock(ControllerButtons.AXIS_LT, on);
    }

    private void refreshZHoldVisual() {
        if (buttonZHold == null) return;
        buttonZHold.setText(zHoldOn ? "Z ON" : "Z Hold");
        if (buttonZHold.getBackground() != null) {
            if (zHoldOn) {
                buttonZHold.getBackground().setColorFilter(0xAAFFD84A, PorterDuff.Mode.SRC_ATOP);
            } else {
                buttonZHold.getBackground().clearColorFilter();
            }
        }
    }

    private void addJumpTouchListener(Button button) {
        if (touchEditMode || button == null) {
            return;
        }
        button.setOnTouchListener((v, event) -> {
            switch (event.getAction()) {
                case MotionEvent.ACTION_DOWN:
                    nativeTouchJump(true);
                    setTouchButtonPressed(button, true);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    nativeTouchJump(false);
                    setTouchButtonPressed(button, false);
                    return true;
            }
            return false;
        });
    }

    // Function to set a touch listener for each button
    private void addTouchListener(Button button, int buttonNum) {
        if (touchEditMode) {
            return; // drag listeners are attached while editing; restored on exit
        }
        // dir>=4: face button nav keys (4=A/select, 5=B/back). -1 = no nav injection.
        int navDir = (buttonNum == ControllerButtons.BUTTON_A) ? 4
                   : (buttonNum == ControllerButtons.BUTTON_B) ? 5 : -1;
        button.setOnTouchListener(new View.OnTouchListener() {
            // Last finger position, to aim by dragging the same finger that holds A (selected item).
            private float lastRawX, lastRawY;

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                switch (event.getAction()) {
                    case MotionEvent.ACTION_DOWN:
                        lastRawX = event.getRawX();
                        lastRawY = event.getRawY();

                        setButton(buttonNum, true);
                        if (navDir >= 0) nativeMenuNavKey(navDir, true);
                        setTouchButtonPressed(button, true);
                        return true;
                    case MotionEvent.ACTION_MOVE: {
                        // Shooting gallery: hold the aim button (B, or A by setting) and drag to turn the aim.
                        final int galleryBtn = mIsAiming ? nativeGetGalleryAimButton() : -1;
                        final boolean galleryAim =
                                (galleryBtn == 0 && buttonNum == ControllerButtons.BUTTON_B)
                                || (galleryBtn == 1 && buttonNum == ControllerButtons.BUTTON_A);
                        if (buttonNum != ControllerButtons.BUTTON_A && !galleryAim) {
                            return false;
                        }
                        float rx = event.getRawX();
                        float ry = event.getRawY();
                        float stepX = rx - lastRawX;
                        float stepY = ry - lastRawY;
                        lastRawX = rx;
                        lastRawY = ry;
                        // Hold A (with an item selected) and drag the same finger to turn the aim.
                        if ((itemSelectActive || galleryAim) && mIsAiming && !nativeIsGamePaused()) {
                            final float density = getResources().getDisplayMetrics().density;
                            nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                    stepY / density * CAMERA_DRAG_GAIN);
                        }
                        return true;
                    }
                    case MotionEvent.ACTION_UP:
                        if (!(buttonNum == ControllerButtons.AXIS_LT && zHoldOn)) setButton(buttonNum, false);
                        if (navDir >= 0) nativeMenuNavKey(navDir, false);
                        setTouchButtonPressed(button, false);
                        return true;
                    case MotionEvent.ACTION_CANCEL:
                        if (!(buttonNum == ControllerButtons.AXIS_LT && zHoldOn)) setButton(buttonNum, false);
                        if (navDir >= 0) nativeMenuNavKey(navDir, false);
                        setTouchButtonPressed(button, false);
                        return true;
                }
                return false;
            }
        });
    }

    private void setupCButtons(Button button, int dpadButton) {
        button.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent event) {
                switch (event.getAction()) {
                    case MotionEvent.ACTION_DOWN:
                        setButton(dpadButton, true);
                        nativeMenuNavKey(dpadButton - ControllerButtons.BUTTON_DPAD_UP, true);
                        setTouchButtonPressed(button, true);
                        return true;
                    case MotionEvent.ACTION_UP:
                        setButton(dpadButton, false);
                        nativeMenuNavKey(dpadButton - ControllerButtons.BUTTON_DPAD_UP, false);
                        setTouchButtonPressed(button, false);
                        return true;
                    case MotionEvent.ACTION_CANCEL:
                        setButton(dpadButton, false);
                        nativeMenuNavKey(dpadButton - ControllerButtons.BUTTON_DPAD_UP, false);
                        setTouchButtonPressed(button, false);
                        return true;
                }
                return false;
            }
        });
    }


    // THAI: while a game menu that understands taps is on screen (file select, name entry), a quick tap is sent to the
    // game as a screen position instead of moving the stick or camera. Returns true when the event was consumed.
    private float menuTapDownX, menuTapDownY;
    private long menuTapDownTime;
    private boolean menuTapMoved;
    // The left stick only starts after the finger has dragged; a plain tap in a menu never moves it.
    private boolean leftStickEngaged = true;
    // A quick tap on the left half locks on to a target (the stick only moves if the finger drags).
    private int leftTapPointerId = MotionEvent.INVALID_POINTER_ID;
    private float leftTapDownX, leftTapDownY;
    private long leftTapDownTime;
    private boolean leftTapMoved;

    private boolean isGameMenuTapActive() {
        return nativeIsMenuTouchMode() || nativeIsPauseTapMode();
    }

    private boolean handleGameMenuTap(MotionEvent event) {
        if (overlayView == null) {
            return false;
        }
        // Taps are forwarded to the game in every menu, but the touch controls keep working (analog stays usable).
        final boolean consume = false;
        if (!isGameMenuTapActive()) {
            return false;
        }
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                menuTapDownX = event.getRawX();
                menuTapDownY = event.getRawY();
                menuTapDownTime = System.currentTimeMillis();
                menuTapMoved = false;
                return consume;
            case MotionEvent.ACTION_MOVE:
                if (Math.hypot(event.getRawX() - menuTapDownX, event.getRawY() - menuTapDownY) > dpToPixels(24)) {
                    menuTapMoved = true;
                }
                return consume;
            case MotionEvent.ACTION_UP: {
                boolean isTap = !menuTapMoved && (System.currentTimeMillis() - menuTapDownTime) < 600;
                if (isTap && overlayView.getWidth() > 0 && overlayView.getHeight() > 0) {
                    int[] loc = new int[2];
                    overlayView.getLocationOnScreen(loc);
                    float w = overlayView.getWidth();
                    float h = overlayView.getHeight();
                    nativeTouchMenuTap((event.getRawX() - loc[0]) / w, (event.getRawY() - loc[1]) / h, w / h);
                }
                return consume;
            }
            default:
                return consume;
        }
    }

    boolean TouchAreaEnabled = true;

    void DisableTouchArea(){
        TouchAreaEnabled = false;
        resetLeftStick();
        resetRightTouch();
    }
    void EnableTouchArea(){
        TouchAreaEnabled = true;
        applyTouchLeftStickMode();
    }

    void SetToggleButtonVisible(boolean visible) {
        runOnUiThread(() -> {
            preferences.edit().putBoolean("toggleButtonVisible", visible).apply();
            applyTouchControlsVisibility();
        });
    }

    private void centerLeftKnob() {
        leftJoystickKnob.setX(leftJoystick.getWidth() / 2.0f - leftJoystickKnob.getWidth() / 2.0f);
        leftJoystickKnob.setY(leftJoystick.getHeight() / 2.0f - leftJoystickKnob.getHeight() / 2.0f);
    }

    // Release the stick: axes to 0, knob back to the centre of the ring.
    private void releaseLeftStick() {
        leftStickPointerId = MotionEvent.INVALID_POINTER_ID;
        setAxis(ControllerButtons.AXIS_LX, (short) 0);
        setAxis(ControllerButtons.AXIS_LY, (short) 0);
        centerLeftKnob();
        if (preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true)) {
            leftJoystick.setVisibility(View.INVISIBLE);
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // A finger on the stick / camera area while A, B, X or Y is held.
    // The face-button cluster covers the whole screen, so while one of its buttons is held it is already a touch
    // target and Android gives it every later finger, even one that lands outside the buttons: that finger never
    // reached the stick area underneath. Here such a finger is passed on to the stick or camera area by hand.
    // ---------------------------------------------------------------------------------------------------------
    private final android.util.SparseArray<View> routedPointerAreas = new android.util.SparseArray<>(); // pointer id -> area
    private final android.util.SparseBooleanArray facePointers = new android.util.SparseBooleanArray(); // fingers on A/B/X/Y
    private long routedDownTime;

    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        if (overlayView == null || !TouchAreaEnabled || touchEditMode || overlayView.getVisibility() != View.VISIBLE) {
            if (routedPointerAreas.size() > 0 || facePointers.size() > 0) {
                routedPointerAreas.clear();
                facePointers.clear();
            }
            return super.dispatchTouchEvent(ev);
        }
        final int action = ev.getActionMasked();
        final int actionIndex = ev.getActionIndex();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                if (action == MotionEvent.ACTION_DOWN) {
                    routedPointerAreas.clear();
                    facePointers.clear();
                }
                final int id = ev.getPointerId(actionIndex);
                final int x = (int) ev.getX(actionIndex);
                final int y = (int) ev.getY(actionIndex);
                if (isOverButtonIn(overlayView.findViewById(R.id.action_button_cluster), x, y)) {
                    facePointers.put(id, true);
                } else if (action == MotionEvent.ACTION_POINTER_DOWN && facePointers.size() > 0
                        && !isOverButtonIn(overlayView, x, y)) {
                    View area = touchAreaAt(x, y);
                    if (area != null && routedPointerAreas.indexOfValue(area) < 0) {
                        routedPointerAreas.put(id, area);
                        routedDownTime = ev.getEventTime();
                        dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_DOWN);
                        return true; // the buttons never see this finger
                    }
                }
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                for (int i = 0; i < routedPointerAreas.size(); i++) {
                    int idx = ev.findPointerIndex(routedPointerAreas.keyAt(i));
                    if (idx >= 0) {
                        dispatchToArea(routedPointerAreas.valueAt(i), ev, idx, MotionEvent.ACTION_MOVE);
                    }
                }
                break; // the other fingers carry on as usual
            }
            case MotionEvent.ACTION_POINTER_UP: {
                final int id = ev.getPointerId(actionIndex);
                facePointers.delete(id);
                View area = routedPointerAreas.get(id);
                if (area != null) {
                    routedPointerAreas.remove(id);
                    dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_UP);
                    return true;
                }
                break;
            }
            case MotionEvent.ACTION_UP: {
                View area = routedPointerAreas.get(ev.getPointerId(actionIndex));
                if (area != null) {
                    dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_UP);
                }
                routedPointerAreas.clear();
                facePointers.clear();
                break;
            }
            case MotionEvent.ACTION_CANCEL: {
                for (int i = 0; i < routedPointerAreas.size(); i++) {
                    int idx = Math.max(0, ev.findPointerIndex(routedPointerAreas.keyAt(i)));
                    dispatchToArea(routedPointerAreas.valueAt(i), ev, idx, MotionEvent.ACTION_CANCEL);
                }
                routedPointerAreas.clear();
                facePointers.clear();
                break;
            }
            default:
                break;
        }
        return super.dispatchTouchEvent(ev);
    }

    // x, y are window coordinates, like the ones MotionEvent gives to the activity.
    private boolean isOverButtonIn(View root, int x, int y) {
        if (root == null || root.getVisibility() != View.VISIBLE) {
            return false;
        }
        if (root instanceof Button) {
            Rect r = new Rect();
            return root.getGlobalVisibleRect(r) && r.contains(x, y);
        }
        if (root instanceof android.view.ViewGroup) {
            android.view.ViewGroup group = (android.view.ViewGroup) root;
            for (int i = 0; i < group.getChildCount(); i++) {
                if (isOverButtonIn(group.getChildAt(i), x, y)) {
                    return true;
                }
            }
        }
        return false;
    }

    private View touchAreaAt(int x, int y) {
        int[] ids = { R.id.left_screen_area, R.id.right_screen_area };
        int[] loc = new int[2];
        for (int id : ids) {
            View area = overlayView.findViewById(id);
            if (area == null || area.getVisibility() != View.VISIBLE) {
                continue;
            }
            area.getLocationInWindow(loc);
            if (x >= loc[0] && x < loc[0] + area.getWidth() && y >= loc[1] && y < loc[1] + area.getHeight()) {
                return area;
            }
        }
        return null;
    }

    // Hand one finger to a touch area as if it were the only finger on the screen.
    private void dispatchToArea(View area, MotionEvent src, int pointerIndex, int action) {
        int[] loc = new int[2];
        area.getLocationInWindow(loc);
        MotionEvent e = MotionEvent.obtain(routedDownTime, src.getEventTime(), action, src.getX(pointerIndex),
                src.getY(pointerIndex), 0);
        e.offsetLocation(-loc[0], -loc[1]); // x, y become the area's own; the raw position stays the window's
        area.dispatchTouchEvent(e);
        e.recycle();
    }

    // A Button that only has a touch listener is still "clickable", and View.onTouchEvent() answers true for any
    // event it does not know. When a second finger lands outside every button (for example the stick area) while a
    // button such as A or B is held, Android hands that finger to the held button, which swallowed it, so the
    // stick never started. Making these buttons non-clickable lets the second finger fall through to the stick
    // area. Buttons that really use onClick (item slots, Z Hold, the minimap tap area) are left alone.
    private void makeTouchOnlyButtonsPassSecondFinger(View view) {
        if (view instanceof Button && !view.hasOnClickListeners()) {
            view.setClickable(false);
        }
        if (view instanceof android.view.ViewGroup) {
            android.view.ViewGroup group = (android.view.ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) {
                makeTouchOnlyButtonsPassSecondFinger(group.getChildAt(i));
            }
        }
    }

    private void setupFloatingJoystick(FrameLayout touchArea) {
        leftJoystick.post(() -> {
            leftStickDefaultX = leftJoystick.getX();
            leftStickDefaultY = leftJoystick.getY();
            leftStickFixedX = leftStickDefaultX;
            leftStickFixedY = leftStickDefaultY;
            if (preferences.contains(PREF_STICK_X) && preferences.contains(PREF_STICK_Y)) {
                leftStickFixedX = preferences.getFloat(PREF_STICK_X, leftStickFixedX);
                leftStickFixedY = preferences.getFloat(PREF_STICK_Y, leftStickFixedY);
            }
            applyTouchLeftStickMode();
        });
        touchArea.setOnTouchListener((view, event) -> {
            if (!TouchAreaEnabled || touchEditMode) {
                return false;
            }
            if (handleGameMenuTap(event)) {
                return true;
            }
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN: {
                    int actionIndex = event.getActionIndex();
                    // Ocarina D-pad mode: the D-pad replaces the stick, so touching the screen must not start it.
                    if (ocarinaDpadActive) {
                        return true;
                    }
                    // A fresh ACTION_DOWN always restarts the stick (clears any stale pointer).
                    if (event.getActionMasked() == MotionEvent.ACTION_POINTER_DOWN
                            && leftStickPointerId != MotionEvent.INVALID_POINTER_ID) {
                        return true;
                    }
                    float downX = event.getX(actionIndex);
                    float downY = event.getY(actionIndex);
                    leftTapPointerId = event.getPointerId(actionIndex);
                    leftTapDownX = downX;
                    leftTapDownY = downY;
                    leftTapDownTime = System.currentTimeMillis();
                    leftTapMoved = false;
                    boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
                    if (!floating) {
                        // Fixed stick: only start when the finger lands on the stick itself (ring + small margin)
                        float ringCx = leftJoystick.getX() + leftJoystick.getWidth() / 2.0f;
                        float ringCy = leftJoystick.getY() + leftJoystick.getHeight() / 2.0f;
                        float hitRadius = leftJoystick.getWidth() / 2.0f * getStickScale() + dpToPixels(12);
                        float dx = downX - ringCx;
                        float dy = downY - ringCy;
                        if (dx * dx + dy * dy > hitRadius * hitRadius) {
                            // Not on the stick: do not start it, but keep receiving this touch so that taps on game
                            // menus (handleGameMenuTap, which needs the finger-up event) still work.
                            return true;
                        }
                    }
                    leftStickPointerId = event.getPointerId(actionIndex);
                    if (floating) {
                        leftStickStartX = downX;
                        leftStickStartY = downY;
                        leftJoystick.setX(leftStickStartX - leftJoystick.getWidth() / 2.0f);
                        leftJoystick.setY(leftStickStartY - leftJoystick.getHeight() / 2.0f);
                    } else {
                        leftStickStartX = leftJoystick.getX() + leftJoystick.getWidth() / 2.0f;
                        leftStickStartY = leftJoystick.getY() + leftJoystick.getHeight() / 2.0f;
                    }
                    centerLeftKnob();
                    leftStickEngaged = !isGameMenuTapActive();
                    leftJoystick.setVisibility(leftStickEngaged ? View.VISIBLE : View.INVISIBLE);
                    return true;
                }
                case MotionEvent.ACTION_MOVE: {
                    int tapIdx = event.findPointerIndex(leftTapPointerId);
                    if (tapIdx >= 0 && Math.hypot(event.getX(tapIdx) - leftTapDownX, event.getY(tapIdx) - leftTapDownY)
                            > dpToPixels(12)) {
                        leftTapMoved = true;
                    }
                    int idx = event.findPointerIndex(leftStickPointerId);
                    if (idx < 0) {
                        return true;
                    }
                    if (!leftStickEngaged) {
                        if (Math.hypot(event.getX(idx) - leftStickStartX, event.getY(idx) - leftStickStartY)
                                <= dpToPixels(24)) {
                            return true;
                        }
                        leftStickEngaged = true;
                        leftJoystick.setVisibility(View.VISIBLE);
                    }
                    final float stickScale = getStickScale();
                    final float maxRadius = dpToPixels(51) * stickScale;
                    float deltaX = event.getX(idx) - leftStickStartX;
                    float deltaY = event.getY(idx) - leftStickStartY;
                    float distance = (float) Math.sqrt(deltaX * deltaX + deltaY * deltaY);
                    if (distance > maxRadius && distance > 0.0f) {
                        float scale = maxRadius / distance;
                        deltaX *= scale;
                        deltaY *= scale;
                    }
                    // Knob travel is mapped to the ring: full stick = knob touching the inside of the ring edge.
                    final float knobTravelX = Math.max(0.0f,
                            (leftJoystick.getWidth() - leftJoystickKnob.getWidth()) / 2.0f);
                    final float knobTravelY = Math.max(0.0f,
                            (leftJoystick.getHeight() - leftJoystickKnob.getHeight()) / 2.0f);
                    leftJoystickKnob.setX(leftJoystick.getWidth() / 2.0f + deltaX / maxRadius * knobTravelX -
                            leftJoystickKnob.getWidth() / 2.0f);
                    leftJoystickKnob.setY(leftJoystick.getHeight() / 2.0f + deltaY / maxRadius * knobTravelY -
                            leftJoystickKnob.getHeight() / 2.0f);
                    setAxis(ControllerButtons.AXIS_LX, (short) (deltaX / maxRadius * Short.MAX_VALUE));
                    setAxis(ControllerButtons.AXIS_LY, (short) (deltaY / maxRadius * Short.MAX_VALUE));
                    return true;
                }
                case MotionEvent.ACTION_POINTER_UP:
                    sendLeftTapLockOn(view, event);
                    if (event.getPointerId(event.getActionIndex()) == leftStickPointerId) {
                        releaseLeftStick();
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    sendLeftTapLockOn(view, event);
                    releaseLeftStick();
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    leftTapPointerId = MotionEvent.INVALID_POINTER_ID;
                    releaseLeftStick();
                    return true;
                default:
                    return true;
            }
        });
    }

    private void resetLeftStick() {
        leftStickPointerId = MotionEvent.INVALID_POINTER_ID;
        setAxis(ControllerButtons.AXIS_LX, (short) 0);
        setAxis(ControllerButtons.AXIS_LY, (short) 0);
        if (leftJoystick != null && leftJoystickKnob != null) {
            centerLeftKnob();
            boolean floating = preferences.getBoolean(PREF_TOUCH_LEFT_STICK_FLOATING, true);
            if (!touchEditMode) {
                leftJoystick.setVisibility(floating ? View.INVISIBLE : View.VISIBLE);
            }
        }
    }

    private void resetRightTouch() {
        rightStickPointerId = MotionEvent.INVALID_POINTER_ID;
        setAxis(ControllerButtons.AXIS_RX, (short) 0);
        setAxis(ControllerButtons.AXIS_RY, (short) 0);
        setCameraTouchActive(false);
        setCameraState(0, 0.0f);
        setCameraState(1, 0.0f);
        // Always release: the held flag is only ever set by this touch area, so never leave it stuck
        setItemButtonHeld(false);
    }

    private void setupLookAround(FrameLayout rightScreenArea) {
        rightScreenArea.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent event) {
                if (!TouchAreaEnabled) {
                    return false;
                }
                if (handleGameMenuTap(event)) {
                    return true;
                }

                switch (event.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                    case MotionEvent.ACTION_POINTER_DOWN: {
                        if (rightStickPointerId == MotionEvent.INVALID_POINTER_ID) {
                            int pointerIndex = event.getActionIndex();
                            rightStickPointerId = event.getPointerId(pointerIndex);
                            boolean floating = preferences.getBoolean("touchRightStickFloating", true);
                            rightStickStartX = floating ? event.getX(pointerIndex) : v.getWidth() / 2.0f;
                            rightStickStartY = floating ? event.getY(pointerIndex) : v.getHeight() * .7f;
                            rightLastX = event.getX(pointerIndex);
                            rightLastY = event.getY(pointerIndex);
                            tapDownTime = System.currentTimeMillis();
                            tapMoved = false;
                        }
                        if (mIsAiming) {
                            setCameraTouchActive(true);
                            if (!itemSelectActive && !aimFromNavi && !nativeIsTapLockOnEnabled()
                                    && nativeGetGalleryAimButton() < 0) {
                                // Without a selected item, touching the screen holds the aim and lifting fires.
                                setItemButtonPulse();
                                setItemButtonHeld(true);
                            }
                        }
                        return true;
                    }

                    case MotionEvent.ACTION_MOVE: {
                        int pointerIndex = event.findPointerIndex(rightStickPointerId);
                        if (pointerIndex >= 0) {
                            float deltaX = event.getX(pointerIndex) - rightStickStartX;
                            float deltaY = event.getY(pointerIndex) - rightStickStartY;
                            if (Math.hypot(deltaX, deltaY) > dpToPixels(12)) {
                                tapMoved = true;
                            }
                            float maxRadius = dpToPixels(51);
                            float distance = (float) Math.sqrt(deltaX * deltaX + deltaY * deltaY);
                            if (distance > maxRadius && distance > 0.0f) {
                                float scale = maxRadius / distance;
                                deltaX *= scale;
                                deltaY *= scale;
                            }

                            // How far the finger moved since the previous event (not since the first touch)
                            final float curX = event.getX(pointerIndex);
                            final float curY = event.getY(pointerIndex);
                            final float stepX = curX - rightLastX;
                            final float stepY = curY - rightLastY;
                            rightLastX = curX;
                            rightLastY = curY;

                            if (nativeIsGamePaused()) {
                                // Pause menu: act as the right stick (= C buttons) so items can be assigned.
                                setCameraTouchActive(false);
                                setCameraState(0, 0.0f);
                                setCameraState(1, 0.0f);
                                setAxis(ControllerButtons.AXIS_RX,
                                        (short) (deltaX / maxRadius * Short.MAX_VALUE));
                                setAxis(ControllerButtons.AXIS_RY,
                                        (short) (deltaY / maxRadius * Short.MAX_VALUE));
                            } else {
                                // In the game: drive the touch camera (also when not aiming). The virtual right
                                // stick is bound to the C buttons by default, so using it would fire items.
                                setAxis(ControllerButtons.AXIS_RX, (short) 0);
                                setAxis(ControllerButtons.AXIS_RY, (short) 0);
                                // The turn is exactly as far as the finger moved: it is added to a counter that the
                                // game empties every update, so it stops when the finger stops. The tiny camera
                                // state only keeps the game's own "touch camera is in use" flag switched on.
                                final float density = getResources().getDisplayMetrics().density;
                                setCameraTouchActive(true);
                                setCameraState(0, 0.001f);
                                setCameraState(1, 0.001f);
                                nativeAddCameraDelta(stepX / density * CAMERA_DRAG_GAIN,
                                        stepY / density * CAMERA_DRAG_GAIN);
                            }
                        }
                        return true;
                    }

                    case MotionEvent.ACTION_POINTER_UP:
                    case MotionEvent.ACTION_UP:
                        if (event.getPointerId(event.getActionIndex()) == rightStickPointerId) {
                            int upIndex = event.getActionIndex();
                            sendSwipeSwitchTarget(event.getX(upIndex) - rightStickStartX,
                                    event.getY(upIndex) - rightStickStartY);
                            sendTapLockOn(v, event.getX(upIndex), event.getY(upIndex));
                            registerRightTap(event.getX(upIndex), event.getY(upIndex));
                            resetRightTouch();
                        }
                        return true;
                    case MotionEvent.ACTION_CANCEL:
                        resetRightTouch();
                        return true;
                    default:
                        return true;
                }
            }
        });
    }





    // Function to set joystick movement with reset to center when not touched
    private void setupJoystick(FrameLayout joystickLayout, ImageView joystickKnob, boolean isLeft) {
        joystickLayout.post(() -> {
            // Calculate the joystick center once, before any events
            final float joystickCenterX = joystickLayout.getWidth() / 2f;
            final float joystickCenterY = joystickLayout.getHeight() / 2f;

            joystickLayout.setOnTouchListener(new View.OnTouchListener() {
                @Override
                public boolean onTouch(View v, MotionEvent event) {
                    switch (event.getAction()) {
                        case MotionEvent.ACTION_DOWN:
                        case MotionEvent.ACTION_MOVE:
                            // Calculate the joystick movement and move the knob
                            float deltaX = event.getX() - joystickCenterX;
                            float deltaY = event.getY() - joystickCenterY;

                            // Clamp the joystick movement to prevent it from going outside the area
                            float maxRadius = joystickLayout.getWidth() / 2f - joystickKnob.getWidth() / 2f;
                            float distance = (float) Math.sqrt(deltaX * deltaX + deltaY * deltaY);
                            if (distance > maxRadius) {
                                float scale = maxRadius / distance;
                                deltaX *= scale;
                                deltaY *= scale;
                            }

                            joystickKnob.setX(joystickCenterX + deltaX - joystickKnob.getWidth() / 2f);
                            joystickKnob.setY(joystickCenterY + deltaY - joystickKnob.getHeight() / 2f);

                            // Send joystick values to native C code
                            short x = (short) (deltaX / maxRadius * Short.MAX_VALUE);
                            short y = (short) (deltaY / maxRadius * Short.MAX_VALUE);

                            // Send X-axis and Y-axis values
                            setAxis(isLeft ? ControllerButtons.AXIS_LX : ControllerButtons.AXIS_RX, x); // X-axis
                            setAxis(isLeft ? ControllerButtons.AXIS_LY : ControllerButtons.AXIS_RY, y); // Y-axis
                            break;

                        case MotionEvent.ACTION_UP:
                        case MotionEvent.ACTION_CANCEL:
                            // Reset joystick knob to the center position (ensure it's placed correctly)
                            joystickKnob.setX(joystickCenterX - joystickKnob.getWidth() / 2f);
                            joystickKnob.setY(joystickCenterY - joystickKnob.getHeight() / 2f);

                            // Reset joystick values to 0 when released or canceled
                            setAxis(isLeft ? ControllerButtons.AXIS_LX : ControllerButtons.AXIS_RX, (short) 0); // X-axis
                            setAxis(isLeft ? ControllerButtons.AXIS_LY : ControllerButtons.AXIS_RY, (short) 0); // Y-axis
                            break;
                    }
                    return true;
                }
            });
        });


    }

    public void startRumble(int lowIntensity, int highIntensity) {
        int amplitude = Math.max(lowIntensity, highIntensity);
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device == null) continue;
            int sources = device.getSources();
            if ((sources & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD &&
                (sources & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) continue;
            Vibrator dv = device.getVibrator();
            if (dv != null && dv.hasVibrator()) {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                    dv.vibrate(VibrationEffect.createOneShot(RUMBLE_MAX_DURATION_MS, amplitude > 0 ? amplitude : VibrationEffect.DEFAULT_AMPLITUDE));
                } else {
                    dv.vibrate(RUMBLE_MAX_DURATION_MS);
                }
                return;
            }
        }
        Vibrator sv = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (sv != null && sv.hasVibrator()) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                sv.vibrate(VibrationEffect.createOneShot(RUMBLE_MAX_DURATION_MS, amplitude > 0 ? amplitude : VibrationEffect.DEFAULT_AMPLITUDE));
            } else {
                sv.vibrate(RUMBLE_MAX_DURATION_MS);
            }
        }
    }

    public void stopRumble() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device == null) continue;
            int sources = device.getSources();
            if ((sources & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD &&
                (sources & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) continue;
            Vibrator dv = device.getVibrator();
            if (dv != null && dv.hasVibrator()) dv.cancel();
        }
        Vibrator sv = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (sv != null) sv.cancel();
    }

}
