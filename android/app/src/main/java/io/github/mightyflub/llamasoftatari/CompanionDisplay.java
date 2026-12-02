package io.github.mightyflub.llamasoftatari;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;

/**
 * The second screen of a dual-screen handheld (Ayn Thor: the 3.92" touch screen under the main one). Android
 * shows it to apps as a second Display; we put a Presentation there holding one SurfaceView and hand its Surface to
 * the native side (android_display.cpp), which draws the settings panel into it (companion.cpp). Touches on it go
 * back the same way. The Presentation never takes focus: the pad's buttons stay with the game.
 *
 * Displays coming and going (the screen turned off, an external monitor) are followed while the app is in front.
 */
final class CompanionDisplay implements DisplayManager.DisplayListener {
    private static final String TAG = "llamasoft";

    static native void nativeSetSurface(Object surface, int width, int height);
    static native void nativeTouch(float x, float y, int phase);

    private final Activity activity;
    private final DisplayManager displays;
    private Screen screen;
    private boolean started;

    CompanionDisplay(Activity activity) {
        this.activity = activity;
        this.displays = (DisplayManager) activity.getSystemService(Context.DISPLAY_SERVICE);
    }

    void start() {
        if (started || displays == null) return;
        started = true;
        displays.registerDisplayListener(this, new Handler(Looper.getMainLooper()));
        update();
    }

    void stop() {
        if (!started) return;
        started = false;
        displays.unregisterDisplayListener(this);
        dismiss();
    }

    @Override public void onDisplayAdded(int id) { update(); }
    @Override public void onDisplayRemoved(int id) { update(); }
    @Override public void onDisplayChanged(int id) { update(); }

    // The second screen: a presentation display if there is one, else any other display that is on.
    private Display pick() {
        for (Display d : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION))
            if (usable(d)) return d;
        for (Display d : displays.getDisplays())
            if (usable(d)) return d;
        return null;
    }

    private boolean usable(Display d) {
        Display mine = activity.getWindowManager().getDefaultDisplay();
        return d != null && d.getDisplayId() != mine.getDisplayId() && d.getState() != Display.STATE_OFF;
    }

    private void update() {
        Display want = started ? pick() : null;
        if (screen != null && (want == null || screen.getDisplay().getDisplayId() != want.getDisplayId())) dismiss();
        if (want != null && screen == null) {
            try {
                screen = new Screen(activity, want);
                screen.show();
                Log.i(TAG, "second screen: " + want.getName() + " (display " + want.getDisplayId() + ")");
            } catch (RuntimeException e) {  // (WindowManager.InvalidDisplayException and friends)
                Log.w(TAG, "second screen not usable: " + e);
                screen = null;
            }
        }
    }

    private void dismiss() {
        if (screen == null) return;
        try {
            screen.dismiss();
        } catch (RuntimeException e) {
            Log.w(TAG, "second screen: " + e);
        }
        screen = null;
        try {
            nativeSetSurface(null, 0, 0);
        } catch (UnsatisfiedLinkError e) {
            // (the native library didn't load: SDL shows its own error)
        }
    }

    private static final class Screen extends Presentation implements SurfaceHolder.Callback, View.OnTouchListener {
        Screen(Context outer, Display display) {
            super(outer, display);
        }

        @Override
        protected void onCreate(Bundle savedInstanceState) {
            super.onCreate(savedInstanceState);
            Window w = getWindow();
            if (w != null) {
                w.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            }
            SurfaceView view = new SurfaceView(getContext());
            view.getHolder().addCallback(this);
            view.setOnTouchListener(this);
            setContentView(view);
        }

        @Override public void surfaceCreated(SurfaceHolder holder) {}

        @Override
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            try {
                nativeSetSurface(holder.getSurface(), width, height);
            } catch (UnsatisfiedLinkError e) {
                Log.w(TAG, "second screen: no native side");
            }
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            try {
                nativeSetSurface(null, 0, 0);
            } catch (UnsatisfiedLinkError e) {
                // (as above)
            }
        }

        @Override
        public boolean onTouch(View v, MotionEvent e) {
            int phase;
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN: phase = 0; break;
                case MotionEvent.ACTION_MOVE: phase = 1; break;
                case MotionEvent.ACTION_UP: case MotionEvent.ACTION_CANCEL: phase = 2; break;
                default: return true;  // (a second finger: the panel follows the first)
            }
            try {
                nativeTouch(e.getX(), e.getY(), phase);
            } catch (UnsatisfiedLinkError err) {
                // (as above)
            }
            if (phase == 2) v.performClick();
            return true;
        }
    }
}
