// Twin Snakes Recomp on Android: SDL's activity, with the program (and SDL, linked in statically) in
// libmain.so, Aurora's surface, and what the native side asks of Java (src/runtime/main.cpp
// namespace android, achievements.cpp): the disc image from the document picker, restarting
// the game, HTTP for RetroAchievements.
package io.github.gminustwo.mgssnakes;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.os.Process;

import android.widget.Toast;
import android.app.GameManager;
import android.content.pm.ShortcutInfo;
import android.content.pm.ShortcutManager;
import android.graphics.drawable.Icon;
import android.os.Build;
import android.os.PowerManager;
import android.view.Surface;
import java.util.ArrayList;
import java.util.List;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;
import java.io.File;
import java.util.ArrayList;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import dev.encounter.aurora.AuroraSurface;

public class TwinSnakesRecompActivity extends SDLActivity {
    private static final int REQUEST_DISC = 0x5453;
    private static final int REQUEST_EXPORT_SAVES = 0x5454;
    private static final int REQUEST_IMPORT_SAVES = 0x5455;
    private static final int REQUEST_SAVE_LOGS = 0x5456;
    private static final String PREFS = "mgs_snakes";
    private static final String KEY_DISC = "disc_uri";
    private static final String KEY_DISC2 = "disc2_uri";

