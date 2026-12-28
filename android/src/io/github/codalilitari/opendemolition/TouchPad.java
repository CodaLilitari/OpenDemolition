// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;

/** Touches drive the same SDL keyboard bindings as the desktop player. */
final class TouchPad extends View implements PadModel.KeySink {
    private static final int[] KEYS = {
        KeyEvent.KEYCODE_W, KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_D,
        KeyEvent.KEYCODE_J, KeyEvent.KEYCODE_K, KeyEvent.KEYCODE_U, KeyEvent.KEYCODE_I,
        KeyEvent.KEYCODE_Q, KeyEvent.KEYCODE_E, KeyEvent.KEYCODE_ENTER
    };
    private static final String[] NAMES = {"▲", "▼", "◀", "▶", "A", "B", "X", "Y", "L", "R", "START"};
    private final PadModel pad = new PadModel();
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG);

    TouchPad(Context context) {
        super(context);
        setFocusable(false);
        setKeepScreenOn(true);
        brush.setTextAlign(Paint.Align.CENTER);
        brush.setTypeface(Typeface.DEFAULT_BOLD);
    }

    @Override public WindowInsets onApplyWindowInsets(WindowInsets insets) {
        return ScreenInsets.apply(this, insets);
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        release();
        pad.layout(getPaddingLeft(), getPaddingTop(),
                   getWidth() - getPaddingRight(), getHeight() - getPaddingBottom());
        invalidate();
    }

    @Override protected void onDraw(Canvas canvas) {
        for (int i = 0; i < PadModel.COUNT; i++) {
            boolean pressed = pad.pressed(i);
            float x = pad.x[i], y = pad.y[i], radius = pad.radius(i);
            brush.setColor(pressed ? 0xdfffc266 : 0x75101826);
            brush.setStyle(Paint.Style.FILL);
            canvas.drawCircle(x, y, radius, brush);
            brush.setStyle(Paint.Style.STROKE);
            brush.setStrokeWidth(Math.max(1, .037f * pad.unit));
            brush.setColor(pressed || i == PadModel.A ? 0xeaffc266 : 0xacddeaff);
            canvas.drawCircle(x, y, radius, brush);
            brush.setStyle(Paint.Style.FILL);
            brush.setColor(pressed ? 0xff101523 : 0xefffffff);
            brush.setTextSize(radius * (i == PadModel.START ? .44f : .81f));
            canvas.drawText(NAMES[i], x, y - (brush.descent() + brush.ascent()) / 2, brush);
        }
    }

    @Override public void send(int id, boolean down) {
        if (down) SDLActivity.onNativeKeyDown(KEYS[id]);
        else SDLActivity.onNativeKeyUp(KEYS[id]);
    }

    void release() {
        if (pad.update(0, this)) invalidate();
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_CANCEL || action == MotionEvent.ACTION_UP) {
            release();
            return true;
        }
        int lifted = action == MotionEvent.ACTION_POINTER_UP ? event.getActionIndex() : -1;
        int held = 0;
        for (int i = 0; i < event.getPointerCount(); i++) {
            if (i != lifted) held |= pad.hit(event.getX(i), event.getY(i));
        }
        if (pad.update(held, this)) invalidate();
        return true;
    }
}
