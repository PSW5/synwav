# Changelog

## 0.23 beta, 2026-12-27, the first public release

- Confirmed on real FM-1s: matches with two and with three units, and installation over the air from one unit to another.
- `ALGORITHM` selects one of six FM algorithms, or none. One or two sine waves bend the phase of the chosen waveform, as deep as the envelope is high. It changes the sound, and the waveform drawn on the start screen; the trail of an energy ball and its strength stay as they were. Off by default.
- The hue is on `PRESETS` alone. Before, both knobs changed it.
- The algorithm is sent with the other settings, so the other units hear it too. Computer opponents pick one at random.
- Settings saved by an older version are kept.

## 0.22 beta, not released

- An energy ball that has risen above the top of the health bars goes over to the other player, even if the key is released. Before, a key released up there still made it burst. The ball flashes white as it passes.
- The S section of the envelope ends where the ball passes that height. The small cross that shows where to intercept no longer appears above it.
- The screen that refuses M-VAVE's Open firmware says what to do: install the official firmware first.
- Three players: when a third burst sounds at once, the older ones fade out sooner, so the sound does not break up. In the emulator's worst cases it no longer does.
- The link is as in 0.21, but every unit should run the same version: the rule is each unit's own.

## 0.21 beta, not released

- An installation over the air that gets stuck three times in a row gives the old firmware back, or waits for a cable if that one is damaged. In 0.20 it could have been stuck at every start. Both units need 0.21 for the wireless way.
- The signature is checked without the kind of code the FM-1's processor is known to get wrong now and then.
- The unit that gives over the air shows how many pieces it had to send again.
- The line about 5 V on the cable is gone: the FM-1 cannot tell.
- The install page works on an iPhone, in the MIDIWeb Browser app. Confirmed on a real FM-1.
- Confirmed: one real unit installs it on another over a USB-C cable, over version 0.8 and over another community firmware.
- Confirmed: three real units play a match together. The manual shows how to lay them out.

## 0.20 beta, not released

- One FM-1 can install the version it runs on another over the air. Both need 0.20 or later and the same group. Hold HOME on the start screen, turn SELECT to GIVE BY AIR on one and TAKE BY AIR on the other. PLAY must be pressed on both. See docs/GIVE.md. Tested on a computer, not between two real units yet.
- Packages are signed. An FM-1 installs what came over the air only if the author's signature on it is right.
- The way over a cable is as in 0.19, now under GIVE BY CABLE on the same screen.
- The letters have a hyphen: 0.19 wrote FM?1.
- Confirmed: two real units play a match against each other.
- The game and the link are as in 0.19: units with 0.17 to 0.20 hear each other.

## 0.19 beta, not released

- One FM-1 can install the version it runs on another over a USB cable, without a computer. Hold HOME on the start screen, press PLAY, connect the other FM-1, check what it runs, press PLAY again. See docs/GIVE.md. It has only been tested against the update code on a computer, not between two real units.
- The other FM-1 can run M-VAVE's own firmware or any other that takes the usual packages, or be waiting in its update loader after an install that was cut off. M-VAVE's Open firmware is refused.
- The FM-1's own copy is checked before it is offered, and a cable that comes out half way is picked up from where it was.
- The game and the link are as in 0.18: units with 0.17, 0.18 and 0.19 hear each other.

## 0.18 beta, not released

- The machine has five levels and starts at the easiest. A round won against it: one level up; a round lost: one down. It starts at LV1 again when the FM-1 is switched on.
- At the lower levels it sends less, leaves more of what falls on it, waits longer and times its shots worse, and what it sends falls slower. LV4 is what every match began with before.
- The level stands at the top of the screen before each round.
- The link is as in 0.17: units with 0.17 and 0.18 hear each other.

## 0.17 beta, not released

- The wave can lie anywhere between two of the four. SELECT turns it, 16 steps from one to the next, in a ring: sine, triangle, saw, square and back to sine. OCT+ and OCT- jump to the next or the previous of the four. The sound, the forms, the line behind a shot and what a hit sounds like all lie as far between the two.
- The start screen draws the wave as it is, over a scale of the ring. Turned while a key is held, the change is heard as it happens.
- Packets are version 6: byte 16 has the wave as 0 to 63. Units with 0.16 or older are not heard. Settings saved by 0.10 to 0.16 are kept.

## 0.16 beta, not released

- The envelope stands in the middle of the screen, in four parts of one width, each over its letter. Its bars are 2 px, a third of what they were. A longer attack, decay or release takes more bars of its part.
- Let go early and the note goes on in the release part. The parts it never came to stay grey.
- On the pick screen the knobs are ATK, DEC, SUS and REL, each under its part.

## 0.15 beta, not released

- Letters drawn for SYNWAV, in square 2 px dots, in place of the platform's typeface.
- No more round labels. A name stands plain and its value beside it in a square box, black on white: ROUND 1, AGAINST 2 MACHINES, the knob being turned, the A D S R of this moment. WON, LOST, WIN and LOSE take the colour of whoever won.
- The four knobs have a scale with a square mark.

## 0.14 beta, not released

- The envelope is drawn in the same large dots as the time left: a bar for every 88 ms. Bars take your colour as the key is held, and the bar of this moment fills from below. If you let go early, what you did not use stays grey above.
- On the pick screen a key held for long waits at the end of the sustain, so its release can always be seen.

## 0.13 beta, not released

- The pick screen shows the battery: three bars, an empty orange one when it is nearly flat, USB when a computer powers the FM-1.

## 0.12 beta, not released

- A new name: SYNWAV. It was called OVERHEAD up to 0.11. The game, the sound and the protocol are the same as in 0.11.

## 0.11 beta, not released

- A black ground, with the dithered halos and fog of 0.8 (2 px dots, 4 × 4 Bayer) round the overlapping forms of 0.9.
- When you lose a form the whole ground lights up, then goes out in the same dots, back to where you were hit. At most one flash in 0.42 s.

## 0.10 beta, not released

- It teaches a little synthesis. The four materials are now four waves, each with its form: sine (circle), triangle, saw (diamond), square.
- Trails show the waveform chosen by the player who sent the energy ball. Higher keys draw shorter waves.
- The four knobs are an ADSR envelope, drawn on the screen and filled in while a key is held. The level of the envelope at the moment you let go sets the width of the burst.
- Knob values read in milliseconds while they are turned. Settings saved by 0.9 are not kept.
- Protocol version 5: it does not link with 0.9.

## 0.9 beta, not released

- Three units can share the sky, laid in a Y. Alone, you can play one machine or two. Protocol version 4: it does not link with 0.8.
- A new picture: soft solids that overlap instead of melting together, on a pale ground, with dot letters and one accent colour.
- The credits name every source, with the licence texts in `LICENSES/`.
- Not confirmed yet: a match between real units.

## 0.8 beta, not released

- Package identity `FM-1_6837000800`. Test packages before this one used `FM-1_9600`; the game is the same.
- Two units on direct Wi-Fi, or one against the machine.
- Four materials, four knobs, 72 hues.
- Not confirmed yet: a match between two real units.
- The description of the link is licensed under CC BY 4.0, with a citation file.
