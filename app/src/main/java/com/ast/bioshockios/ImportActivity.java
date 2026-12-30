package com.ast.bioshockios;

import android.annotation.TargetApi;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;

/** First start: finds or asks for the IPA (iOS version 1.3.5) and lets the native importer store the game files. */
public class ImportActivity extends Activity {
    /** voice null: the game from the IPA, otherwise a voice pack; the text goes into voice.ok. */
    static native void nStart(int fd, String dir, AssetManager assets, String voice);
    static native int nResult();
    static native int nPermille();
    private static final int RUNNING = 1;
    private static boolean started;

    private final Handler handler = new Handler();
    private LinearLayout box;
    private ProgressBar bar;
    private TextView status;
    private View first;

    private static final int FORMAT = 1; // the same number as in import.cpp
    private static final long NEED = 3200L << 20;

    private static final String[] USB = {"/mnt/usbdrive", "/mnt/usbdrive1", "/mnt/usbdrive2"}; // USB drives on the OUYA
    /** Places for the game data, the first one with enough room is used: always Android/data/<app>/files, on the internal storage, on memory cards and on the USB drive of the OUYA. */
    private static List<File> places(Context c) {
        List<File> r = new ArrayList<File>();
        r.add(c.getExternalFilesDir(null));
        if (Build.VERSION.SDK_INT >= 19) { for (File f : c.getExternalFilesDirs(null)) if (f != null && !r.contains(f)) r.add(f); }
        else {
            // before Android 4.4 the system names one place only. On the OUYA that is the internal storage or the USB drive, depending on its settings; the other one is added here
            List<String> drives = new ArrayList<String>();
            String second = System.getenv("SECONDARY_STORAGE");
            if (second != null) for (String m : second.split(":")) if (m.length() > 0) drives.add(m);
            drives.add("/storage/sdcard0");
            for (String m : USB) drives.add(m);
            for (String m : drives) {
                File f = new File(m, "Android/data/" + c.getPackageName() + "/files");
                if (new File(m).canWrite() && !r.contains(f)) r.add(f);
            }
        }
        r.remove(null);
        return r;
    }
    /** The file is written last. Its number is the storage format: raised when the importer changes, then the game files are read in again. */
    private static boolean done(File dir) {
        byte[] b = new byte[32];
        try {
            java.io.FileInputStream in = new java.io.FileInputStream(new File(dir, "import.ok"));
            try { int n = in.read(b); return n > 0 && new String(b, 0, n, "US-ASCII").trim().endsWith(" " + FORMAT); } finally { in.close(); }
        } catch (java.io.IOException e) { return false; }
    }
    /** Where the imported game is, null: nowhere yet. */
    static File gameDir(Context c) {
        for (File f : places(c)) if (done(f)) return f;
        if (Build.VERSION.SDK_INT < 19) for (String m : USB) { File f = new File(m, "BioShock"); if (done(f)) return f; } // up to version 1.0.3 the game was stored there, it stays in use with its saved games
        return null;
    }
    private static long size(File f) {
        File[] l = f.listFiles();
        if (l == null) return f.length();
        long n = 0;
        for (File x : l) n += size(x);
        return n;
    }
    /** What an interrupted import already stored counts as free. */
    private static File target(Context c) {
        List<File> l = places(c);
        for (File f : l) { f.mkdirs(); if (f.getUsableSpace() + size(new File(f, "bioshock.app")) >= NEED) return f; }
        return l.isEmpty() ? c.getFilesDir() : l.get(0);
    }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        System.loadLibrary("c++_shared");
        System.loadLibrary("bsi");
        MainActivity.nReserve(); // the game follows in the same process and needs its fixed addresses
        box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        int p = dp(32);
        box.setPadding(p, p, p, p);
        ScrollView s = new ScrollView(this);
        s.setFillViewport(true);
        s.setFocusable(false); // no focus frame around the page while the bar runs
        s.setBackgroundColor(Color.rgb(12, 14, 16));
        s.addView(box, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        setContentView(s);
        if (started && nResult() == RUNNING) showProgress(); else {
            text(getString(R.string.import_title), 26, Color.rgb(230, 190, 90));
            text(getString(R.string.import_searching), 18, Color.WHITE);
            startVoice(new Runnable() { @Override public void run() { search(0); } });
        }
    }

