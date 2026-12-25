package com.ast.bioshockios;

import android.app.Activity;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.SurfaceTexture;
import android.graphics.Typeface;
import android.graphics.drawable.BitmapDrawable;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.media.SoundPool;
import android.os.Handler;
import android.os.Looper;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.text.TextUtils;
import android.util.Log;
import android.util.SparseArray;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import java.io.File;
import java.util.ArrayList;
import java.util.HashMap;

/**
 * The game draws its main menu, its films and a few texts with iOS views. Each of those views has a counterpart here.
 * The native side (ui.cpp) sends small commands from the game's main thread, they are carried out in one go on Android's.
 */
final class Ui {
    static final int VIEW = 0, IMAGE = 1, BUTTON = 2, LABEL = 3, MOVIE = 4;
    static final int MAKE = 0, FRAME = 1, ADD = 2, REMOVE = 3, HIDDEN = 4, ALPHA = 5, ENABLED = 6, LIGHT = 7, ALIGN = 8, BACK = 9, COLOR = 10, TEXT = 11,
        PICTURE = 12, PICTURE_LIT = 13, FONT = 14, LINES = 15, MODE = 16, FREE = 17, PLAY = 18, PAUSE = 19, STOP = 20, LOOP = 21, OPEN = 22, FRONT = 23, COLOR_OFF = 24, COLOR_LIT = 25, GLIDE = 26, SKIP = 27;

    static native void nControl(int id, int event);
    static native void nMovie(int id, int event);

    private static final class Cmd { int op, id; float a, b, c, d; String s; }
    private static final Handler handler = new Handler(Looper.getMainLooper());
    private static ArrayList<Cmd> queue = new ArrayList<Cmd>();
    private static final SparseArray<Node> nodes = new SparseArray<Node>();
    private static FrameLayout root;
    private static float scale = 1;
    private static boolean quiet;

    static void start(Activity a, FrameLayout f) { root = f; }
    static void size(float pointsHigh, int pixels) { float s = pixels / pointsHigh; if (s != scale) { scale = s; for (int i = 0; i < nodes.size(); i++) { nodes.valueAt(i).place(); nodes.valueAt(i).style(); } } }
    static void quiet(boolean q) { quiet = q; }

    /** From the game: any thread. */
    static void cmd(int op, int id, float a, float b, float c, float d, String s) {
        Cmd x = new Cmd(); x.op = op; x.id = id; x.a = a; x.b = b; x.c = c; x.d = d; x.s = s;
        synchronized (Ui.class) { queue.add(x); if (queue.size() == 1) handler.post(run); }
    }
    private static final Runnable run = new Runnable() { @Override public void run() {
        ArrayList<Cmd> l;
        synchronized (Ui.class) { l = queue; queue = new ArrayList<Cmd>(); }
        for (Cmd c : l) {
            try { one(c); } catch (RuntimeException e) { Log.w("BSI", "view command " + c.op, e); }
        }
    } };

