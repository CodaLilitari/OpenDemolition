// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;

/** No Android dependencies, so the exact native argument list can be tested on a host JDK. */
final class PlayerOptions {
    private PlayerOptions() {}

    static String[] arguments(int fd, File home, boolean twice, boolean picture,
                              boolean sound, boolean movies, boolean startup) {
        if (fd < 3 || !home.isAbsolute()) throw new IllegalArgumentException("Invalid player input");
        ArrayList<String> args = new ArrayList<>();
        Collections.addAll(args, "--chd-fd", Integer.toString(fd), "--classic", "--fullscreen");
        if (startup) Collections.addAll(args, "--frames", Integer.toString(StartupReport.FRAMES));
        else Collections.addAll(args, "--memory", new File(home, "saves").getPath(),
            "--states", new File(home, "states").getPath());
        Collections.addAll(args, "--scale", twice ? "2" : "1");
        if (picture) args.add("--hd-picture");
        if (sound) Collections.addAll(args, "--hd-audio", "--ramp", "2");
        if (movies) args.add("--hd-cinematics");
        return args.toArray(new String[0]);
    }
}
