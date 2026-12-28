// SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
package io.github.codalilitari.opendemolition;

import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Run without the Android framework. No assets, SDL, device or network required. */
public final class PadTest {
    private static void check(boolean ok, String what) {
        if (!ok) throw new AssertionError(what);
    }

    public static void main(String[] ignored) {
        PadModel p = new PadModel();
        check(p.hit(0, 0) == 0, "no touches before layout");
        for (int[] size : new int[][]{{800, 480}, {1920, 1080}, {2700, 1080}, {1280, 960}, {650, 1152}}) {
            p.layout(51, 19, size[0] - 44, size[1] - 24);
            for (int i = 0; i < PadModel.COUNT; i++) {
                float x = p.x[i], y = p.y[i], r = p.radius(i);
                check(p.hit(x, y) == 1 << i, "wrong button at " + i);
                check(x - r >= 51 && x + r <= size[0] - 44, "horizontal inset");
                check(y - r >= 19 && y + r <= size[1] - 24, "vertical inset");
            }
            float x = p.x[PadModel.UP], y = p.y[PadModel.RIGHT];
            check(p.hit(x, y) == 0, "d-pad dead zone");
            check(p.hit(x - p.unit, y + p.unit) == 6, "down-left");
            check(p.hit(x + p.unit, y - p.unit) == 9, "up-right");
            check(p.hit(-10, -10) == 0, "outside");
        }
        ArrayList<String> events = new ArrayList<>();
        PadModel.KeySink sink = (id, down) -> events.add((down ? "+" : "-") + id);
        int a = 1 << PadModel.A, right = 1 << PadModel.RIGHT, fire = 1 << PadModel.R;
        check(p.update(right | a | fire, sink), "three touches");
        check(!p.update(fire | a | right | a, sink), "same held keys");
        check(p.update(a | right, sink), "one finger up");
        check(p.update(a | 1 << PadModel.LEFT, sink), "steer other way");
        check(p.update(0, sink) && !p.update(0, sink), "cancel once");
        check(events.equals(Arrays.asList("+3", "+4", "+9", "-9", "+2", "-3", "-2", "-4")), "key transitions");
        File home = new File("A private directory").getAbsoluteFile();
        for (int i = 0; i < 16; i++) {
            boolean twice = (i & 1) != 0, pic = (i & 2) != 0, sound = (i & 4) != 0, movies = (i & 8) != 0;
            List<String> args = Arrays.asList(PlayerOptions.arguments(7, home, twice, pic, sound, movies, false));
            List<String> test = Arrays.asList(PlayerOptions.arguments(7, home, twice, pic, sound, movies, true));
            check(!test.contains("--memory") && !test.contains("--states") && !args.contains("--frames"),
                  "the timed check must not use saves");
            check(test.get(test.indexOf("--frames") + 1).equals("444"), "startup frame limit");
            check(test.subList(6, test.size()).equals(args.subList(8, args.size())), "startup settings");
            check(args.subList(0, 10).equals(Arrays.asList("--chd-fd", "7", "--classic", "--fullscreen",
                "--memory", new File(home, "saves").getPath(), "--states", new File(home, "states").getPath(),
                "--scale", twice ? "2" : "1")), "base arguments");
            check(args.contains("--hd-picture") == pic && args.contains("--hd-cinematics") == movies, "video");
            check(args.contains("--hd-audio") == sound && args.contains("--ramp") == sound, "audio");
            if (sound) check("2".equals(args.get(args.indexOf("--ramp") + 1)), "ramp duration");
        }
        String log = "katana-recomp: 1ST_READ.BIN checked: the one this build was made from\n"
            + "katana-recomp: OpenGL ES 3.0\n"
            + "katana-recomp: 444 frames, 413 render requests (413 drawn, 0 without a scene), "
            + "5762 triangles, 2468 batches, 201 texture decodes, 0 dropped, 0 unsupported\n";
        check(StartupReport.summary(log).contains("No audio output"), "audio disabled");
        check(StartupReport.summary(log.replace("444", "144")).equals(StartupReport.INCOMPLETE), "short run");
        log += "katana-recomp: sound: openslES, 48000 Hz in pieces of 21 ms, 61 ms kept queued\n"
            + "katana-recomp: sound: started 3 times, dropped late sound 2 times, other counters\n";
        String summary = StartupReport.summary(log);
        check(summary.contains("413 of 413") && summary.contains("48000 Hz")
            && summary.contains("starts 3") && summary.contains("drops 2"), "startup counters");
        check(StartupReport.read(home, -1).equals(StartupReport.INCOMPLETE), "no old report");
        System.out.println("Pad and player options passed for five layouts and all sixteen configurations.");
    }
}
