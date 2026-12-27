# The SYNWAV link

A small state-and-events protocol for two or three instruments that share one space over direct Wi-Fi.

Ping-Sheng Wu (吳秉聖), 2026. Protocol version 6. This document is licensed under [CC BY 4.0](../LICENSE-docs): share it, translate it, change it and build on it, commercially too, as long as you credit the author, link the licence and say what you changed.

**摘要**　兩台或三台 FM-1 不經路由器，以 Wi-Fi 直接連線，共用一個連續的空間。每個 64 bytes 的封包都帶著傳送端的完整狀態和最近八個事件，漏掉的封包由下一個補上，不必要求重傳。跨越螢幕的物件只傳一個事件和一個亂數種子，由接收端自己算出動作；每台只判定發生在自己這邊的事。

Two or three FM-1s talk directly. There is no router, no server and no pairing menu.

## What is new here and what is not

| | |
| --- | --- |
| Made for SYNWAV | the packet, how lost events are recovered, how a shot crosses from one screen to the other, and who decides what |
| By others | the direct radio mode, MODE JANK, by Henri David, in [fm1-base](https://github.com/charlesvestal/fm1-base); the multicast group address, from Ableton Link |

Sending the newest state with the last few events, instead of asking for lost packets again, is a known approach in networked games. What this document describes is one way to use it between small instruments.

## Radio

SYNWAV uses fm1-base's MODE JANK by Henri David: open 802.11 data frames from unit to unit, with no access point. Nothing is encrypted. Anyone in range can receive the packets, and could send some of their own, so nothing but the game goes into them.

| | |
| --- | --- |
| Groups | 1 to 9, chosen with `GLO` |
| Wi-Fi channel | groups 1, 4, 7: channel 1. Groups 2, 5, 8: channel 6. Groups 3, 6, 9: channel 11 |
| Transport | UDP to 224.76.78.75, port 20811 |

224.76.78.75 is Ableton Link's group address. fm1-base already joins it, so SYNWAV uses it with a port of its own. It is not a Link session and shares no tempo.

## Packet, version 6

Always 64 bytes. Versions 4, 5 and 6 do not hear each other. Sender and partners are 32-bit numbers, highest byte first.

| Byte | What |
| --- | --- |
| 0, 1 | `K`, `J` |
| 2 | version, 6 |
| 3 | number of the sender's newest event |
| 4 to 7 | sender |
| 8 to 11 | the first unit it is linked with, 0 for none |
| 12 to 15 | the second one, 0 for none |
| 16 | wave, 0 to 63 (bits 0 to 5: 0 sine, 16 triangle, 32 saw, 48 square, the rest lie between two), ready (bit 7) |
| 17 to 20 | the envelope: attack, decay, sustain, release, 0 to 100 |
| 21 | forms still standing, one bit each |
| 22 | store, 0 to 8 |
| 23 | charge |
| 24 | last key |
| 25 | hue |
| 26 | phase (bits 0 to 3), and the seat that won last (from bit 4) |
| 27 | round |
| 28 | rounds won, two bits for each seat |
| 29 | FM algorithm, 0 to 6 (0: off; 0 also from a unit older than 0.23) |
| 30 to 31 | 0 |
| 32 to 63 | the last eight events, four bytes each |

An event is a kind and three values. A shot that crosses carries the sender's column, the seat it goes to and a seed. A shot that was stopped is named by its wave, 0 to 63, or 64 if it was nobody's.

## Seats

The units that hear each other on the first screen form a party of two or three. If there are more, the three lowest ids play. Sorted by id, their places are their seats, so every unit works out the same order by itself and nothing has to be agreed on.

Three units lie in a Y, tops to the middle. The left half of one top edge faces the right half of the left neighbour's, so a column still comes in at `240 - x`. When one is out, the two that are left have the whole edge between them again.

A unit aims to send every 25 ms in a match, every 60 ms once linked, and every 200 ms while it is looking for another. An event goes out at once.

## Lost packets

Nothing is sent again on request. Byte 3 says how many events there have been. The receiver takes those it has not seen from the eight at the end of the packet, so an event is missed only when more than eight have passed since the last packet that arrived. Packets that were overtaken are ignored. The rest of the packet is the sender's present state, which replaces the old one.

## Who decides what

- Each unit decides what happens in its own sky: what was stopped, and what was hit.
- A shot that crosses is one event: a column, a seat and a seed. Only the unit in that seat acts on it. The receiver turns the column round (`x` becomes `240 - x`) and works out the fall by itself.
- The lowest seat still there keeps the rounds. The others follow. If that unit goes away, the next one takes over.
- When two hues are less than 75 degrees apart, the higher seat takes a hue further away while they are linked. The lowest seat keeps the one it chose.
- After 2.5 seconds without a packet a unit counts as gone. If nobody is left to play, the match ends and the first screen looks again.

## What has been tested

`tests/two.js` and `tests/three.js` run two and three units on a simulated air that drops packets at random. On 2026-12-27 matches ran to the end with 0, 20 and 40 percent of the packets dropped. Two real units have since played a match, and so have three. Their packet loss has not been measured.

## How to cite

> Wu, Ping-Sheng (2026). *The SYNWAV link: a state-and-events protocol for instruments sharing one space*. Protocol version 6. https://github.com/PSW5/synwav

A DOI will be added with the first public release.

## Using it

- This document: CC BY 4.0. Credit example: "Based on the SYNWAV link by Ping-Sheng Wu, CC BY 4.0", with a link here and a note of what you changed.
- The source code in this repository: GPL-3.0-only. Copying it brings the GPL with it.
- Writing your own code from this description is fine and does not bring the GPL with it. A citation is appreciated.