    private static void one(Cmd c) {
        Node n = nodes.get(c.id);
        if (c.op == MAKE) { if (n == null) nodes.put(c.id, new Node(c.id, (int) c.a)); return; }
        if (n == null) return;
        switch (c.op) {
            case GLIDE: n.glide = c.a; n.glideDelay = c.b; break;
            case SKIP: n.skip = (int) (c.a * 1000); break;
            case FRAME: {
                float dx = (n.x - c.a) * scale, dy = (n.y - c.b) * scale;
                n.x = c.a; n.y = c.b; n.w = c.c; n.h = c.d; n.place();
                n.view.animate().cancel(); n.view.setTranslationX(0); n.view.setTranslationY(0);
                if (n.glide > 0) {
                    n.view.setTranslationX(dx); n.view.setTranslationY(dy);
                    n.view.animate().translationX(0).translationY(0).setStartDelay((long) (n.glideDelay * 1000)).setDuration((long) (n.glide * 1000));
                }
                n.glide = 0;
                break;
            }
            case ADD: {
                n.detach();
                Node p = c.a == 0 ? null : nodes.get((int) c.a);
                ViewGroup g = p == null ? root : p.group();
                if (g != null) { int at = (int) c.b; if (at < 0 || at > g.getChildCount()) g.addView(n.view, n.params(g)); else g.addView(n.view, at, n.params(g)); }
                break;
            }
            case REMOVE: n.detach(); break;
            case FREE: n.detach(); n.close(); nodes.remove(c.id); break;
            case HIDDEN: n.view.setVisibility(c.a != 0 ? View.INVISIBLE : View.VISIBLE); break;
            case ALPHA: if (c.b > 0) n.view.animate().alpha(c.a).setStartDelay((long) (c.c * 1000)).setDuration((long) (c.b * 1000)); else { n.view.animate().cancel(); n.view.setAlpha(c.a); } break;
            case ENABLED: n.enabled = c.a != 0; n.style(); break;
            case LIGHT: n.lit = c.a != 0; n.style(); break;
            case ALIGN: n.align = (int) c.a; n.style(); break;
            case BACK: n.view.setBackgroundColor(colour(c)); break;
            case COLOR: n.colour = colour(c); n.style(); break;
            case COLOR_OFF: n.colourOff = colour(c); n.style(); break;
            case COLOR_LIT: n.colourLit = colour(c); n.style(); break;
            case TEXT: n.text = c.s; n.style(); break;
            case PICTURE: n.picture = c.s; n.style(); break;
            case PICTURE_LIT: n.pictureLit = c.s; n.style(); break;
            case FONT: n.font = c.s; n.size = c.a; n.style(); break;
            case LINES: n.lines = (int) c.a; n.style(); break;
            case MODE: n.mode = (int) c.a; n.style(); break;
            case FRONT: n.view.bringToFront(); break;
            case OPEN: n.path = c.s; break;
            case PLAY: n.wantPlay = true; n.movie(); break;
            case PAUSE: n.wantPlay = false; if (n.player != null && n.ready && n.player.isPlaying()) n.player.pause(); break;
            case STOP: n.wantPlay = false; n.close(); break;
            case LOOP: n.loop = c.a != 0; if (n.player != null) n.player.setLooping(n.loop); break;
            default:
        }
    }
    private static int colour(Cmd c) { return Color.argb(Math.round(c.d * 255), Math.round(c.a * 255), Math.round(c.b * 255), Math.round(c.c * 255)); }

    private static final class Node implements TextureView.SurfaceTextureListener, View.OnTouchListener {
        final int id, kind;
        final View view;
        float x, y, w, h, size = 17;
        int align, colour = Color.BLACK, colourOff, colourLit, lines = 1, mode;
        boolean enabled = true, lit, loop, wantPlay, ready;
        float glide, glideDelay; int skip;
        String text, picture, pictureLit, font, path;
        MediaPlayer player; Surface surface;

