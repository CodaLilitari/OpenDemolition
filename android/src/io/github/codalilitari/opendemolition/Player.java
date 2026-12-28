// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;

import org.libsdl.app.SDLActivity;

/** The player runs in its own process. Each launch starts with clean C globals. */
public final class Player extends SDLActivity {
    private TouchPad pad;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (!mBrokenLibraries && mLayout != null
                && !getIntent().getBooleanExtra("startup", false) && getIntent().getBooleanExtra("touch", true)) {
            pad = new TouchPad(this);
            mLayout.addView(pad, -1, -1);
        }
    }

    // SDL invokes this on SDLThread. Keep the original descriptor alive for the
    // whole call. Native code duplicates it and owns only the duplicate.
    @Override protected void main() {
        Intent intent = getIntent();
        ClipData clip = intent.getClipData();
        Uri uri = clip != null && clip.getItemCount() == 1 ? clip.getItemAt(0).getUri() : null;
        if (uri == null || !"content".equals(uri.getScheme())) {
            setResult(RESULT_FIRST_USER);
            return;
        }
        try (ParcelFileDescriptor disc = getContentResolver().openFileDescriptor(uri, "r")) {
            Launcher.check(disc);
            if (isFinishing() || isDestroyed()) return;
            String[] args = PlayerOptions.arguments(disc.getFd(), getFilesDir(),
                intent.getBooleanExtra("double", false), intent.getBooleanExtra("picture", false),
                intent.getBooleanExtra("sound", false), intent.getBooleanExtra("movies", false),
                intent.getBooleanExtra("startup", false));
            int code = nativeRunMain(getMainSharedObject(), getMainFunction(), args);
            setResult(code == 0 ? RESULT_OK : RESULT_FIRST_USER);
        } catch (Exception e) {
            setResult(RESULT_FIRST_USER);
        }
    }

    @Override protected void onPause() {
        if (pad != null) pad.release();
        super.onPause();
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        if (!focused && pad != null) pad.release();
        super.onWindowFocusChanged(focused);
    }

    @Override protected void onDestroy() {
        if (pad != null) pad.release();
        super.onDestroy();
        // SDL does not support re-entering this executable. Only retire
        // the private player process, never the document picker process.
        if (android.app.Application.getProcessName().equals(getPackageName() + ":player")) System.exit(0);
    }
}
