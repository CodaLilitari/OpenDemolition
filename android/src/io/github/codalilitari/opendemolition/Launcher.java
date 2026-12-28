// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.FileDescriptor;
import java.io.IOException;
import java.util.Arrays;

/** Select a single read-only, seekable CHD. No directory scans or private copy. */
public final class Launcher extends Activity {
    private static final int PICK = 41, PLAY = 42, PICK_CHECK = 43, CHECK = 44;
    private static final int READ = Intent.FLAG_GRANT_READ_URI_PERMISSION;
    private static final int AMBER = 0xffffc266, INK = 0xff101523, TEXT = 0xffecf2ff, SOFT = 0xffbac7e1;
    private SharedPreferences prefs;
    private LinearLayout page;
    private Button play, choose, startup;
    private long previousLog = -1;
    private TextView message;
    private boolean opening;

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }

    private TextView text(String value, int size, int color, boolean bold, int above) {
        TextView view = new TextView(this);
        view.setText(value);
        view.setTextSize(size);
        view.setTextColor(color);
        view.setPadding(0, dp(above), 0, dp(4));
        if (bold) view.setTypeface(Typeface.DEFAULT_BOLD);
        view.setLineSpacing(dp(2), 1);
        page.addView(view, -1, -2);
        return view;
    }

    private Button button(String label, boolean primary, View.OnClickListener tap) {
        Button button = new Button(this);
        button.setText(label);
        button.setAllCaps(false);
        button.setTextSize(16);
        button.setTextColor(primary ? INK : TEXT);
        button.setOnClickListener(tap);
        button.setMinHeight(dp(52));
        button.setBackgroundTintList(ColorStateList.valueOf(primary ? AMBER : 0xff283550));
        page.addView(button, -1, -2);
        return button;
    }

    private void option(String name, String label, boolean initial) {
        CheckBox check = new CheckBox(this);
        check.setText(label);
        check.setTextSize(16);
        check.setTextColor(TEXT);
        check.setButtonTintList(ColorStateList.valueOf(AMBER));
        check.setMinHeight(dp(48));
        check.setChecked(prefs.getBoolean(name, initial));
        check.setOnCheckedChangeListener((b, value) -> prefs.edit().putBoolean(name, value).apply());
        page.addView(check, -1, -2);
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getSharedPreferences("local", MODE_PRIVATE);
        if (state != null) previousLog = state.getLong("previousLog", -1);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xff1f2c49, INK, 0xff11192b}));
        scroll.setOnApplyWindowInsetsListener(ScreenInsets::apply);
        page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER_VERTICAL);
        page.setPadding(dp(24), dp(18), dp(24), dp(24));
        scroll.addView(page, -1, -2);
        setContentView(scroll);

        text("ARM64   /   NATIVE C   /   PREVIEW", 12, AMBER, true, 10).setLetterSpacing(0.1f);
        text("OpenDemolition", 31, TEXT, true, 2);
        text("Choose your US V1.001 Dreamcast CHD from local storage. The player reads the original file in place.", 16, SOFT, false, 8);
        message = text("", 15, TEXT, true, 10);
        message.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        play = button("Play", true, v -> start(false));
        choose = button("Choose CHD and play", true, v -> pick(false));
        text("Player settings", 19, TEXT, true, 18);
        option("touch", "Touch controls", true);
        option("double", "Render at 1280 × 960", false);
        option("picture", "Smooth the final picture", false);
        option("sound", "48 kHz audio and 2 ms ramps", false);
        option("movies", "1080p movies on faster devices", false);
        startup = button("Run startup check", false, v -> start(true));
        text("Play the opening for about eight seconds with these settings. See drawing and audio counts without using your saves.", 15, SOFT, false, 3);
        text("Offline play", 19, TEXT, true, 15);
        text("Use touch or a gamepad. A confirms and accelerates. X brakes, B targets and Y looks back. R fires the laser and L fires a pickup. Start pauses.", 15, SOFT, false, 3);
        text("Save in the game before leaving. Saves stay in this app. Uninstalling or clearing app data removes them.", 15, SOFT, false, 6);
        showSelection();
    }

    private void showSelection() {
        boolean ready = !prefs.getString("disc", "").isEmpty();
        play.setVisibility(ready ? View.VISIBLE : View.GONE);
        choose.setBackgroundTintList(ColorStateList.valueOf(ready ? 0xff283550 : AMBER));
        choose.setTextColor(ready ? TEXT : INK);
        choose.setText(ready ? "Choose another CHD" : "Choose CHD and play");
        message.setText(ready ? "Saved selection · checked again at launch" : "");
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        state.putLong("previousLog", previousLog);
        super.onSaveInstanceState(state);
    }

    private void start(boolean checkOnly) {
        String value = prefs.getString("disc", "");
        if (value.isEmpty()) pick(checkOnly); else launch(Uri.parse(value), false, checkOnly);
    }

    private void pick(boolean checkOnly) {
        if (opening) return;
        Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
            .addFlags(READ | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
            .putExtra(Intent.EXTRA_LOCAL_ONLY, true);
        try {
            startActivityForResult(picker, checkOnly ? PICK_CHECK : PICK);
        } catch (android.content.ActivityNotFoundException missing) {
            message.setText("Enable the system file picker to choose your CHD.");
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent intent) {
        super.onActivityResult(request, result, intent);
        if (request == CHECK) {
            message.setText(StartupReport.read(getFilesDir(), previousLog));
            previousLog = -1;
            message.post(() -> message.requestRectangleOnScreen(
                new android.graphics.Rect(0, 0, message.getWidth(), message.getHeight())));
            return;
        }
        if (request == PLAY) {
            if (result == RESULT_FIRST_USER)
                message.setText("Could not start the player. Check the CHD and try again with enhancements off.");
            return;
        }
        if ((request != PICK && request != PICK_CHECK) || result != RESULT_OK || intent == null || intent.getData() == null) return;
        Uri uri = intent.getData();
        if (!"content".equals(uri.getScheme())) {
            message.setText("Select a CHD from a local document provider.");
            return;
        }
        launch(uri, true, request == PICK_CHECK);
    }

    static void check(ParcelFileDescriptor file) throws IOException, ErrnoException {
        if (file == null) throw new IOException("No file");
        FileDescriptor fd = file.getFileDescriptor();
        byte[] magic = new byte[8];
        if (Os.lseek(fd, 0, OsConstants.SEEK_END) < 124 || Os.lseek(fd, 0, OsConstants.SEEK_SET) != 0
                || Os.pread(fd, magic, 0, magic.length, 0) != magic.length
                || !Arrays.equals(magic, new byte[]{'M','C','o','m','p','r','H','D'}))
            throw new IOException("Not a seekable CHD");
    }

    private void remember(Uri uri) {
        try {
            getContentResolver().takePersistableUriPermission(uri, READ);
        } catch (SecurityException temporary) {
            return; // This provider permits one session only.
        }
        String old = prefs.getString("disc", "");
        prefs.edit().putString("disc", uri.toString()).apply();
        if (!old.isEmpty() && !old.equals(uri.toString())) {
            try {
                getContentResolver().releasePersistableUriPermission(Uri.parse(old), READ);
            } catch (SecurityException alreadyRevoked) {
                // The previous provider already revoked its grant.
            }
        }
    }

    private void busy(boolean active) {
        opening = active;
        play.setEnabled(!active);
        choose.setEnabled(!active);
        startup.setEnabled(!active);
    }

    private void launch(Uri uri, boolean selected, boolean checkOnly) {
        if (opening) return;
        busy(true);
        message.setText("Checking the selected file…");
        // Providers can block. Check off the UI thread and pass only the URI
        // grant in ClipData. The SDL thread opens its own descriptor.
        new Thread(() -> {
            try {
                try (ParcelFileDescriptor file = getContentResolver().openFileDescriptor(uri, "r")) {
                    check(file);
                }
                runOnUiThread(() -> {
                    try {
                        busy(false);
                        if (isFinishing() || isDestroyed()) return;
                        if (selected) remember(uri);
                        showSelection();
                        Intent intent = new Intent(this, Player.class);
                        intent.setClipData(ClipData.newRawUri("CHD", uri));
                        intent.addFlags(READ);
                        for (String key : new String[]{"touch", "double", "sound", "picture", "movies"})
                            intent.putExtra(key, prefs.getBoolean(key, "touch".equals(key)));
                        intent.putExtra("startup", checkOnly);
                        if (checkOnly) previousLog = StartupReport.log(getFilesDir()).lastModified();
                        startActivityForResult(intent, checkOnly ? CHECK : PLAY);
                    } catch (RuntimeException e) {
                        message.setText("Could not open the player. Choose your CHD again.");
                    }
                });
            } catch (Exception ex) {
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed()) return;
                    busy(false);
                    message.setText("Cannot read this file. Choose a local, seekable .chd image of the US V1.001 game.");
                });
            }
        }, "open-disc").start();
    }
}
