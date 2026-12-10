package io.github.aynthor_recomps.oot3d.converter;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.database.Cursor;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.StatFs;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Choose your copy of the game; the game is made here (converter/core.py, in Python) and installed. */
public class MainActivity extends Activity {
    private static final int PICK = 1, ALLOW = 2, KEYS = 3;
    private static final String INSTALLED = "installed", GAME = "The Legend of Zelda: Ocarina of Time 3D",
                                PACKAGE = "io.github.aynthor_recomps.oot3d";
    private LinearLayout page;
    private TextView title, text;
    private ProgressBar bar;
    private Uri chosen;
    private String name;
    private boolean busy, first;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        page.setBackgroundColor(BACK);
        page.setPadding(48, 48, 48, 48);
        setContentView(page);
        start(null);
    }

    /* ---- pages: the colours of the converter for macOS and Windows (converter/app.py) */
    private static final int BACK = 0xFF0C1A14, CARD = 0xFF16302A, GOLD = 0xFFE8B83A, DIM = 0xFF9DBDB0;
    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }
    private static GradientDrawable round(int colour, float r) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(colour);
        g.setCornerRadius(r);
        return g;
    }
    private void show(String a, String b) {
        page.removeAllViews();
        first = true;
        title = label(26, 0xFFFFFFFF);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        text = label(16, DIM);
        title.setText(a);
        text.setText(b);
        text.setPadding(0, dp(8), 0, dp(24));
        bar = null;
    }
    private TextView label(int size, int colour) {
        TextView t = new TextView(this);
        t.setTextSize(size);
        t.setTextColor(colour);
        t.setGravity(Gravity.CENTER);
        page.addView(t, new LinearLayout.LayoutParams(-2, -2));
        return t;
    }
    private void button(String label, Runnable go) {
        boolean main = first;
        first = false;
        TextView k = new TextView(this);
        k.setText(label);
        k.setTextSize(17);
        k.setTypeface(Typeface.DEFAULT_BOLD);
        k.setGravity(Gravity.CENTER);
        k.setTextColor(main ? 0xFF1A1400 : 0xFFFFFFFF);
        k.setBackground(round(main ? GOLD : CARD, dp(14)));
        k.setFocusable(true);
        k.setClickable(true);
        k.setOnClickListener(v -> go.run());
        k.setOnFocusChangeListener((v, on) -> v.setAlpha(on ? 1f : 0.85f));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(300), dp(52));
        lp.topMargin = dp(10);
        page.addView(k, lp);
        if (main) k.requestFocus();
    }
    private void start(String problem) {
        busy = false;
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        show("Ocarina 3D Converter", problem != null ? problem
             : "Makes the game from your own copy and installs it.\n" + GAME + " (European version): a .3ds, .cci, .cxi or .cia file.");
        if (problem != null) text.setTextColor(0xFFFF8A80);
        button("Choose your game", this::choose);
    }
    private void choose() {
        startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK);
    }
    private void progress() {
        busy = true;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        show(GAME, "Getting ready");
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        bar.setProgressTintList(android.content.res.ColorStateList.valueOf(GOLD));
        bar.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(CARD));
        page.removeView(text);
        page.addView(bar, new LinearLayout.LayoutParams(Math.min(dp(420), getResources().getDisplayMetrics().widthPixels * 3 / 4), dp(14)));
        page.addView(text);
        text.setTextColor(0xFFFFFFFF);
        text.setPadding(0, dp(12), 0, 0);
        TextView t = label(14, DIM);
        t.setPadding(0, dp(6), 0, 0);
        t.setText("This takes some minutes. Keep this app open.");
    }
    private void on(Runnable r) { runOnUiThread(() -> { if (!isDestroyed()) r.run(); }); }
    private void at(int part, String what) { on(() -> { if (bar != null) { bar.setProgress(part); text.setText(what); } }); }
    @Override public void onBackPressed() { if (!busy) super.onBackPressed(); }

    /* ---- the game's copy, and the keys of an encrypted one */
    @Override protected void onActivityResult(int req, int res, Intent d) {
        if (req == ALLOW) { if (chosen != null && !busy) allowed(); return; }
        if (res != RESULT_OK || d == null || d.getData() == null || busy) return;
        if (req == KEYS) {
            try (InputStream in = getContentResolver().openInputStream(d.getData())) {
                copy(in, new File(getFilesDir(), "boot9.bin"), -1);
                allowed();
            } catch (Exception e) { start("This file cannot be read: " + e.getMessage()); }
            return;
        }
        if (req != PICK) return;
        chosen = d.getData();
        name = "your game";
        try (Cursor c = getContentResolver().query(chosen, null, null, null, null)) {
            if (c != null && c.moveToFirst()) name = c.getString(c.getColumnIndexOrThrow(OpenableColumns.DISPLAY_NAME));
        } catch (Exception e) { /* (the name is only shown) */ }
        show(GAME, name);
        button("Convert and install", this::allowed);
        button("Other file", this::choose);
    }

    /* ---- the conversion */
    private void allowed() {
        if (getPackageManager().canRequestPackageInstalls()) { progress(); new Thread(this::convert).start(); return; }
        show("One permission first", "Android must let this app install the game.\nTurn on \"Allow from this source\", then come back.");
        button("Open the setting", () -> startActivityForResult(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + getPackageName())), ALLOW));
    }
    private File made() { return new File(getFilesDir(), "game.apk"); }
    private File copied() { return new File(getFilesDir(), "game.3ds"); }
    /** in to out, with the bar from 0 to 5% when its size is known */
    private void copy(InputStream in, File out, long size) throws Exception {
        byte[] b = new byte[1 << 20];
        long done = 0;
        try (OutputStream o = new FileOutputStream(out)) {
            for (int n; (n = in.read(b)) > 0; ) {
                o.write(b, 0, n);
                done += n;
                if (size > 0) at((int) (50 * done / size), "Copying your game");
            }
        }
    }
    private void convert() {
        try {
            // Python reads a file, not what Android hands over: the copy comes into the app first (once)
            File game = copied();
            long size = -1;
            try (android.os.ParcelFileDescriptor f = getContentResolver().openFileDescriptor(chosen, "r")) { size = f.getStatSize(); }
            if (!game.exists() || game.length() != size) {
                long free = new StatFs(getFilesDir().getPath()).getAvailableBytes();
                if (free < size * 3 + (512L << 20))
                    throw new Exception(String.format("There is not enough space: %.1f GB needed.", (size * 3 + (512L << 20)) / 1e9));
                try (InputStream in = getContentResolver().openInputStream(chosen)) { copy(in, game, size); }
            }
            File kit = new File(getFilesDir(), "kit"), done = new File(kit, "ready");
            String version = String.valueOf(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime);
            if (!done.exists() || done.length() != version.length() || !version.equals(new BufferedReader(new InputStreamReader(new FileInputStream(done))).readLine())) {
                at(50, "Getting ready");
                unpack(kit);
                try (OutputStream o = new FileOutputStream(done)) { o.write(version.getBytes()); }
            }
            File out = made();
            String bin = getApplicationInfo().nativeLibraryDir;
            ProcessBuilder p = new ProcessBuilder(bin + "/libpy.so", kit + "/converter/app.py", "convert", game.getPath(), "android", out.getPath());
            Map<String, String> e = p.environment();
            e.put("LD_LIBRARY_PATH", bin);
            e.put("LIBCRYPTO", bin + "/libcrypto_python.so");
            e.put("PYTHONHOME", kit + "/python");
            e.put("OOT_KIT", kit.getPath());
            e.put("OOT_WORK", getFilesDir() + "/work");
            e.put("OOT_ZIG", bin + "/libzig.so");
            e.put("OOT_JOBS", String.valueOf(Math.max(2, Math.min(6, Runtime.getRuntime().availableProcessors() - 2))));
            e.put("HOME", getFilesDir().getPath());
            e.put("TMPDIR", getCacheDir().getPath());
            Process q = p.redirectErrorStream(true).start();
            BufferedReader r = new BufferedReader(new InputStreamReader(q.getInputStream()));
            String last = "";
            for (String s; (s = r.readLine()) != null; ) {
                android.util.Log.i("converter", s);
                if (s.startsWith("0.") && s.length() > 6)
                    at(50 + Math.round(Float.parseFloat(s.substring(0, 5)) * 950), s.substring(6));
                else if (!s.trim().isEmpty()) last = s;
            }
            if (q.waitFor() != 0) throw new Exception(last.replaceFirst("^problem ", ""));
            at(1000, "Installing");
            install(out);
        } catch (Exception e) {
            android.util.Log.e("converter", "failed", e);
            String why = String.valueOf(e.getMessage());
            on(() -> {
                start("It did not work: " + why);
                if (why.contains("boot9.bin")) {     // (an encrypted copy: the keys of the player's own 3DS)
                    button("Choose boot9.bin", () -> startActivityForResult(
                        new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), KEYS));
                }
            });
        }
    }
    private void unpack(File kit) throws Exception {
        String root = kit.getCanonicalPath() + "/";
        byte[] b = new byte[1 << 16];
        try (InputStream in = getAssets().open("kit.zip"); ZipInputStream z = new ZipInputStream(in)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                File f = new File(kit, e.getName());
                if (e.isDirectory() || !f.getCanonicalPath().startsWith(root)) continue;
                f.getParentFile().mkdirs();
                try (OutputStream o = new FileOutputStream(f)) { for (int n; (n = z.read(b)) > 0; ) o.write(b, 0, n); }
            }
        }
    }

    /* ---- the installation: Android asks the player */
    private void install(File apk) throws Exception {
        PackageInstaller pi = getPackageManager().getPackageInstaller();
        int id = pi.createSession(new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL));
        try (PackageInstaller.Session s = pi.openSession(id)) {
            try (OutputStream o = s.openWrite("game", 0, apk.length()); InputStream in = new FileInputStream(apk)) {
                byte[] b = new byte[1 << 20];
                for (int n; (n = in.read(b)) > 0; ) o.write(b, 0, n);
                s.fsync(o);
            }
            Intent i = new Intent(this, MainActivity.class).setAction(INSTALLED);
            int flags = PendingIntent.FLAG_UPDATE_CURRENT | (android.os.Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
            s.commit(PendingIntent.getActivity(this, 0, i, flags).getIntentSender());
        }
    }
    /** what only this conversion needed: the copy, the game's files taken out of it, the .apk */
    private void tidy() {
        made().delete();
        copied().delete();
        deleteTree(new File(getFilesDir(), "work/game"));
        new File(getFilesDir(), "work/game.from").delete();
    }
    private static void deleteTree(File f) {
        File[] in = f.listFiles();
        if (in != null) for (File c : in) deleteTree(c);
        f.delete();
    }
    @Override protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        if (!INSTALLED.equals(i.getAction())) return;
        int st = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (st == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
            if (ask != null) startActivity(ask);
        } else if (st == PackageInstaller.STATUS_SUCCESS) {
            busy = false;
            tidy();
            show("Ready to play!", "Ocarina of Time 3D is installed. The game is inside it: your copy is no longer needed.");
            button("Play", () -> {
                Intent go = getPackageManager().getLaunchIntentForPackage(PACKAGE);
                if (go != null) startActivity(go.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            });
            button("Convert again", () -> start(null));
        } else if (st == PackageInstaller.STATUS_FAILURE_CONFLICT || st == PackageInstaller.STATUS_FAILURE_INCOMPATIBLE)
            start("An Ocarina of Time 3D made somewhere else is in the way.\nRemove it (its saves go with it) and convert again.");
        else {
            busy = false;
            show("The game was not installed", st == PackageInstaller.STATUS_FAILURE_ABORTED ? "" : String.valueOf(i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE)));
            button("Try again", () -> new Thread(() -> { try { install(made()); } catch (Exception e) { on(() -> start(e.getMessage())); } }).start());
            button("Start over", () -> start(null));
        }
    }
}