    private static final Object sPickLock = new Object();
    private static boolean sPickDone;
    private static String sPicked;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);  // (loads libmain.so; the program starts later)
        testEnvironment(getIntent());
        // a home screen shortcut started this run (updateShortcuts): what to do, read once by the native side
        String launch = getIntent() != null ? getIntent().getStringExtra(EXTRA_LAUNCH) : null;
        sLaunchAction = launch != null ? launch : "";
    }

    /** Test builds only (debuggable: tools/build_android.ps1 -Debuggable): the launch intent's R2_*
     *  extras become environment variables before the program starts, like the R2_* switches of
     *  the PC builds (adb shell am start -n <package>/.TwinSnakesRecompActivity --es R2_WATCHDOG 4). Set
     *  through the native side (SDL's nativeSetenv): an arm64 library running under translation
     *  (x86_64 emulators) has an environment of its own, which android.system.Os does not reach. */
    private void testEnvironment(Intent intent) {
        if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) == 0 || intent == null) return;
        Bundle extras = intent.getExtras();
        if (extras == null) return;
        for (String key : extras.keySet()) {
            Object value = extras.get(key);
            // (and Aurora's AURORA_* switches, e.g. AURORA_ROBUSTNESS)
            if (!(key.startsWith("R2_") || key.startsWith("AURORA_")) || value == null) continue;
            try {
                nativeSetenv(key, value.toString());
            } catch (Throwable e) {
                return;  // (the library did not load: SDL shows its error)
            }
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        sNativeReady = true;  // (libmain.so is loaded by now: SDL loads it in onCreate)
        applyFrameRate();     // (the surface may be a new one)
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new AuroraSurface(context);
    }

    private static SharedPreferences prefs() {
        return mSingleton.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    // --- the disc image ---------------------------------------------------------------------
    /** The document picked last time ("" if none). */
    public static String savedDiscUri() {
        return prefs().getString(KEY_DISC, "");
    }

    public static void saveDiscUri(String uri) {
        prefs().edit().putString(KEY_DISC, uri).apply();
    }

    /** Disc 2's document, picked on the launcher's disc page ("" if none). */
    public static String savedDisc2Uri() {
        return prefs().getString(KEY_DISC2, "");
    }

    public static void saveDisc2Uri(String uri) {
        prefs().edit().putString(KEY_DISC2, uri).apply();
    }

    /** Opens a document for reading; the native side owns the descriptor. -1 on failure. */
    public static int openUriFd(String uri) {
        try {
            ParcelFileDescriptor pfd = mSingleton.getContentResolver().openFileDescriptor(Uri.parse(uri), "r");
            return pfd == null ? -1 : pfd.detachFd();
        } catch (Exception e) {
            return -1;
        }
    }

    /** Shows the system's document picker and waits for the choice (on SDL's thread before the
     *  window, or on a thread of the menu's: the game keeps drawing meanwhile). */
    public static String pickDisc() {
        synchronized (sPickLock) {
            sPickDone = false;
            sPicked = null;
        }
        mSingleton.runOnUiThread(() -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            try {
                mSingleton.startActivityForResult(i, REQUEST_DISC);
            } catch (Exception e) {
                pickFinished(null);
            }
        });
        synchronized (sPickLock) {
            while (!sPickDone) {
                try {
                    sPickLock.wait();
                } catch (InterruptedException e) {
                    return "";
                }
            }
            return sPicked == null ? "" : sPicked;
        }
    }

    private static void pickFinished(String uri) {
        synchronized (sPickLock) {
            sPicked = uri;
            sPickDone = true;
            sPickLock.notifyAll();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQUEST_SAVE_LOGS) {
            if (resultCode == Activity.RESULT_OK && data != null && data.getData() != null) writeLogsZip(data.getData());
            return;
        }
        if (requestCode == REQUEST_EXPORT_SAVES || requestCode == REQUEST_IMPORT_SAVES) {
            if (resultCode == Activity.RESULT_OK && data != null && data.getData() != null && sSavesDir != null) {
                if (requestCode == REQUEST_EXPORT_SAVES) writeSavesZip(data.getData());
                else readSavesZip(data.getData());
            }
            return;
        }
        if (requestCode == REQUEST_DISC) {
            String uri = null;
            if (resultCode == Activity.RESULT_OK && data != null && data.getData() != null) {
                Uri u = data.getData();
                try {
                    // kept across restarts of the app
                    getContentResolver().takePersistableUriPermission(u, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                } catch (Exception e) {
                    // (a provider without persistable grants: works until the app ends)
                }
                uri = u.toString();
            }
            pickFinished(uri);
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    // --- saves to a .zip and back (the menu's Back up saves / Restore saves) ---------------------
    // The zip: saves/<card>.raw (the memory card) and states/<slot>.r2s (save states), as in the app's
    // files folder. An import is checked entry by entry, staged in files/import and applied by the
    // native side at the next start, before the card opens; the game restarts for it.
    private static final Pattern SAVE_ENTRY = Pattern.compile("(saves/[A-Za-z0-9_.-]+\\.raw|states/[A-Za-z0-9_.-]+\\.r2s)");
    private static final long MAX_ENTRY = 256L << 20;
    private static String sSavesDir;

    private static void toast(String text) {
        mSingleton.runOnUiThread(() -> Toast.makeText(mSingleton, text, Toast.LENGTH_LONG).show());
    }

    public static void exportSaves(String filesDir) {
        sSavesDir = filesDir;
        mSingleton.runOnUiThread(() -> {
            Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("application/zip");
            String day = new SimpleDateFormat("yyyy-MM-dd", Locale.US).format(new Date());
            i.putExtra(Intent.EXTRA_TITLE, "TwinSnakesRecomp-saves-" + day + ".zip");
            try {
                mSingleton.startActivityForResult(i, REQUEST_EXPORT_SAVES);
            } catch (Exception e) {
                toast("No app to save the file with");
            }
        });
    }

    public static void importSaves(String filesDir) {
        sSavesDir = filesDir;
        mSingleton.runOnUiThread(() -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"application/zip", "application/x-zip-compressed", "application/octet-stream"});
            try {
                mSingleton.startActivityForResult(i, REQUEST_IMPORT_SAVES);
            } catch (Exception e) {
                toast("No app to choose the file with");
            }
        });
    }

    private static int zipDir(ZipOutputStream z, File dir, String prefix, String suffix) throws java.io.IOException {
        File[] files = dir.listFiles();
        if (files == null) return 0;
        int n = 0;
        byte[] buf = new byte[1 << 16];
        for (File f : files) {
            if (!f.isFile() || !f.getName().endsWith(suffix)) continue;
            z.putNextEntry(new ZipEntry(prefix + f.getName()));
            try (FileInputStream in = new FileInputStream(f)) {
                for (int r; (r = in.read(buf)) > 0; ) z.write(buf, 0, r);
            }
            z.closeEntry();
            n++;
        }
        return n;
    }

    private void writeSavesZip(Uri uri) {
        new Thread(() -> {
            try (ZipOutputStream z = new ZipOutputStream(getContentResolver().openOutputStream(uri, "w"))) {
                int n = zipDir(z, new File(sSavesDir, "saves"), "saves/", ".raw");
                n += zipDir(z, new File(sSavesDir, "states"), "states/", ".r2s");
                z.putNextEntry(new ZipEntry("twin-snakes-recomp-saves.txt"));
                z.write(("Twin Snakes Recomp saves: the memory card (saves/) and save states (states/).\n"
                        + "Restore them in the menu: GAME > Restore saves.\n").getBytes("UTF-8"));
                z.closeEntry();
                toast(n == 0 ? "No saves yet: the .zip is empty" : "Saves backed up: " + n + " file(s)");
            } catch (Exception e) {
                toast("Could not write the backup: " + e.getMessage());
            }
        }).start();
    }

    private void readSavesZip(Uri uri) {
        new Thread(() -> {
            File stage = new File(sSavesDir, "import");
            deleteTree(stage);
            int n = 0;
            boolean card = false;
            try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(getContentResolver().openInputStream(uri)))) {
                byte[] buf = new byte[1 << 16];
                for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                    String name = e.getName();
                    if (e.isDirectory() || !SAVE_ENTRY.matcher(name).matches()) continue;  // (anything else is left out)
                    File out = new File(stage, name);
                    out.getParentFile().mkdirs();
                    long total = 0;
                    try (FileOutputStream o = new FileOutputStream(out)) {
                        for (int r; (r = z.read(buf)) > 0; ) {
                            total += r;
                            if (total > MAX_ENTRY) throw new java.io.IOException(name + " is too large");
                            o.write(buf, 0, r);
                        }
                    }
                    n++;
                    if (name.startsWith("saves/")) card = true;
                }
            } catch (Exception e) {
                deleteTree(stage);
                toast("Could not read that file: " + e.getMessage());
                return;
            }
            if (n == 0) {
                deleteTree(stage);
                toast("No Twin Snakes saves in that file");
                return;
            }
            try {
                new File(stage, "ready").createNewFile();
            } catch (java.io.IOException e) {
                deleteTree(stage);
                toast("Could not prepare the import");
                return;
            }
            toast("Restoring " + n + " file(s)" + (card ? "" : " (save states only)") + ": restarting");
            restartApp();
        }).start();
    }

    private static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids) deleteTree(k);
        f.delete();
    }

    // --- the display's refresh rate (DISPLAY > "Match the screen's refresh rate") ---------------
    // Android 11+: the game's frame rate (59.94, 50) told to the surface, so a 120 Hz screen switches to
    // a rate it divides (60 or 120) - steadier frames and less power. 0: no preference.
    private static float sFrameRate = 0f;

    public static void setFrameRate(String rate) {
        try {
            sFrameRate = Float.parseFloat(rate);
        } catch (NumberFormatException e) {
            sFrameRate = 0f;
        }
        mSingleton.runOnUiThread(TwinSnakesRecompActivity::applyFrameRate);
    }

    private static void applyFrameRate() {
        if (Build.VERSION.SDK_INT < 30 || mSurface == null) return;
        try {
            Surface surface = mSurface.getHolder().getSurface();
            if (surface != null && surface.isValid()) surface.setFrameRate(sFrameRate, Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
        } catch (Exception e) {
            // (the surface went away meanwhile: set again on the next resume)
        }
    }

    // --- Game Mode and heat (DISPLAY > "Follow Android's Game Mode", "Cool down when the phone heats up")
    /** "<game mode>,<thermal status>": GameManager's mode (0 unsupported, 1 standard, 2 performance,
     *  3 battery, 4 custom; Android 12+) and PowerManager's thermal status (0 none ... 6; Android 10+). */
    public static String powerState() {
        int mode = 0, thermal = 0;
        try {
            if (Build.VERSION.SDK_INT >= 31) {
                GameManager gm = mSingleton.getSystemService(GameManager.class);
                if (gm != null) mode = gm.getGameMode();
            }
            if (Build.VERSION.SDK_INT >= 29) {
                PowerManager pm = mSingleton.getSystemService(PowerManager.class);
                if (pm != null) thermal = pm.getCurrentThermalStatus();
            }
        } catch (Exception e) {
            // (as unknown)
        }
        return mode + "," + thermal;
    }

    // --- the app icon's shortcuts (GAME > "Home screen shortcuts") ------------------------------
    // Long-press the icon: Resume where you left off (when a suspend state is there), Continue from a
    // save state (when one is there), Start on disc 2. A shortcut starts the activity with
    // EXTRA_LAUNCH; the native side reads it once (launchAction) and acts at the title (or at boot).
    private static final String EXTRA_LAUNCH = "io.github.gminustwo.mgssnakes.LAUNCH";
    private static String sLaunchAction = "";
    private static boolean sShortcutsOn = false;

    /** The shortcut that started this run ("resume", "state", "disc2"; "" for none), once. */
    public static String launchAction() {
        String a = sLaunchAction;
        sLaunchAction = "";
        return a;
    }

    public static void setShortcuts(String on) {
        sShortcutsOn = "1".equals(on);
        updateShortcuts();
    }

    private static boolean hasStateFile(String suffix) {
        File dir = new File(mSingleton.getExternalFilesDir(null), "states");
        File[] files = dir.listFiles();
        if (files != null)
            for (File f : files)
                if (f.getName().matches(suffix)) return true;
        return false;
    }

    private static void updateShortcuts() {
        if (Build.VERSION.SDK_INT < 25) return;
        try {
            ShortcutManager sm = mSingleton.getSystemService(ShortcutManager.class);
            if (sm == null) return;
            if (!sShortcutsOn) {
                sm.removeAllDynamicShortcuts();
                return;
            }
            List<ShortcutInfo> list = new ArrayList<>();
            Icon icon = Icon.createWithResource(mSingleton, mSingleton.getApplicationInfo().icon);
            if (hasStateFile(".*_slot9\\.r2s")) list.add(shortcut("resume", "Resume where you left off", "Resume", icon, 0));
            if (hasStateFile(".*_slot[1-8]\\.r2s")) list.add(shortcut("state", "Continue from the newest save state", "Save state", icon, 1));
            list.add(shortcut("disc2", "Start on disc 2", "Disc 2", icon, 2));
            sm.setDynamicShortcuts(list);
        } catch (Exception e) {
            // (a launcher without shortcuts)
        }
    }

    private static ShortcutInfo shortcut(String action, String longLabel, String shortLabel, Icon icon, int rank) {
        Intent i = new Intent(mSingleton, TwinSnakesRecompActivity.class);
        i.setAction(Intent.ACTION_MAIN);
        i.putExtra(EXTRA_LAUNCH, action);
        i.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TASK | Intent.FLAG_ACTIVITY_NEW_TASK);
        return new ShortcutInfo.Builder(mSingleton, action).setShortLabel(shortLabel).setLongLabel(longLabel)
                .setIcon(icon).setRank(rank).setIntent(i).build();
    }

    // --- leaving the app (the menu's "Suspend in the background") ------------------------------
    /** A suspend state while the game still runs (the native side waits for its snapshot, at most
     *  1.5 s; nothing when not in play or the setting is off). Before SDL hears of the pause: once it
     *  has, the game thread stops. */
    private static native boolean nativeSuspend();
    private static boolean sNativeReady = false;

    @Override
    protected void onPause() {
        if (sNativeReady) {
            try {
                if (nativeSuspend()) updateShortcuts();  // (Resume where you left off appears)
            } catch (Throwable e) {
                // (the library is not loaded)
            }
        }
        super.onPause();
    }

    // --- logs (the menu's Logs row) ------------------------------------------------------------
    /** The share sheet with these session logs (absolute paths, one per line), served read-only by
     *  LogProvider: another app can read them without any storage permission. */
    public static void shareLogs(String paths) {
        ArrayList<Uri> uris = new ArrayList<>();
        for (String p : paths.split("\n")) {
            Uri u = LogProvider.uriFor(mSingleton, new File(p));
            if (u != null) uris.add(u);
        }
        if (uris.isEmpty()) return;
        Intent send;
        if (uris.size() == 1) {
            send = new Intent(Intent.ACTION_SEND);
            send.putExtra(Intent.EXTRA_STREAM, uris.get(0));
        } else {
            send = new Intent(Intent.ACTION_SEND_MULTIPLE);
            send.putParcelableArrayListExtra(Intent.EXTRA_STREAM, uris);
        }
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_SUBJECT, "Twin Snakes Recomp logs");
        send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        Intent chooser = Intent.createChooser(send, "Share the logs");
        chooser.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        mSingleton.runOnUiThread(() -> {
            try {
                mSingleton.startActivity(chooser);
            } catch (Exception e) {
                // (no app to share with)
            }
        });
    }

    /** The same logs into one .zip in a place the player picks (Downloads, a drive, a USB stick):
     *  Android's own "save as" page, no storage permission. */
    private static String[] sLogPaths;

    public static void saveLogs(String paths) {
        sLogPaths = paths.split("\n");
        mSingleton.runOnUiThread(() -> {
            Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("application/zip");
            String when = new SimpleDateFormat("yyyy-MM-dd_HH-mm", Locale.US).format(new Date());
            i.putExtra(Intent.EXTRA_TITLE, "TwinSnakesRecomp-logs-" + when + ".zip");
            try {
                mSingleton.startActivityForResult(i, REQUEST_SAVE_LOGS);
            } catch (Exception e) {
                toast("No app to save the file with");
            }
        });
    }

    private void writeLogsZip(Uri dest) {
        final String[] paths = sLogPaths;
        if (paths == null) return;
        new Thread(() -> {
            int n = 0;
            try (OutputStream out = getContentResolver().openOutputStream(dest, "w");
                 ZipOutputStream z = new ZipOutputStream(out)) {
                byte[] buf = new byte[1 << 16];
                for (String p : paths) {
                    File f = new File(p);
                    if (!f.isFile()) continue;
                    z.putNextEntry(new ZipEntry(f.getName()));
                    try (FileInputStream in = new FileInputStream(f)) {
                        for (int r; (r = in.read(buf)) > 0; ) z.write(buf, 0, r);
                    }
                    z.closeEntry();
                    n++;
                }
                toast(n == 1 ? "Log saved" : n + " logs saved");
            } catch (Exception e) {
                toast("The logs could not be saved: " + e.getMessage());
            }
        }, "save-logs").start();
    }

    // --- restart (the menu's reset, after importing a save) ------------------------------------
    /** RestartActivity, in a process of its own, ends this process and starts the game again. */
    public static void restartApp() {
        Intent i = new Intent(mSingleton, RestartActivity.class);
        i.putExtra(RestartActivity.EXTRA_PID, Process.myPid());
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        mSingleton.startActivity(i);
    }

    // --- HTTP (RetroAchievements) -------------------------------------------------------------
    /** GET (post == null) or POST; the body, or null when the server could not be reached. */
    public static byte[] httpFetch(String url, byte[] post, String contentType, String userAgent, int[] status) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(10000);
            c.setReadTimeout(30000);
            c.setInstanceFollowRedirects(true);
            c.setRequestProperty("User-Agent", userAgent);
            if (post != null) {
                c.setRequestMethod("POST");
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", contentType);
                c.setFixedLengthStreamingMode(post.length);
                try (OutputStream o = c.getOutputStream()) {
                    o.write(post);
                }
            }
            status[0] = c.getResponseCode();
            InputStream in = status[0] >= 400 ? c.getErrorStream() : c.getInputStream();
            ByteArrayOutputStream body = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream s = in) {
                    byte[] buf = new byte[16384];
                    for (int n; (n = s.read(buf)) > 0; ) body.write(buf, 0, n);
                }
            }
            return body.toByteArray();
        } catch (Exception e) {
            return null;
        } finally {
            if (c != null) c.disconnect();
        }
    }
}