        Node(int id, int kind) {
            this.id = id; this.kind = kind; if (kind == BUTTON) colour = Color.WHITE;
            Activity a = (Activity) root.getContext();
            if (kind == IMAGE) view = new ImageView(a);
            else if (kind == BUTTON || kind == LABEL) { TextView t = new TextView(a); t.setIncludeFontPadding(false); view = t; if (kind == BUTTON) t.setOnTouchListener(this); }
            else if (kind == MOVIE) { FrameLayout f = new FrameLayout(a); f.setBackgroundColor(Color.BLACK); TextureView t = new TextureView(a); t.setSurfaceTextureListener(this); f.addView(t, new FrameLayout.LayoutParams(-1, -1, Gravity.CENTER)); view = f; }
            else view = new FrameLayout(a);
        }
        ViewGroup group() { return view instanceof ViewGroup ? (ViewGroup) view : (ViewGroup) view.getParent(); }
        FrameLayout.LayoutParams params(Object parent) {
            if (parent == root) return new FrameLayout.LayoutParams(-1, -1); // the game's window is upright, iOS turns it and never cuts anything off
            FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(Math.round(w * scale), Math.round(h * scale), Gravity.TOP | Gravity.LEFT);
            p.leftMargin = Math.round(x * scale); p.topMargin = Math.round(y * scale);
            return p;
        }
        void place() { if (view.getParent() != null) view.setLayoutParams(params(view.getParent())); }
        void detach() { ViewGroup p = (ViewGroup) view.getParent(); if (p != null) p.removeView(view); }
        @SuppressWarnings("deprecation") void style() {
            if (view instanceof ImageView) {
                ImageView v = (ImageView) view;
                v.setScaleType(mode == 1 ? ImageView.ScaleType.FIT_CENTER : mode == 2 ? ImageView.ScaleType.CENTER_CROP : mode == 4 ? ImageView.ScaleType.CENTER : ImageView.ScaleType.FIT_XY);
                v.setImageBitmap(picture == null ? null : bitmap(picture));
            } else if (view instanceof TextView) {
                TextView v = (TextView) view;
                if (!TextUtils.equals(v.getText(), text == null ? "" : text)) v.setText(text);
                v.setTypeface(face(font));
                v.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, size * scale);
                v.setTextColor(!enabled && colourOff != 0 ? colourOff : lit && colourLit != 0 ? colourLit : lit && picture == null && pictureLit == null ? 0xffffd060 : colour);
                v.setGravity((kind == BUTTON || align == 1 ? Gravity.CENTER_HORIZONTAL : align == 2 ? Gravity.RIGHT : Gravity.LEFT) | Gravity.CENTER_VERTICAL);
                if (lines == 1) { v.setSingleLine(true); } else { v.setSingleLine(false); v.setMaxLines(lines <= 0 ? 1000 : lines); }
                if (kind == BUTTON) {
                    String p = lit && pictureLit != null ? pictureLit : picture;
                    Bitmap b = p == null ? null : bitmap(p);
                    BitmapDrawable d = b == null ? null : new BitmapDrawable(v.getResources(), b);
                    // iOS darkens the pressed button, a controller has to see its choice: the selected one gets brighter instead
                    if (d != null && lit && pictureLit == null) d.setColorFilter(0xffffd060, android.graphics.PorterDuff.Mode.MULTIPLY);
                    if (d != null && !enabled) d.setAlpha(120);
                    v.setBackgroundDrawable(d);
                    v.setPadding(0, 0, 0, 0);
                }
            }
        }
        @Override public boolean onTouch(View v, MotionEvent e) {
            if (!enabled) return true;
            int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) nControl(id, 1);
            else if (a == MotionEvent.ACTION_UP) { boolean in = e.getX() >= 0 && e.getY() >= 0 && e.getX() < v.getWidth() && e.getY() < v.getHeight(); nControl(id, in ? 1 << 6 : 1 << 7); }
            else if (a == MotionEvent.ACTION_CANCEL) nControl(id, 1 << 8);
            return true;
        }
        // ---- films
        void movie() {
            if (path == null || surface == null) return;
            if (player != null) { if (ready) player.start(); return; }
            try {
                player = new MediaPlayer();
                ready = false;
                player.setDataSource(path);
                player.setSurface(surface);
                player.setLooping(loop);
                player.setScreenOnWhilePlaying(false);
                if (quiet) player.setVolume(0, 0);
                player.setOnPreparedListener(new MediaPlayer.OnPreparedListener() { @Override public void onPrepared(MediaPlayer m) { ready = true; if (skip > 0) m.seekTo(skip); if (wantPlay && !hidden) m.start(); nMovie(id, 1); } });
                player.setOnCompletionListener(new MediaPlayer.OnCompletionListener() { @Override public void onCompletion(MediaPlayer m) { if (!loop) nMovie(id, 2); } });
                player.setOnErrorListener(new MediaPlayer.OnErrorListener() { @Override public boolean onError(MediaPlayer m, int a, int b) { Log.w("BSI", "film error " + a + " " + b); nMovie(id, 3); return true; } });
                player.prepareAsync();
            } catch (Exception e) { Log.w("BSI", "film " + path, e); close(); nMovie(id, 3); }
        }
        void close() { if (player != null) { MediaPlayer p = player; player = null; ready = false; p.release(); } }
        @Override public void onSurfaceTextureAvailable(SurfaceTexture t, int w, int h) { surface = new Surface(t); if (player != null) player.setSurface(surface); else if (wantPlay) movie(); }
        @Override public void onSurfaceTextureSizeChanged(SurfaceTexture t, int w, int h) { }
        @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture t) { if (player != null) player.setSurface(null); if (surface != null) surface.release(); surface = null; return true; }
        @Override public void onSurfaceTextureUpdated(SurfaceTexture t) { }
    }
    private static boolean hidden;
    /** The app goes to the background or comes back. */
    static void background(boolean b) {
        hidden = b;
        for (int i = 0; i < nodes.size(); i++) { Node n = nodes.valueAt(i); if (n.player == null || !n.ready) continue; if (b) { if (n.player.isPlaying()) n.player.pause(); } else if (n.wantPlay) n.player.start(); }
    }

    // ---- pictures, fonts, sounds
    private static final HashMap<String, Bitmap> pictures = new HashMap<String, Bitmap>();
    private static Bitmap bitmap(String p) {
        Bitmap b = pictures.get(p);
        if (b == null) {
            if (pictures.size() > 24) pictures.clear();
            BitmapFactory.Options o = new BitmapFactory.Options();
            o.inScaled = false;
            b = BitmapFactory.decodeFile(p, o);
            if (b == null) Log.w("BSI", "picture not readable: " + p); else pictures.put(p, b);
        }
        return b;
    }
    private static final HashMap<String, Typeface> faces = new HashMap<String, Typeface>();
    private static synchronized Typeface face(String f) {
        if (f == null) return Typeface.DEFAULT;
        if (f.length() == 0) return Typeface.DEFAULT_BOLD;
        Typeface t = faces.get(f);
        if (t == null) {
            try { t = new File(f).isFile() ? Typeface.createFromFile(f) : Typeface.DEFAULT; } catch (RuntimeException e) { Log.w("BSI", "font not readable: " + f); t = Typeface.DEFAULT; }
            faces.put(f, t);
        }
        return t;
    }
    /** Size of a text in points, any thread. width <= 0: one line. Result: width * 65536 + height, both rounded up. */
    static int measure(String s, String font, float size, float width) {
        TextPaint p = new TextPaint(Paint.ANTI_ALIAS_FLAG);
        p.setTypeface(face(font));
        p.setTextSize(size * 4);
        float w = 0;
        for (String l : s.split("\n")) w = Math.max(w, p.measureText(l));
        int wide = width > 0 && w > width * 4 ? (int) (width * 4) : (int) Math.ceil(w) + 1;
        StaticLayout l = new StaticLayout(s, p, Math.max(wide, 1), Layout.Alignment.ALIGN_NORMAL, 1, 0, false);
        return Math.min((int) Math.ceil(wide / 4f), 0x7fff) << 16 | Math.min((int) Math.ceil(l.getHeight() / 4f), 0xffff);
    }
    private static SoundPool pool;
    private static final HashMap<String, Integer> sounds = new HashMap<String, Integer>();
    @SuppressWarnings("deprecation") static void sound(final String path, final boolean play) {
        handler.post(new Runnable() { @Override public void run() {
            if (pool == null) pool = new SoundPool(4, AudioManager.STREAM_MUSIC, 0);
            Integer n = sounds.get(path);
            if (n == null) { sounds.put(path, pool.load(path, 1)); if (play) handler.postDelayed(new Runnable() { @Override public void run() { sound(path, true); } }, 150); }
            else if (play && !quiet) pool.play(n, 1, 1, 1, 0, 1);
        } });
    }
    private Ui() { }
}
