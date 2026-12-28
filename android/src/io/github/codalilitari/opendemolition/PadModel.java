// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

/** Layout in physical screen pixels, excluding system insets. Pointer IDs
 * can be sparse or recycled. Only the active positions determine the buttons. */
final class PadModel {
    static final int UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3;
    static final int A = 4, B = 5, X = 6, Y = 7, L = 8, R = 9, START = 10, COUNT = 11;
    final float[] x = new float[COUNT], y = new float[COUNT];
    float unit;
    private float cx, cy;
    private int mask;

    private void place(int i, float px, float py) {
        x[i] = px;
        y[i] = py;
    }

    void layout(float left, float top, float right, float bottom) {
        unit = Math.max(0, Math.min((right - left) / 13.4f, (bottom - top) / 7.8f));
        cx = left + unit * 2.85f;
        cy = bottom - unit * 2.85f;
        float rx = right - unit * 2.85f;
        float d = unit * 1.49f;
        place(UP, cx, cy - d);
        place(DOWN, cx, cy + d);
        place(LEFT, cx - d, cy);
        place(RIGHT, cx + d, cy);
        place(A, rx, cy + d);
        place(B, rx + d, cy);
        place(X, rx - d, cy);
        place(Y, rx, cy - d);
        place(L, cx, cy - 3.6f * unit);
        place(R, rx, cy - 3.6f * unit);
        place(START, (left + right) * 0.5f, top + 1.1f * unit);
    }

    float radius(int i) {
        if (i == START) return unit * .77f;
        return unit * (i < A ? .77f : .93f);
    }

    int hit(float px, float py) {
        if (unit <= 0) return 0;
        float dx = (px - cx) / unit, dy = (py - cy) / unit;
        float len = dx * dx + dy * dy;
        if (len <= 2.48f * 2.48f) {
            if (len < .32f * .32f) return 0;
            int bits = 0;
            if (Math.abs(dx) > Math.abs(dy) * .48f) bits |= 1 << (dx > 0 ? RIGHT : LEFT);
            if (Math.abs(dy) > Math.abs(dx) * .48f) bits |= 1 << (dy > 0 ? DOWN : UP);
            return bits;
        }
        for (int i = A; i < COUNT; i++) {
            float u = px - x[i], v = py - y[i], r = radius(i) + .11f * unit;
            if (u * u + v * v <= r * r) return 1 << i;
        }
        return 0;
    }

    interface KeySink { void send(int id, boolean down); }

    boolean update(int next, KeySink sink) {
        int delta = next ^ mask;
        if (delta == 0) return false;
        mask = next;
        for (int i = 0; i < COUNT; i++) {
            if ((delta & (1 << i)) != 0) sink.send(i, pressed(i));
        }
        return true;
    }

    boolean pressed(int i) { return (mask & (1 << i)) != 0; }
}
