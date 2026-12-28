// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Summarise only this run and only its counters. Never display the raw log or file paths. */
final class StartupReport {
    static final int FRAMES = 444;
    static final String INCOMPLETE = "Startup check incomplete. Try again with enhancements off.";
    private static final Pattern DRAW = Pattern.compile(
        "(?m)^katana-recomp: " + FRAMES + " frames, (\\d+) render requests \\((\\d+) drawn,"
        + "[^\\n]*?, (\\d+) dropped, (\\d+) unsupported");
    private static final Pattern AUDIO = Pattern.compile(
        "(?m)^katana-recomp: sound: [^,\\n]+, (\\d+) Hz in pieces");
    private static final Pattern QUEUE = Pattern.compile(
        "(?m)^katana-recomp: sound: started (\\d+) times, dropped late sound (\\d+) times");

    private StartupReport() {}

    static File log(File home) { return new File(home, "last-run.log"); }

    static String read(File home, long previous) {
        File file = log(home);
        if (previous < 0 || !file.isFile() || file.lastModified() == previous
                || file.length() > 65536) return INCOMPLETE;
        try {
            return summary(new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8));
        } catch (IOException unavailable) {
            return INCOMPLETE;
        }
    }

    static String summary(String log) {
        Matcher draw = DRAW.matcher(log);
        if (!log.contains("1ST_READ.BIN checked: the one this build was made from")
                || !log.contains("OpenGL ES ") || !draw.find() || draw.group(1).equals("0"))
            return INCOMPLETE;
        String result = "Game version verified · " + FRAMES + " frames\n"
            + draw.group(2) + " of " + draw.group(1) + " scenes drawn · " + draw.group(3) + " dropped · "
            + draw.group(4) + " unsupported\n";
        Matcher audio = AUDIO.matcher(log), queue = QUEUE.matcher(log);
        if (!audio.find()) return result + "No audio output reported.";
        result += "Audio opened at " + audio.group(1) + " Hz";
        if (queue.find()) result += "\nAudio starts " + queue.group(1) + " · Late drops " + queue.group(2);
        return result;
    }
}
