package io.github.aynthor_recomps.oot3d;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.view.Display;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/* The game on the AYN Thor: SDL draws the top screen on the main display; the 3DS's bottom screen goes to the
   Thor's second display through a Presentation, drawn by the native side (thor_android.cpp) into its surface. */
public class ThorActivity extends SDLActivity implements DisplayManager.DisplayListener {
    static native void nativeBottom(Surface s);                 /* the bottom display's surface (null: gone) */
    static native void nativeTouch(int down, float x, float y); /* in the bottom display's pixels, 1240 x 1080 */

    private Bottom bottom;

    @Override protected void onCreate(Bundle b) {
        File files = getExternalFilesDir(null);
        try {
            android.system.Os.setenv("RECOMP_THOR", "1", true);
            // Vulkan: SDL and the game call the functions libmain.so has, which pass them on to the driver it chooses
            // (the system's or Turnip, see thor_vk.cpp); libadrenotools loads Turnip from the app's library folder
            android.system.Os.setenv("SDL_VULKAN_LIBRARY", "libmain.so", true);
            android.system.Os.setenv("THOR_LIB_DIR", getApplicationInfo().nativeLibraryDir, true);
            android.system.Os.setenv("RECOMP_ANDROID_FILES", files.getPath(), true);
            android.system.Os.setenv("HOME", files.getPath(), true);
            android.system.Os.setenv("XDG_DATA_HOME", files.getPath(), true);
            gameFromApk(new File(files, "game"));
            debugEnv(new File(files, "env.txt"));
        } catch (Exception e) { /* (the game then saves in its default place) */ }
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getSystemService(DisplayManager.class).registerDisplayListener(this, null);
    }

