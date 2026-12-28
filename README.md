# SYNWAV

[中文](README.zh-TW.md)

![The SYNWAV start screen with the triangle wave selected](docs/card.png)

SYNWAV is a multiplayer game built around connected battles, integrating fundamental synthesiser concepts such as waveforms, ADSR envelopes and FM synthesis algorithms into its gameplay, combining interactive competition with real-time audiovisual feedback and educational elements. The firmware can be installed directly via a smartphone and supports peer-to-peer installation and updates between devices, without the need for a computer. Developed as an experiment in AI-assisted development, this project explores the potential of electronic musical instruments in gaming, education and open-source community collaboration.

It runs on the M-VAVE FM-1. Two or three units connect directly over their built-in Wi-Fi without a router, and a signal sent from one unit appears on the screen of another. The units can be placed any way you like. With their top edges facing each other, you can see the signal travel across both screens. With one FM-1, you can play against the computer.

Made by artist [Ping-Sheng Wu](https://pingshengwu.com).

**0.23 beta.** Matches with two and with three physical FM-1s have been played.

- [Watch the film on Instagram](https://www.instagram.com/reel/DhdaVlkq80R/) (21 seconds, with sound)
- [Watch two units play each other in the browser](https://edu.pingshengwu.com/synwav/)
- [Manual](https://edu.pingshengwu.com/synwav/manual.html)
- [Install](https://edu.pingshengwu.com/synwav/install.html) (over USB, in Chrome or Edge on a computer or MIDIWeb Browser on an iPhone). Back up your FM-1 first.

<a href="https://www.instagram.com/reel/DhdaVlkq80R/"><img src="docs/film.jpg" width="270" alt="The SYNWAV film on Instagram"></a>

## Playing

Each of the 27 keys corresponds to one of the 27 columns on the screen.

- Press a key to launch a sonic energy ball up the corresponding column.
- Release the key to make the energy ball burst where it is. Anything the burst touches goes into your store.
- Hold the key until the energy ball rises above the top of the health bar. From then on, it flies to the other player even if you release the key.
- `OCT+` sends everything in your store. `OCT-` uses four items from the store to restore one lost section of ground.

Before a match, choose a waveform and adjust the envelope. These settings affect both the sound and the behavior of your energy balls.

- Before a match, turn `SELECT` to morph the waveform from sine (circle) through triangle (triangle), saw (diamond), and square (square), then back to sine. There are 16 steps from one waveform to the next. The sound and shape change with each step. Press `OCT+` to jump to the next full waveform or `OCT-` to jump to the previous one. Each energy ball leaves a trail in the shape of the current waveform.
- Turn `ALGORITHM` to bend the waveform with one of six FM algorithms, or none. This changes only the sound and the waveform on the start screen. Turn `PRESETS` to choose your color.
- The four knobs control the envelope's attack, decay, sustain, and release. Hold a key to hear the sound and watch the envelope fill in.
- During a match, holding a key takes the envelope through attack, decay, and sustain. Releasing the key starts the release phase. A higher envelope level at that point produces a wider burst.

You have three energy balls to use for both attack and defense. Each round lasts up to 75 seconds. The first player to win two rounds wins the match.

## The link

The FM-1s communicate directly through their built-in Wi-Fi radios. Each 64-byte packet contains the sender's full state and its last eight events, so the next packet can compensate for a lost one. The link is open and unencrypted and carries only game data. See [docs/LINK.md](docs/LINK.md).

## From one FM-1 to another

An FM-1 running SYNWAV can install the same version on another FM-1 without a computer. Hold HOME on the start screen, then choose USB or wireless transfer. Wireless transfer requires SYNWAV 0.21 or later on both units. The receiving unit verifies the author’s signature before replacing the firmware. Both ways have been confirmed on physical units. See [docs/GIVE.md](docs/GIVE.md).

## Building

On a Mac, with Python 3.11 or later:

```sh
bash build.sh 0.23     # dist/synwav-0.23.fwsc
bash build-web.sh     # dist/app.wasm, needs emscripten
```

`build.sh` downloads fixed versions of [fm1-base](https://github.com/charlesvestal/fm1-base) and a compiler, then checks the compiler's SHA-256 checksum. The script never accesses an FM-1.

| Folder | Contents |
| --- | --- |
| `app/` | Firmware |
| `web/` | Code for running multiple units on one page over a shared simulated wireless network |
| `tests/` | Tests that run without hardware |
| `docs/` | Link documentation, credits, and the image above |

## Tests

```sh
node tests/two.js web/engine.js dist/app.wasm 0.2 120    # two units, 20% of the packets lost, 120 seconds
node tests/three.js web/engine.js dist/app.wasm 0.2 160  # three units
node tests/cross.js web/engine.js dist/app.wasm /tmp     # one energy ball, from one screen to the other
bash tests/give.sh <fm1-base> <new package> <old package>   # this firmware given to another FM-1, by fm1-base's own update code
cc -O2 -w -I <fm1-base>/include -I app tests/levels.c -lm -o /tmp/levels && /tmp/levels     # made-up players against each level of the machine
```

## License

The code is GPL-3.0-only, see [LICENSE](LICENSE). The description of the link, [docs/LINK.md](docs/LINK.md), is CC BY 4.0, see [LICENSE-docs](LICENSE-docs): use it for anything, with credit. The texts and pictures of the website and the manual are not part of this repository: © 2026 Ping-Sheng Wu, all rights reserved. To cite this work, see [CITATION.cff](CITATION.cff).

Credits and the licenses of the parts it is built on are in [docs/CREDITS.md](docs/CREDITS.md).

Unofficial firmware, not affiliated with M-VAVE. You install it at your own risk. M-VAVE and FM-1 are trademarks of their owners.