    private int dp(int v) { return Math.round(v * getResources().getDisplayMetrics().density); }
    private TextView text(String t, int size, int colour) {
        TextView v = new TextView(this);
        v.setText(t);
        v.setTextColor(colour);
        v.setTextSize(TypedValue.COMPLEX_UNIT_SP, size);
        v.setGravity(Gravity.CENTER);
        v.setPadding(0, dp(6), 0, dp(6));
        box.addView(v, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return v;
    }
    private static GradientDrawable plate(int fill, int line) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(fill);
        d.setStroke(3, line);
        return d;
    }
    @SuppressWarnings("deprecation")
    private Button button(String t, final Runnable r) {
        Button v = new Button(this);
        v.setText(t);
        v.setTextColor(Color.BLACK);
        v.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        StateListDrawable d = new StateListDrawable();
        GradientDrawable on = plate(Color.rgb(255, 208, 96), Color.rgb(210, 150, 30));
        d.addState(new int[] {android.R.attr.state_pressed}, on);
        d.addState(new int[] {android.R.attr.state_focused}, on);
        d.addState(new int[] {}, plate(Color.rgb(196, 170, 110), Color.rgb(120, 95, 45)));
        v.setBackgroundDrawable(d);
        v.setPadding(dp(16), dp(10), dp(16), dp(10));
        v.setOnClickListener(new View.OnClickListener() { @Override public void onClick(View x) { r.run(); } });
        LinearLayout.LayoutParams l = new LinearLayout.LayoutParams(dp(460), ViewGroup.LayoutParams.WRAP_CONTENT);
        l.topMargin = dp(10);
        box.addView(v, l);
        return v;
    }

