// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import android.os.Build;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;

/** Leave buttons inside the display's safe area in either landscape orientation. */
final class ScreenInsets {
    private ScreenInsets() {}

    static WindowInsets apply(View v, WindowInsets insets) {
        if (Build.VERSION.SDK_INT >= 30) {
            android.graphics.Insets pad = insets.getInsets(WindowInsets.Type.systemBars()
                | WindowInsets.Type.displayCutout() | WindowInsets.Type.systemGestures());
            v.setPadding(pad.left, pad.top, pad.right, pad.bottom);
        } else {
            applyLegacy(v, insets);
        }
        return insets;
    }

    @SuppressWarnings("deprecation")  // Android 9 and 10
    private static void applyLegacy(View v, WindowInsets insets) {
        DisplayCutout cutout = insets.getDisplayCutout();
        int left = insets.getSystemWindowInsetLeft(), right = insets.getSystemWindowInsetRight();
        int top = insets.getSystemWindowInsetTop(), bottom = insets.getSystemWindowInsetBottom();
        if (cutout != null) {
            left = Math.max(left, cutout.getSafeInsetLeft());
            right = Math.max(right, cutout.getSafeInsetRight());
            top = Math.max(top, cutout.getSafeInsetTop());
            bottom = Math.max(bottom, cutout.getSafeInsetBottom());
        }
        v.setPadding(left, top, right, bottom);
    }
}
