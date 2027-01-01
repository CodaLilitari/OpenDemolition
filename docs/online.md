# Online play

[Host and join in the game](../README.md#play-online) · [Español](README.es.md) · [Português do Brasil](README.pt-BR.md) · [Français](README.fr.md)

**Use the same version and choose the same player on every computer.** The game, the program and the port's revision are compared before a match starts. Different operating systems are fine. Earlier test results below describe the versions named in those tests.

Two to four players share a match, each on their own computer. Everybody has [the whole screen for their own view](#your-own-view). Up to v0.6.0 all of them saw the same split screen. Each computer runs the game from its own US V1.001 image and sends controller input to the others. OpenDemolition supports direct connections from v0.3.0 on. There is no public room browser.

![The Windows host's split screen on Tatooine, with Boba Fett on the right](screenshots/online-windows.jpg)

*The split screen up to v0.6.0. The guest drew the same frame as the host in this [Windows test](screenshots/README.md).*

## In-game Online menu

Select **Online** below **Multi Player Games**. One player hosts, and gives the others the address that they join at. [A page](#until-everybody-is-there) has it, for friends on the same network and for those [over the internet](#connecting-over-the-internet).

**Missing Online?** [Update](play.md#updates) both players. For a manual install, open the new **Setup.pyw**, pick a new, empty **Player folder** and run **Set up & play**. Selecting your old folder reuses the existing game. Keep your old player and [VMU saves](play.md#reopen-setup).

| Main Menu → Online | Choose a role |
| --- | --- |
| ![Online selected in the game](screenshots/online-main.png) | ![Host Game, Join Game and Back](screenshots/online-menu.png) |
| **Player 1 starts the host** | **Player 2 enters the host address** |
| ![Two players, port 7845, an input delay of two, rollback on and Host Game selected](screenshots/online-host.png) | ![Join Game with Host IP, Port and Rollback](screenshots/online-join.png) |
| **Player 1 waits, and has the address** | **The router lets friends elsewhere in** |
| ![Waiting for player 2, with 192.168.1.23 and port 7845 for friends on the same network and a button to ask the router](screenshots/online-waiting.png) | ![The router lets them in while you play. The address is hidden, with buttons to copy and to show it](screenshots/online-open.png) |

1. **Player 1** picks **Host Game**. Use the defaults for a first match. Select **Host Game** again. The game restarts and shows [the address for the others](#until-everybody-is-there) until they have come.
2. **Player 1** shares the address privately. On the same network, use the upper address. For a friend elsewhere, you can choose **Ask the router** if you have permission to manage the network. If the request succeeds, choose **Copy the address** and send it to your friend.
3. **Player 2** picks **Join Game** and pastes the address with Ctrl+V. Or type it, in **Host IP**, and the number behind the colon in **Port**. The screenshot uses `192.168.1.23` as an example. Choose **Join Game**.
4. On the fresh start, Player 1 chooses **Yes** to continue without saving, then **2 PLAYER GAMES → Battle Versus**. Choose the arena and drivers. When prompted, press **A** or `J` to start.

Use the mouse, or arrows to move and Enter to confirm. Highlight a number to type a replacement. Backspace removes a digit. Delete clears the field. On a controller, press A to edit a field, use Left/Right to choose a digit and Up/Down to adjust it. A accepts and B cancels. Esc backs out of a menu, and out of the page where you wait.

![A local two-player session started from the Online menu on two Linux players](screenshots/online-match.png)

The [game-specific menu hooks](../native/swd_online.c) use the disc's own label renderer. They leave the original menu in place during a match, in classic mode and in the isolated offline agent driver. The menu starts a direct UDP session. The [command line](#playing) also supports advanced options.

**Three and four players.** In **Host Game**, use Left and Right to set **PLAYERS** to 3 or 4. Guests get player numbers in the order they join. The match starts once everyone is connected. Player 1 then chooses **MULTI PLAYER GAMES**. The host relays controller input to the other players, so only the host needs an open port.

| Host setup for two to four players | Four players on Hoth |
| --- | --- |
| ![Host Game with a row for the number of players](screenshots/online-players.png) | ![Four views of a battle on Hoth](screenshots/four-players.jpg) |

**Different versions.** If you see a message about another build, compare your versions, which the start window shows, and [update](play.md#updates). Since v0.6.0 there are [two games](play.md#the-recompiled-game) in the start window, the native port and the recompiled one, and everybody has to play the same one. If you built the player yourself, check which player folder Setup is launching. The [native player](native.md#saves-and-online-play) has its own network identity.

**Rollback.** Both pages start with **Rollback** on and two frames of input delay. [Rollback](#rollback) predicts remote inputs and corrects them once they arrive. Each player can turn it off. If the picture hesitates, the host can try three or four frames of input delay.

### Until everybody is there

*Since v0.8.0.* Before, the window stayed dark until the last player had joined, and Esc ended the game.

- **Whoever hosts** sees who is missing and the address for friends on the same network. **Ask the router** can [request a port](#connecting-over-the-internet) for friends elsewhere.
- **Whoever joins** sees whether the host has answered. If nobody has for eight seconds, the page says what may be wrong. It goes on asking all the same, so you may be there before the host.
- **Show it** reveals a hidden address. **Copy the address** leaves it hidden, even if copying fails. If the router returns only an external port, share that number with your public address. A friend may need a different port from the one you see on your own network.
- **Esc or Back to the game** leads back into the game, where the Online menu still has what you entered. Closing the window ends the game.
- Keys, the mouse and a gamepad all work there.

## Your own view

*Since v0.7.0.* Whoever plays online has a screen of their own, so it shows [their own view](../port/own_view.h), as in a match for one. The camera is as near as there, you hear what is around your own vehicle, and the picture flashes when something bursts beside you.

![One match on four computers: what each of the four players sees](screenshots/online-own-views.jpg)

**F8** shows the split screen with the views of all, and F8 again goes back. It only changes your own window, like [the picture's shape](play.md#widescreen).

- **When you are out** and others go on, you see your wreck for nine seconds and then the views of all.
- **Players who share a computer** keep the split screen, and so does the [recompiled game](play.md#the-recompiled-game), online too.
- **It is still one game.** On every computer it goes on drawing the split screen and never finds out what your window shows instead. Your view is drawn beside that and [undone](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/state.md#aside), so it can neither put the players out of step nor tell the others where you look. **Split** on the page for a pause only changes what F8 shows.

## Playing

The following terminal commands are an alternative to the in-game menus. Skip them if you chose **Host Game** or **Join Game** above.

1. Both players complete [graphical setup](play.md#one-time-setup) with the same release and game settings. Close the game. Find **Player folder** in [Setup.pyw](play.md#reopen-setup) and open a terminal in that folder.
2. The host shares their IPv4 address privately. On a shared home network, look in the active connection's settings or use `ipconfig` on Windows. For different networks, [check the route to the host](#connecting-over-the-internet).
3. The host runs the first command for their system. The guest replaces `192.168.1.23` in the last column with the host's address, keeps `:7845` and runs that command. Each player runs only their own command.

| System | Host | Join |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

**Start a battle.** Player 1 selects **Yes** to continue without saving (Left, then `J`, Space or gamepad A). Choose **2 PLAYER GAMES → Battle Versus**, an arena and a driver. Player 2 picks the second driver. Where the screen is split, Player 1 is on the left and Player 2 on the right.

## Connecting over the internet

Only the host needs this, and nobody does on a network of their own. A router lets nobody in whom nobody has asked for, so somebody has to tell it that friends may come in on UDP port `7845`.

Choose **Ask the router** on the [waiting page](#until-everybody-is-there) if you have permission to open a port on this network. The game requests a single UDP port for an hour and renews it halfway through the time actually granted. It asks for the port to be closed when you leave the session. Some routers accept only an untimed mapping. If the program stops unexpectedly, check the router for a mapping that needs to be removed. From a terminal, adding `--open-port` to `--host 7845` makes the same request. [Katana describes the details](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/online.md#the-router).

It does not work with every router and every provider. This is what the page can say, and what helps then:

| The page says | What to do |
| --- | --- |
| The router refuses, has UPnP turned off, or does not answer | You can play on the same network or ask a friend to host. If you manage the router, you can also forward just the chosen UDP port to the local address shown on the page for the duration of the game. |
| There is another router behind it | Most likely your provider shares one address among many customers, or you have two routers in a row. A friend can host instead. |
| It lets them in, but nobody gets in | If Windows asks whether the game may use the network, say yes. If you have said no before, look for OpenDemolition under *Allow an app through Windows Firewall*. |
| The port is another number than 7845 | Somebody else in the house has that one. Friends have to use the number that the page shows. It is in the address that you copy. |

The game speaks with your router and your friends only. There is no server of ours in between, so nothing can tell you beforehand whether a friend will get in. If none of this helps, it takes [a relay](#not-yet), which nobody runs yet.

## Connection help

- **Command or file missing?** Look for `OpenDemolition.exe` on Windows or `OpenDemolition` on Linux alongside `disc.txt` and `controls.txt`. The folder containing `Setup.pyw` holds the installer. A fresh setup normally puts the player in `%LOCALAPPDATA%\OpenDemolition\player` or `~/.local/share/OpenDemolition/player`. Check **Player folder** again after an update.
- **Waiting for the other player?** Check the address and port. `127.0.0.1` always points back to your own machine. Some guest Wi-Fi networks prevent devices from talking to each other. Over the internet the host's router [has to let you in](#connecting-over-the-internet).
- **"Cannot use UDP port 7845"?** Another program has that port, maybe the same game a second time. Close it, or choose another number under **Port**.
- **Missing 2 PLAYER GAMES?** Start the session on both PCs using Online or the network commands. Online play connects the second controller automatically. The [two-player edits in controls.txt](controls.md#two-players) are for two people sharing a PC.
- **The picture hesitates, or the sound breaks off?** The host can raise **Input Delay** to 3, then to 4. It helps most when the other player is far away or a PC is on the slow side. [Is your PC quick enough?](#what-has-been-tested) is a check for one PC.
- **Out of step?** Confirm that the releases, disc revisions and game options match, then restart both players. Leave saved states and VMU files in place. The game starts a fresh session online.

## What has been tested

**Windows check for v0.8.0 (1 January 2027).** Two Windows test clients using SDL 3.4.22 and Mesa on one computer matched in all nine host and guest state comparisons, including steering and rollback. [The waiting-room test](https://github.com/CodaLilitari/katana-recomp/blob/bf0880cdf5f41774cbfa73952ac7db2193b27655/tools/test_play.py) checked the host and guest, copying and pasting a simulated address, returning to the menu and releasing the port. It used a loopback router simulator and a test clipboard. The desktop build did not contact a real router in these checks. This was Katana's synthetic test scene. See the separate game test below.

**The page where one waits, and the router (31 December 2026).** Two players went from the game's title to a common match with real keys, on a virtual display: the host chose **Ask the router** and **Copy the address**, the guest pasted it with Ctrl+V and joined, and both had the same game at every frame. With the Windows program under Wine as the host it was the same. The router was one that a test plays: [Katana's page](https://github.com/CodaLilitari/katana-recomp/blob/native/docs/online.md#checks) has the tests with routers that work, refuse, are silent or mean harm. The same day a real one, a home router, was asked from Windows 11 by a small program around the same code. It opened the port, renewed it and closed it again, in each of the three languages that the game has for this. Nobody has used the page by hand yet.

Two Linux players used the in-game Host Game and Join Game options on an isolated loopback network. Both restarted, agreed on four frames of input delay and reached the same [split-screen battle](screenshots/online-match.png). All 5,287 common state records matched. The [menu tests](../tests/test_online_menu.py) also cover controller editing, invalid addresses, back navigation and offline-only sessions.

Two Windows players built with v0.2.0 ran 4,760 frames over local UDP with four frames of input delay. All 4,759 recorded state fingerprints matched. Both players drew the same split-screen battle at render request 3,800 and wrote no VMU saves. These checks used one computer. A match between separate PCs remains unverified.

On 21 December v0.3.1 (GCC 13.3) and the released v0.3.0 (Clang 18) played each other on one Linux computer, each hosting once. Both matches were set up in the Online menu, with the host's address entered digit by digit, and then followed the [two-player route](#what-has-been-checked) below. The two players had the same fingerprint at all 4,899 frames. With `--rollback 8` on both and every packet held back 60 to 80 ms, the host rolled back 2 times and the guest 18, and every frame ended as in lockstep. The same keys pressed in both versions gave the same 29 pictures of the menu's pages, byte for byte. The Online menu of v0.3.x does not offer rollback; the [command line](#rollback) does.

**Rollback from the menu** was checked the same day, for v0.4.0, on the same computer with GCC 13.3. Every match was set up in the Online menu and followed the same route. A small program between the two players held every packet back and lost some:

| Host, guest | The line, each way | Packets lost | Rollbacks (host, guest) | Most frames played again at once |
| --- | --- | --- | --- | ---: |
| v0.4.0, v0.4.0 | about 1 frame | 0.5% | 10, 13 | 9 |
| v0.4.0, v0.4.0 | 3 to 4 frames | 2% | 4, 14 | 9 |
| v0.4.0, v0.4.0 | 7 to 10 frames | 5%, and all of them for 300 ms every 4 seconds | 12, 24 | 9 |
| v0.4.0, v0.3.1 | 3 to 4 frames | 2% | 12, waits instead | 8 |
| v0.3.1, v0.4.0 | 3 to 4 frames | 2% | waits instead, 23 | 9 |
| v0.4.0 with rollback turned off, both | 3 to 4 frames | 2% | none | |

In all six the two players had the same fingerprint at every frame, the same as lockstep with that delay, and drew the same two frames of the battle byte for byte. A frame took about 25 ms here, with two games and their graphics on two processor cores. At 60 frames a second the three lines are about 20, 60 and 140 ms each way. In a seventh match, timed without writing fingerprints, a frame played again took 3 to 5 ms and the longest stall to catch up was 50 ms. `last-run.log` says how long yours took. Nobody has played this between two PCs yet.

**With the [newest controller reading](controls.md#the-game-acts-on-old-readings)** in the build, four of these were played again. Two v0.4.0 players agreed on it as they connected, over the ordinary and the bad line, and every frame was the same as in lockstep with that reading. Against v0.3.1, hosting and joining, the two agreed not to use it, and every frame was the same as in the game without it. `last-run.log` shows what was agreed: `features local=01 shared=01` or `shared=00`.

**The finished v0.4.0**, on 22 December: the player that v0.3.1's updater built from the release's ZIP hosted v0.3.0, joined v0.3.1 and played itself over the bad line, each match set up in the menu. Every frame was the same as in lockstep again, and so were the two frames of the battle.

**On Windows, at full speed.** On 21 December a trial ZIP of v0.4.0 ran on Andrei's PC (i9-12900K, NVIDIA RTX 5070 Ti). Setup built the player there with LLVM's Clang in 43 seconds. Scripts then played matches between two windows on that PC, with every packet held back on its way:

- The Online menu's 29 pictures were Linux's, every pixel within 2/255 on 27 of them and within 4/255 on two.
- A match set up in the menu, 60 to 70 ms each way: both players had Linux's fingerprint at all 4,899 frames, and both windows drew the same two frames of the battle, byte for byte. v0.4.0 hosting v0.3.1 did the same at 40 to 50 ms.
- Where the players only pressed buttons, 4 to 16 of 4,899 frames came more than 4 ms late, at up to 100 to 130 ms each way.

**Steering is harder than pressing buttons.** A stick that moves on every frame makes nearly every guess wrong. With both players steering like that for the whole 20 seconds of a battle the game stuttered, even on that PC. Two changes to the toolkit came of it: [frames that cost less to play again](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/speed.md) and [steadier timing](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/speed.md#a-smooth-line). On 22 December a trial with both played that match there again, from power-on into the battle and in both windows at once. Of 4,899 pictures, the host's and the guest's:

| The line, each way | Input delay | More than 4 ms late | By more than half a frame |
| --- | ---: | ---: | ---: |
| 30 to 35 ms | 2 | 14, 14 | 7, 7 |
| 60 to 70 ms | 2 | 67, 38 | 29, 19 |
| 100 to 130 ms | 2 | 327, 294 | 89, 97 |
| 100 to 130 ms | 3 | 60, 77 | 12, 15 |
| 60 to 70 ms, each frame made 2 ms slower | 2 | 295, 291 | 100, 75 |

With the timing before, the 100 to 130 ms match had 479 and 465 late pictures, 412 and 389 of them by more than half a frame. So over a long line or on a slower PC, **an input delay of 3 is worth having**. Two games on one computer also cost each other time, which two PCs do not.

The same match, as fast as it goes, gave both players the same fingerprint at all 4,900 frames. Linux had the PC's at 4,526 of 4,899. The other 373 are one stretch in a menu, where a key came up two frames early on the PC, most likely because the window lost the focus. With the key let go as early on Linux, those are the same too.

**Is your PC quick enough?** Open a terminal in the [player folder](#playing), start `.\OpenDemolition.exe --rollback-check 5` (`./OpenDemolition` on Linux) and drive alone for a minute. It plays the last five frames again after every one, and `last-run.log` says how many frames came late. On that PC it was 5 of 599. With eight frames it was 85.

**Three and four players** were tried for the first time on 23 December, before v0.5.0, with windows on one Linux computer (GCC 13.3, two processor cores), with controller scripts that steer and fire all the time. Each packet was held back for a different time:

| Players | How it was set up | The line, each way | Frames | Frames played again by each | Result |
| ---: | --- | --- | ---: | --- | --- |
| 4 | commands, rollback of 8, delay of 2 | 60 to 80 ms | 5,700 | 109 to 154 | The same fingerprint for all four at every frame, and the same as in lockstep |
| 4 | commands, lockstep, delay of 2 | none | 5,699 | none | The same for all four |
| 3 | commands, rollback of 8, delay of 2 | 60 to 80 ms | 5,700 | 86 to 187 | The same for all three |
| 3 | the Online menu, PLAYERS on 3 | 40 to 55 ms | 4,900 | 0 to 80 | The same for all three |

Everybody drew the same pictures. The players joined some seconds apart. Four games with four views each are a lot for one computer, so this says nothing about how smooth such a match is.

Earlier Linux and Windows tests also compared game state with simulated latency. See [rollback](#rollback) and [the Katana network protocol](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/online.md) for details.

## Advanced settings

### Manual builds with extracted tracks

The historical test build below used two optional native hooks. Both players need the same hooks and settings. Player one hosts with

```sh
SWD_INSTANT_FILES=1 PATH_TO/kr_play ../dc-work/boot/1ST_READ.BIN --disc ../dc-work/tracks \
    --cdda ../dc-work/cdda --bindings play/controls.txt --host 7845 --input-delay 4
```

Player two runs the same with `--join HOST_ADDRESS:7845` in place of `--host 7845 --input-delay 4`.

### Connection and game settings

- The host chooses the input delay. At 60 frames per second, four frames are about 67 ms. The guest receives the setting automatically.
- Match the game options, including `SWD_INSTANT_FILES` on custom builds. The [newest controller reading](controls.md#the-game-acts-on-old-readings) needs no matching: the players agree on it as they connect. The same goes for [60 pictures a second and shorter loading](play.md#faster-than-the-console). The network code compares the two game states every 30 frames.
- **Saves are offline only.** The player ignores the launcher's saved `--memory` option during online play. Leave `options.txt` in place. Explicit `--memory` and `--load-state` flags are rejected online. F9 is disabled. F5 still saves a state.
- **Each player's own:** the window and its scale, full screen, the controls and their bindings, texture packs, the music files, sound on or off. None of these reaches the game. The frames the game reads back are drawn again on the CPU from the game's own video memory, the same at any scale and with any pack ([Katana's renderer notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#the-gpu-renderer)), and the game sees only the disc drive's state, not the music. Checked on Linux with the drive into the Desert, 4,699 frames: the same fingerprints with and without the music files, and the same game fingerprint at every frame in real time with sound playing (SDL's dummy device, music included) as faster than real time with none. Only the host's fingerprint differs there, which holds what the mixer has played and is never compared online.

The Windows binaries and batch scripts named in the earlier reports below were local development builds. The current launcher builds `OpenDemolition.exe` on Windows or `OpenDemolition` on Linux.

## What has been checked

All on 15 December 2026, with every native table (files, seed, pad and saves), `SWD_INSTANT_FILES=1`, `SWD_FRESH_INPUT=1`, `--scale 1 --unthrottled --mute`, and a fingerprint of the machine at every frame (`KR_STATE_HASHES`). Each run is two play builds on one machine, the host and the guest, playing each other over UDP on 127.0.0.1 with 3 frames of delay. Their controllers are played back from timetables (`KR_PLAY_INPUT`, [Katana's input page](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/input.md#staging-input-yourself)): key presses through SDL's event queue and a gamepad through SDL's virtual joystick, the same way in as a person's.

| Run | Where | Frames | The two games | Against Linux |
| --- | --- | ---: | --- | --- |
| The drive: the host drives into the Desert ([state.md](state.md#the-play-build)), the guest presses nothing | Linux (Katana [10cc555](https://github.com/CodaLilitari/katana-recomp/commit/10cc555)) | 4,700 | the same at all 4,699 safe points | |
| Two players: the route below | Linux (the same build) | 4,900 | the same at all 4,899; frames 3,700, 3,872 and 4,000 the same byte for byte | |
| Two players, `check-online.bat` | Windows, the fourteenth build | 4,900 | the same at all 4,899; the three frames the same | the same to safe point 3,963, then different: the scripted stick, below |
| Two players, `check-online2.bat` | Windows, the fifteenth build (Katana [d92069d](https://github.com/CodaLilitari/katana-recomp/commit/d92069d)) | 4,900 | the same at all 4,899; the three frames the same | the same at all 4,899, to the last cycle |

**The two-player route** is the one the README's [two-player picture](screenshots/README.md) comes from (`TWO_PLAYERS` in [`tools/screenshots.py`](../tools/screenshots.py)), split between the two machines. The host plays player one with keys: Start through the logos and the title, Yes to going on without a memory unit, 2 PLAYER GAMES, Battle Versus, the objective, Tatooine and a contestant, and A to start the battle. The guest plays player two: J for a contestant at frame 2,700, then in the battle Up held from 3,700 and a pretend gamepad plugged in at 3,900, its stick right and back, left and back, and the right trigger twice, while player one waits.

**The end of the two-player runs** on both systems: cycle 16,329,724,691, fingerprints `0db2fe7b2ad5ed12` (the game) and `b2e83a96d71aca89` (the host's devices), 4,254 render requests and 12,935,498 triangles on each machine, and 2 frames the game read back, drawn again on the CPU. The frames drawn on Windows (NVIDIA RTX 5070 Ti, driver 621.47) and on Linux (Mesa's llvmpipe 25.2 under Xvfb) differ only by the GPU: at every pixel within 8/255, with 64% to 70% of them identical. The Windows run took about 40 seconds for both games together.

**The scripted stick on Windows.** In the fourteenth build's run the guest's pretend stick went right at frame 3,900 and never came back at 3,960, so the two-player battle went on differently than on Linux from safe point 3,964. The two games were still the same as each other: what travels is each machine's readings, so whatever player two's PC read, both games got. The cause was SDL: while a window does not have the keyboard, SDL drops a gamepad's moves away from where it first saw each stick, and the timetable plugged the pad in and pushed it in the same frame, so SDL took the push for the middle. The window was behind another, as a window started by a script can be. A small SDL program with a hidden window showed the same on Linux. Katana d92069d lets scripted input through wherever the window is; a person's gamepad still steers nothing while the window is in the background, except back to the middle. The fifteenth build's `check-pad2.bat` logged the stick back at frame 3,960, as on Linux.

## Rollback

Add `--rollback FRAMES` on each PC (8 to 10 is plenty), and the host can lower the delay to 2 or 3:

```sh
... --host 7845 --input-delay 2 --rollback 8           # player one
... --join HOST_ADDRESS:7845 --rollback 8             # player two
```

A frame is played at once. A reading of the other player that is not in yet is guessed (they go on doing what they last did), and the PC takes a [rewind checkpoint](state.md#rewinding) every frame. When the reading comes and differs from the guess, the PC goes back to the frame before and plays the frames since again at once, unseen, with the right readings; then the game goes on, on the right course. A PC never gets more than FRAMES frames past what it has from the other; past that it waits, as in lockstep. The readings and the frames they apply to are the same as lockstep's with the same delay, so the game that ends up played is the same, frame for frame.

**Checked on 15 December 2026**, on Linux, with the same build, options and route as above (Katana [6d02665](https://github.com/CodaLilitari/katana-recomp/commit/6d02665)), the host and the guest both with `--rollback`, and every packet held back on the way:

| The line, each way | Window | Rollbacks (host, guest) | Frames played again (host, guest) | At most at once | Against lockstep |
| --- | ---: | --- | --- | ---: | --- |
| 60 ms and up to 20 more, through a relay | 8 | 3, 4 | 15, 13 | 9 | the same at all 4,899 frames, and the three frames byte for byte |
| 100 ms and up to 30 more, through a relay | 10 | 2, 10 | 13, 50 | 9 | the same at all 4,899 frames, and the three frames byte for byte |
| 100 ms and up to 30 more, `KR_NET_LAG=100:30` | 10 | 7, 12 | 39, 56 | 11 | the same at all 4,899 frames, and the three frames byte for byte |

The guesses go wrong only where the other player changes what they press: the route has player two press a key, then the stick right, back, left and back, and the trigger twice, and player one press its way through the menus. The host waited 619 to 1,911 frames in all because, with no clock to hold them, the two windows ran at different speeds and the faster one kept reaching the window.

**On Windows**, Andrei's PC (NVIDIA RTX 5070 Ti, MinGW builds), `check-rollback.bat` and `check-rollback2.bat` ran the same route with `KR_NET_LAG=100:30` on both games and a window of 10:

| Build | Rollbacks (host, guest) | Frames played again (host, guest) | At most at once | A checkpoint, on average | Against lockstep |
| --- | --- | --- | ---: | ---: | --- |
| sixteenth (Katana 6d02665) | 9, 19 | 31, 144 | 11 | 3.90 and 3.83 ms | Linux lockstep's fingerprints at all 4,899 frames; the three frames byte for byte those of Windows lockstep (the fifteenth build) |
| seventeenth (Katana 28be268) | 10, 20 | 103, 180 | 11 | 0.15 ms both | the same |

**Keeping time.** The host starts about half the line before the guest, so it guesses the guest's readings a whole line ahead and does every rollback, while the guest never guesses. Katana [25e6ae2](https://github.com/CodaLilitari/katana-recomp/commit/25e6ae2) has each PC measure the line and work out how far ahead it is; more than a frame ahead, its frames last 3 ms longer until the other has caught up. `check-time.bat` on Andrei's PC played the route twice at the real 60 frames a second (not unthrottled), over `KR_NET_LAG=60:10` on both games and a window of 10, with the seventeenth build and then the eighteenth:

| Build | Rollbacks (host, guest) | Frames played again (host, guest) | At most at once | Kept time | Against lockstep |
| --- | --- | --- | ---: | --- | --- |
| seventeenth, no time keeping | 12, 0 | 42, 0 | 7 | no | the same at all 4,899 frames, on both |
| eighteenth (Katana 25e6ae2) | 12, 24 | 20, 43 | 3 | the host held 37 frames back 3 ms, then stayed within a frame | the same at all 4,899 frames, on both |

Both PCs now guess a little rather than one a lot, so a guess that was wrong costs at most 3 frames played again instead of 7: a smaller jump of the other car when it happens. The line each measured, there and back, was 141 to 158 ms.

**What a checkpoint costs.** The sixteenth build's 3.9 ms a frame was most of a frame's budget once frames are played again. Timing each part showed that it scanned the 18 MB of the sparse parts (area 0, the on-chip registers) for pages that were not zero, and saved the renderer's lists word by word; Katana 28be268 looks only at pages ever touched and copies the lists whole, with the same bytes out. A checkpoint now takes 0.15 ms on Andrei's PC (0.72 ms in the cloud workspace), and a rewind 0.2 to 0.9 ms.

## Not yet

- **A match between two PCs**, over the internet: the next check, with Andrei.
- **A relay and a lobby**, for those whose [router](#connecting-over-the-internet) cannot let anybody in, and so that nobody needs an address. OpenMKGold has [a server for both](https://github.com/CodaLilitari/OpenMKGold/blob/main/tools/lobby_server.py), and Katana the player's side of the relay (`--relay`, `--room`). This game has not been played through it.
- **An input delay that suits itself to the line.** Today the host picks it, and two frames suit most lines.
- **A stricter build check.** Joining compares a digest of the recompiled code's addresses; two builds of the same code with different native tables or a different Katana pass it, and differences show up only as fingerprints out of step.