    /** Folders an IPA is usually put in, without asking for a permission: own folder, shared storage and USB drives where they are readable. */
    private static List<File> find(Context c, String name) {
        LinkedHashSet<File> roots = new LinkedHashSet<File>();
        roots.add(c.getExternalFilesDir(null));
        roots.add(Environment.getExternalStorageDirectory());
        roots.add(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS));
        roots.addAll(places(c));
        for (String m : new String[] {"/mnt/usbdrive", "/mnt/usb_storage", "/storage"}) {
            roots.add(new File(m));
            File[] sub = new File(m).listFiles();
            if (sub != null) for (File f : sub) if (f.isDirectory()) { roots.add(f); roots.add(new File(f, "Download")); }
        }
        List<File> r = new ArrayList<File>();
        LinkedHashSet<String> seen = new LinkedHashSet<String>();
        for (File d : roots) {
            File[] l = d == null ? null : d.listFiles();
            if (l != null) for (File f : l) if (f.getName().toLowerCase(Locale.ROOT).matches(name) && f.isFile() && seen.add(f.getName() + f.length())) r.add(f); // the name first: a slow drive takes long to answer for every single file
        }
        return r;
    }
    private List<File> find() { return find(this, ".*\\.ipa"); }
    private static String mark(File f) { return f.getName().substring(f.getName().lastIndexOf('.') + 1).toLowerCase(Locale.ROOT) + " " + f.length(); }
    /** The voice pack SpeechPackage.deu, .fra, .esp, .ita or .int in one of these folders that is not built in yet; the one in the language of the device goes first. */
    static File newVoice(Context c) {
        File dir = gameDir(c), r = null;
        if (dir == null) return null;
        String l = Locale.getDefault().getLanguage(), want = l.equals("de") ? "deu" : l.equals("fr") ? "fra" : l.equals("es") ? "esp" : l.equals("it") ? "ita" : "int";
        for (File f : find(c, "speechpackage\\.(deu|fra|esp|ita|int)")) if (r == null || f.getName().toLowerCase(Locale.ROOT).endsWith(want)) r = f;
        if (r == null || r.length() < 1 << 20) return null;
        byte[] b = new byte[64];
        try {
            java.io.FileInputStream in = new java.io.FileInputStream(new File(dir, "voice.ok"));
            try { int n = in.read(b); if (n > 0 && new String(b, 0, n, "US-ASCII").trim().equals(mark(r))) return null; } finally { in.close(); }
        } catch (java.io.IOException e) { /* no pack built in yet */ }
        return r;
    }
    private static boolean voiceRun;
    /** Looks for a new voice pack beside the main thread, a busy drive can take many seconds to answer. Without one, "none" goes on. */
    private void startVoice(final Runnable none) {
        new Thread() { @Override public void run() {
            final File f = newVoice(ImportActivity.this), d = gameDir(ImportActivity.this);
            handler.post(new Runnable() { @Override public void run() { if (!isFinishing() && (f == null || d == null || !startVoice(f, d))) none.run(); } });
        } }.start();
    }
    private boolean startVoice(File f, File d) {
        try {
            int fd = ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY).detachFd();
            started = true;
            voiceRun = true;
            nStart(fd, d.getAbsolutePath(), getAssets(), mark(f));
        } catch (Exception e) { Log.w("BSI", "voice pack not opened", e); return false; }
        showProgress();
        return true;
    }
    private void play(boolean skipVoice) {
        startActivity(new Intent(this, MainActivity.class).putExtras(getIntent()).putExtra("skipVoice", skipVoice));
        finish();
    }
    private void search(final int error) {
        box.removeAllViews();
        text(getString(R.string.import_title), 26, Color.rgb(230, 190, 90));
        text(getString(R.string.import_searching), 18, Color.WHITE);
        new Thread() { @Override public void run() {
            final List<File> l = find();
            handler.post(new Runnable() { @Override public void run() { choose(l, error); } });
        } }.start();
    }
    private void choose(List<File> found, int error) {
        if (isFinishing()) return;
        box.removeAllViews();
        text(getString(R.string.import_title), 26, Color.rgb(230, 190, 90));
        if (error != 0) {
            int id = getResources().getIdentifier("import_error_" + error, "string", getPackageName());
            text(getString(id != 0 ? id : R.string.import_error_6), 18, Color.rgb(255, 140, 110));
        }
        boolean picker = Build.VERSION.SDK_INT >= 19 && pickIntent().resolveActivity(getPackageManager()) != null;
        if (found.isEmpty()) text(getString(picker ? R.string.import_pick : R.string.import_copy), 18, Color.WHITE);
        else text(getString(R.string.import_found), 18, Color.WHITE);
        first = null;
        for (final File f : found) {
            Button x = button(f.getName(), new Runnable() { @Override public void run() { start(f); } });
            if (first == null) first = x;
        }
        if (picker) {
            Button x = button(getString(R.string.import_choose), new Runnable() { @Override public void run() { startActivityForResult(pickIntent(), 1); } });
            if (first == null) first = x;
        }
        Button again = button(getString(R.string.import_again), new Runnable() { @Override public void run() { search(0); } });
        if (first == null) first = again;
        text(getString(R.string.voice_hint), 14, Color.rgb(170, 170, 170));
        first.requestFocus();
    }
    @TargetApi(19) private static Intent pickIntent() { return new Intent("android.intent.action.OPEN_DOCUMENT").addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"); }
    @Override protected void onActivityResult(int q, int r, Intent i) {
        if (q != 1 || r != RESULT_OK || i == null || i.getData() == null) return;
        try {
            Uri u = i.getData();
            start(getContentResolver().openFileDescriptor(u, "r"));
        } catch (Exception e) { Log.w("BSI", "file not opened", e); search(9); }
    }
    private void start(File f) {
        try { start(ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY)); }
        catch (Exception e) { Log.w("BSI", "file not opened", e); search(6); }
    }
    private void start(ParcelFileDescriptor f) {
        started = true;
        voiceRun = false;
        File dir = target(this);
        Log.i("BSI", "import into " + dir);
        nStart(f.detachFd(), dir.getAbsolutePath(), getAssets(), null);
        showProgress();
    }
    private void showProgress() {
        box.removeAllViews();
        first = null;
        text(getString(voiceRun ? R.string.voice_title : R.string.import_title), 26, Color.rgb(230, 190, 90));
        text(getString(voiceRun ? R.string.voice_running : R.string.import_running), 18, Color.WHITE);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        box.addView(bar, new LinearLayout.LayoutParams(dp(460), dp(28)));
        status = text("", 20, Color.rgb(255, 208, 96));
        handler.post(tick);
    }
    /** The game itself is complete, so it can be played without the pack too. */
    private void voiceFailed(int error) {
        box.removeAllViews();
        text(getString(R.string.voice_title), 26, Color.rgb(230, 190, 90));
        text(getString(error == 7 ? R.string.voice_space : R.string.voice_error), 18, Color.rgb(255, 140, 110));
        first = button(getString(R.string.voice_without), new Runnable() { @Override public void run() { play(true); } });
        button(getString(R.string.voice_retry), new Runnable() { @Override public void run() { startVoice(new Runnable() { @Override public void run() { play(true); } }); } });
        first.requestFocus();
    }
    private final Runnable tick = new Runnable() { @Override public void run() {
        int r = nResult();
        if (r == RUNNING) {
            bar.setProgress(nPermille());
            status.setText(nPermille() / 10 + " %");
            handler.postDelayed(this, 400);
        } else if (isFinishing()) return;
        else if (r == 0 && gameDir(ImportActivity.this) != null) {
            startVoice(new Runnable() { @Override public void run() { play(false); } });
        } else if (voiceRun) voiceFailed(r);
        else search(r == 0 ? 6 : r);
    } };

    /** The buttons of a controller work like the enter key, B goes back. */
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int k = e.getKeyCode();
        if (k == KeyEvent.KEYCODE_BUTTON_A || k == KeyEvent.KEYCODE_BUTTON_START) {
            View f = getCurrentFocus();
            if (e.getAction() == KeyEvent.ACTION_UP) {
                if (f instanceof Button) f.performClick();
                else if (first != null) first.requestFocus(); // after a touch nothing is selected yet
            }
            return true;
        }
        if (k == KeyEvent.KEYCODE_BUTTON_B) { if (e.getAction() == KeyEvent.ACTION_UP) onBackPressed(); return true; }
        return super.dispatchKeyEvent(e);
    }
    /** An import keeps running in the background. */
    @Override public void onBackPressed() { if (nResult() == RUNNING) moveTaskToBack(true); else super.onBackPressed(); }
    @Override protected void onDestroy() { super.onDestroy(); handler.removeCallbacks(tick); }
}