    /* The game the converter put in this app (assets/game/): its small files are copied out once (the runtime reads
       them from a folder), its RomFS (romfs.bin, stored uncompressed) is read where it is, inside the APK. */
    private void gameFromApk(File dir) throws Exception {
        android.content.res.AssetFileDescriptor romfs;
        try { romfs = getAssets().openFd("game/romfs.bin"); } catch (java.io.IOException e) { return; }  /* (none: a test build) */
        android.system.Os.setenv("RECOMP_ROMFS", getApplicationInfo().sourceDir + ":" + romfs.getStartOffset() + ":" + romfs.getLength(), true);
        romfs.close();
        copyAssets("game", dir);
    }
    /* for finding problems on a Thor: env.txt beside the saves, KEY=VALUE lines set before the game starts
       (ARGS=...: the game's own arguments, such as -v) */
    private String args = "";
    private void debugEnv(File f) {
        if (!f.exists()) return;
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(f))) {
            for (String l; (l = r.readLine()) != null; ) {
                int eq = l.indexOf('=');
                if (eq <= 0 || l.startsWith("#")) continue;
                String k = l.substring(0, eq).trim(), v = l.substring(eq + 1).trim();
                if (k.equals("ARGS")) args = v;
                else android.system.Os.setenv(k, v, true);
            }
        } catch (Exception e) { /* (none, then) */ }
    }
    private void copyAssets(String from, File to) throws java.io.IOException {
        String[] list = getAssets().list(from);
        to.mkdirs();
        for (String n : list) {
            String a = from + "/" + n;
            if (n.equals("romfs.bin")) continue;
            String[] sub = getAssets().list(a);
            if (sub != null && sub.length > 0) { copyAssets(a, new File(to, n)); continue; }
            File f = new File(to, n);
            try (InputStream in = getAssets().open(a)) {
                if (f.length() == in.available() && f.length() > 0) continue;  /* (already there) */
                try (OutputStream out = new FileOutputStream(f)) {
                    byte[] buf = new byte[1 << 16];
                    for (int k; (k = in.read(buf)) > 0; ) out.write(buf, 0, k);
                }
            }
        }
    }

    @Override protected String[] getLibraries() { return new String[] {"SDL3", "main"}; }
    /* the game's files (exheader.bin, exefs, romfs.bin), extracted by the converter */
    @Override protected String[] getArguments() {
        java.util.List<String> a = new java.util.ArrayList<>();
        for (String x : args.split("\\s+")) if (!x.isEmpty()) a.add(x);
        a.add(new File(getExternalFilesDir(null), "game").getPath());
        return a.toArray(new String[0]);
    }

    /* ---- the bottom display */
    private void showBottom() {
        Display own = getWindowManager().getDefaultDisplay(), d = null;
        for (Display q : getSystemService(DisplayManager.class).getDisplays())
            if (q.getDisplayId() != own.getDisplayId() && d == null) d = q;
        if (bottom != null && (d == null || bottom.getDisplay().getDisplayId() != d.getDisplayId())) { bottom.dismiss(); bottom = null; }
        if (d == null || bottom != null) return;
        bottom = new Bottom(this, d);
        try { bottom.show(); } catch (WindowManager.InvalidDisplayException e) { bottom = null; }
    }
    private static class Bottom extends Presentation {
        Bottom(Context c, Display d) { super(c, d, android.R.style.Theme_Black_NoTitleBar_Fullscreen); }
        @Override protected void onCreate(Bundle b) {
            super.onCreate(b);
            /* the buttons keep going to the game after a touch here */
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            SurfaceView v = new SurfaceView(getContext());
            v.getHolder().setFixedSize(1240, 1080);
            v.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override public void surfaceCreated(SurfaceHolder h) {}
                @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) { nativeBottom(h.getSurface()); }
                @Override public void surfaceDestroyed(SurfaceHolder h) { nativeBottom(null); }
            });
            v.setOnTouchListener((w, e) -> {
                int a = e.getActionMasked();
                int down = a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL ? 0 : 1;
                nativeTouch(down, e.getX() * 1240f / w.getWidth(), e.getY() * 1080f / w.getHeight());
                return true;
            });
            setContentView(v);
            ThorActivity.hide(getWindow().getDecorView());
        }
    }
    @SuppressWarnings("deprecation")
    static void hide(View v) {
        v.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    @Override public void onDisplayAdded(int id) { showBottom(); }
    @Override public void onDisplayRemoved(int id) { showBottom(); }
    @Override public void onDisplayChanged(int id) {}
    @Override protected void onStart() { super.onStart(); showBottom(); }
    @Override protected void onStop() {
        super.onStop();
        if (bottom != null) { bottom.dismiss(); bottom = null; }
    }
    @Override protected void onDestroy() {
        getSystemService(DisplayManager.class).unregisterDisplayListener(this);
        super.onDestroy();
    }

    /* ---- text for the native side (runtime text.h on Android): the string drawn in the system font. Returns
       {width, height, pixels...}, pixels as Android colours (ARGB, not premultiplied). outline > 0: white text with
       a dark outline that wide. */
    static int[] textImage(String s, float px, int argb, boolean bold, float outline, int pad) {
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setTextSize(px);
        p.setTypeface(bold ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT);
        Paint.FontMetrics m = p.getFontMetrics();
        int w = Math.max(1, (int) Math.ceil(p.measureText(s)) + 2 + 2 * pad);
        int h = Math.max(1, (int) Math.ceil(m.descent - m.ascent) + 2 + 2 * pad);
        Bitmap bm = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(bm);
        float x = 1 + pad, y = 1 + pad - m.ascent;
        if (outline > 0) {
            Paint o = new Paint(p);
            o.setStyle(Paint.Style.STROKE);
            o.setStrokeWidth(outline * 2);
            o.setColor(0xFF14141A);
            c.drawText(s, x, y, o);
        }
        p.setColor(argb);
        c.drawText(s, x, y, p);
        int[] r = new int[2 + w * h];
        r[0] = w;
        r[1] = h;
        bm.getPixels(r, 2, w, 0, 0, w, h);
        bm.recycle();
        return r;
    }
    static float textWidth(String s, float px, boolean bold) {
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setTextSize(px);
        p.setTypeface(bold ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT);
        return p.measureText(s) + 2;
    }
}
