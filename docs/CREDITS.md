# Credits and licences

SYNWAV builds on the work of many people. If you share or adapt it, please keep these names with it.

SYNWAV is by Ping-Sheng Wu, GPL-3.0-only. The description of the link, [LINK.md](LINK.md), is by Ping-Sheng Wu, [CC BY 4.0](../LICENSE-docs). The texts and pictures of the website and the manual are © 2026 Ping-Sheng Wu, all rights reserved.

## Code used in the firmware or on the site

| Part | By | Where it is used | Licence |
| --- | --- | --- | --- |
| [fm1-base](https://github.com/charlesvestal/fm1-base) (f5a9d4f) | Charles Vestal and contributors | the platform, and the emulator the web page runs on | MPL-2.0, with parts under other licences |
| [felucca-bsp](https://github.com/hugelton/felucca-bsp) and [Felucca](https://github.com/hugelton/Felucca) | Leo Kuroshita (@kurogedelic, Hügelton Instruments) | fm1-base's hardware layer | MPL-2.0; Felucca is GPL-3.0, and its author lets fm1-base use his parts under MPL-2.0 |
| [Optimist](https://github.com/w0ts/optimist): Wi-Fi, Bluetooth and MODE JANK | Henri David (hdavid) | the units' direct link | GPL-3.0-only OR MPL-2.0 |
| [Ableton Link](https://github.com/Ableton/link), ported to C | port by Henri David; protocol by Ableton AG | joining the multicast group | port GPL-3.0-only; original GPL-2.0-or-later |
| [Surge XT](https://github.com/surge-synthesizer/surge) | Surge Synth Team; first written by Claes Johanson | oscillators, written again in C (`app/surge.c`) | GPL-3.0-or-later |
| [sst-basic-blocks](https://github.com/surge-synthesizer/sst-basic-blocks), [sst-waveshapers](https://github.com/surge-synthesizer/sst-waveshapers), [sst-filters](https://github.com/surge-synthesizer/sst-filters), [sst-effects](https://github.com/surge-synthesizer/sst-effects) | Surge Synth Team | drift, wavefolding, filters (`app/surge.c`) | GPL-3.0; each file's own header applies |
| [fm-static](https://github.com/seajaysec/fm-static) | Chris Farrell (@seajaysec) | the web installer: finding the unit, checking the package | in fm1-base under MPL-2.0, by its author's leave |
| [Melodee](https://github.com/keremimo/melodee) | Kerem Kilic (@keremimo, Ellic Studio) | in fm1-base: boot compression, storage, MIDI sync | in fm1-base under MPL-2.0, by its author's leave |
| [AC79 AIoT SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) | Zhuhai Jieli Technology | radio settings, and files every FM-1 package needs | Apache-2.0 |

fm1-base is not copied into this repository: `build.sh` downloads it at a fixed commit. Its own list of everything in it is kept here as [fm1-base-CREDITS.md](../LICENSES/fm1-base-CREDITS.md), [fm1-base-LICENSING.md](../LICENSES/fm1-base-LICENSING.md) and [fm1-base-NOTICE.txt](../LICENSES/fm1-base-NOTICE.txt), with the licence texts next to them.

## Methods

- The sawtooth: *Alias-Suppressed Oscillators Based on Differentiated Polynomial Waveforms*, cited in Surge's `ModernOscillator.cpp`.
- The state variable filter: Andy Simper, Cytomic, [SvfLinearTrapOptimised2](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf).
- Sending the whole state with the latest events is a known approach in networked games.

None of the people named here endorse SYNWAV.
