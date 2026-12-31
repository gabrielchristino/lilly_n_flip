package com.paoebyte.lillyflip;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.Intent;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.view.DisplayCutout;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.window.OnBackInvokedDispatcher;

public final class MainActivity extends Activity {
    private GameView game;
    private Social social;
    private int buttons, axes;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams p = getWindow().getAttributes();
            p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(p);
        }
        game = new GameView(this);
        setContentView(game);
        game.connect(social = new Social(this, game));
        if (state == null) social.open(getIntent());
        game.setOnApplyWindowInsetsListener((v, insets) -> {
            Rect r = new Rect();
            if (Build.VERSION.SDK_INT >= 28) {
                DisplayCutout cut = insets.getDisplayCutout();
                if (cut != null) r.set(cut.getSafeInsetLeft(), cut.getSafeInsetTop(), cut.getSafeInsetRight(), cut.getSafeInsetBottom());
            }
            game.setInsets(r.left, r.top, r.right, r.bottom);
            return insets;
        });
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::back);
        }
        game.requestFocus();
    }

    @Override protected void onResume() { super.onResume(); game.resume(); social.resume(); }
    @Override protected void onPause() { buttons = axes = 0; game.suspend(); social.pause(); super.onPause(); }
    @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); social.open(i); }
    @SuppressWarnings("deprecation")
    @Override protected void onActivityResult(int request, int result, Intent data) { super.onActivityResult(request, result, data); social.result(request); }
    @Override public void onWindowFocusChanged(boolean focus) { super.onWindowFocusChanged(focus); if (focus) hideBars(); }

    private void back() { if (!game.back()) moveTaskToBack(true); }
    /** So ate o Android 12; do 13 em diante vale o callback registrado em onCreate. */
    @SuppressWarnings("deprecation") @SuppressLint("GestureBackNavigation")
    @Override public void onBackPressed() { back(); }

    @SuppressWarnings("deprecation")
    private void hideBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController c = getWindow().getInsetsController();
            if (c == null) return;
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
    }

    private static int keyFor(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_LEFT: return Core.LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return Core.RIGHT;
            case KeyEvent.KEYCODE_DPAD_UP: return Core.UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: return Core.DOWN;
            case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_DPAD_CENTER: case KeyEvent.KEYCODE_Z: case KeyEvent.KEYCODE_SPACE: return Core.A;
            case KeyEvent.KEYCODE_BUTTON_B: case KeyEvent.KEYCODE_BUTTON_X: case KeyEvent.KEYCODE_X: return Core.B;
            case KeyEvent.KEYCODE_BUTTON_START: case KeyEvent.KEYCODE_ENTER: return Core.START;
            case KeyEvent.KEYCODE_BUTTON_SELECT: case KeyEvent.KEYCODE_TAB: return Core.SELECT;
            case KeyEvent.KEYCODE_BUTTON_L1: case KeyEvent.KEYCODE_Q: return Core.L;
            case KeyEvent.KEYCODE_BUTTON_R1: case KeyEvent.KEYCODE_W: return Core.R;
            default: return 0;
        }
    }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int k = keyFor(e.getKeyCode());
        if (k == 0) return super.dispatchKeyEvent(e);
        if (e.getAction() == KeyEvent.ACTION_DOWN) buttons |= k; else if (e.getAction() == KeyEvent.ACTION_UP) buttons &= ~k;
        game.setPadKeys(buttons | axes);
        return true;
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (!e.isFromSource(InputDevice.SOURCE_JOYSTICK) || e.getAction() != MotionEvent.ACTION_MOVE) return super.dispatchGenericMotionEvent(e);
        float x = strongest(e, MotionEvent.AXIS_X, MotionEvent.AXIS_HAT_X), y = strongest(e, MotionEvent.AXIS_Y, MotionEvent.AXIS_HAT_Y);
        axes = (x < -.5f ? Core.LEFT : x > .5f ? Core.RIGHT : 0) | (y < -.5f ? Core.UP : y > .5f ? Core.DOWN : 0);
        game.setPadKeys(buttons | axes);
        return true;
    }

    private static float strongest(MotionEvent e, int a, int b) {
        float x = e.getAxisValue(a), y = e.getAxisValue(b);
        return Math.abs(x) > Math.abs(y) ? x : y;
    }
}
