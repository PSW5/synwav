# From one FM-1 to another

SYNWAV can put the version it runs on another FM-1, over a USB cable ([app/give.c](../app/give.c)) or over the air ([app/air.c](../app/air.c)). Hold HOME on the start screen and turn SELECT to one of the three:

| Choice | What the other FM-1 needs |
| --- | --- |
| GIVE BY CABLE | Any firmware that takes the usual packages |
| GIVE BY AIR | SYNWAV 0.21 or later, the same group, TAKE BY AIR chosen |
| TAKE BY AIR | The other one gives |

**Over a cable: confirmed on real units**, SYNWAV 0.21 onto one with 0.8 and onto one with another community firmware. Not tried yet on a real unit with M-VAVE's own firmware. **Over the air: confirmed on real units.** The tests below run on a computer, against fm1-base's own update code and in an FM-1 emulator.

## Over a cable

The FM-1 that gives is the USB host and does what the install page does in a browser. The other one needs nothing new.

1. It reads its own app area once and checks it against the CRC stored with it. A damaged copy is not offered.
2. It becomes a USB host and asks the FM-1 on the cable for its identity. The screen shows it. Nothing is sent until PLAY is pressed.
3. It sends the upgrade command. The firmware on the other FM-1 reads the update loader from the package, stores it and restarts into it.
4. The loader compares the flash with a table of checksums, 4 KiB at a time, and asks only for what differs. It never writes the boot area.
5. The other FM-1 restarts. The transfer is done when it reports the same identity.

The package is not kept anywhere. It is put together as it is read: the header is computed, the app area comes from the flash, and the boot area and the update loader are built into the firmware (about 28 KB). The result is the released `.fwsc`, byte for byte, without the identity marks of the file format.

### Power and cable

A plain USB-C cable that carries data should do, with both units on their batteries. Neither one supplies 5 V, and neither needs it to connect. Another project has run MIDI between two FM-1s that way ([ChoralRoot](https://github.com/Quixotic7/ChoralRootFM1/blob/main/docs/HISTORY.md)).

If nothing happens, leave the cable in and switch the other FM-1 off and on: M-VAVE's own firmware can need that when there is no 5 V. Then try another cable, and last a USB-C adapter or a hub with a supply of its own. Use one 5 V supply at most.

### If it is interrupted

| When | What happens |
| --- | --- |
| During part 1 | The other FM-1 keeps its firmware. |
| During part 2 | It stays in its update loader, also after it is switched off. Connect it again and it goes on from where it was, from the same FM-1, another one or the install page. |

### What it refuses

M-VAVE's Open firmware only accepts a package it was told about first, and only M-VAVE's own. Put the official firmware back with a computer first, then install SYNWAV. The install page refuses it too.

An FM-1 that waits in the update mode of M-VAVE's own firmware is refused as well. Switch it off and on first.

## Over the air

1. The FM-1 that gives reads its own app area, checks its CRC and the author's signature, and then says four times a second what it has.
2. The one that takes shows the version. After PLAY it asks for it, and both screens show the same four-digit number. The one that gives starts only after PLAY there.
3. The one that takes asks for one 4 KiB sector at a time, in nine pieces of 456 bytes, and asks again for pieces that did not come. Blank sectors are not sent. In the tests this takes about 14 s without loss and 27 s with a quarter of the packets lost.
4. The sectors are kept in a part of the flash that SYNWAV does not use (0x97000 to 0xD9FFF). If another firmware left data there, the screen asks first.
5. When all is there it is read back from the flash and the signature is checked: Ed25519 over the identity and the SHA-512 of the contents. Nothing SYNWAV runs or saved has changed until then.
6. The FM-1 restarts into a loader of its own ([app/loader_air.c](../app/loader_air.c)), which copies the sectors into place and restarts again. It never writes the boot area.

The datagrams go to UDP port 20812 of Ableton Link's multicast group, over the same radio link as the game. Their layout is at the top of `app/air.c`.

### If it is interrupted

| When | What happens |
| --- | --- |
| During the transfer | Both keep their firmware. After 15 s without an answer the screen says so. |
| During the installation | It goes on when the FM-1 is switched on again. |
| It gets stuck at the same place three times | The old firmware starts, if it is whole. Otherwise the FM-1 waits in its update loader for a cable. |
| What was kept turns out to be damaged | The old firmware starts. If that is damaged too, the FM-1 waits in its update loader for a cable, with SYNWAV on another FM-1 or the install page at the other end. |

### The signature

Only a package signed with the author's key can be given over the air. One you built yourself can be given by cable. For a fork, make your own key with `tests/sign_pack.py --new` and put its `sign_key.h` into `app/`.

## Building and testing

The boot area and the loader come from the package itself, so `build.sh` builds first without them. The loader for the air makes it three builds. They contain parts of JieLi's SDK and are not in this repository.

```sh
bash tests/give.sh <fm1-base> <new package> <old package>            # thirteen cases: old, same, stock identity, another maker's firmware, cable out, lost packets ...
python3 tests/air.py <fm1-base> <signed package> <old package> <air_pack.h>   # ten cases: loss, damage, power cuts, a wrong signature ...
node tests/give_screens.js web/engine.js dist/app.wasm <directory>   # every screen
```
