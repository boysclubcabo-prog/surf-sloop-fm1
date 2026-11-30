# SLOOP + Filter Surfer

[SLOOP](https://github.com/isod89/sloop-fm1) 2.8.5 for the M-VAVE FM-1, with **Filter Surfer**: a hidden
surf game that plays on your own SLOOP music. A knob steers the board up and down the wave and sweeps the
filter; the wave rolls in time with your beat.

This is a separate firmware from the dojo fighter (boysclubcabo-prog/monkey-jedisloop-fm1). The FM-1 runs one
firmware at a time: install whichever you want to play.

![Riding, an air trick, a wipeout](docs/surf/screens.png)

![Day, barrel, sunset, night](docs/surf/day-night.png)

## Play

**Hold GLO + SAVE for 1 second.** Your music keeps playing, and the game plays its filter.

| | |
|---|---|
| F3 (the lowest key) up / G3 (the lowest G) down, or KNOB 1 | turn up / down the wave (fast; he leans into each turn): low = a muffled low-pass, high = a bright high-pass |
| F5 | jump straight up and down, anywhere: over a rock **+200**, on the beat **+100** |
| A3, held | tuck: faster, double points |
| HOME | quit (the filter goes back as it was) |

It starts at a good clip and keeps speeding up: more rocks, coming faster, and **your song's tempo rises with it** (up to
+40 %). Dodge or jump the rocks (three boards), grab the gold notes, go as far as you can and beat your **BEST**
(kept until the FM-1 is switched off). A wipeout slams the filter shut and **tape-stops your music**. Ride high in the pocket for a moment and you get
**BARRELED**: the wave closes over you, your music gets an echo wash and distance scores triple (out after 3.5 s,
+500). The further you go, the day turns to sunset, then night. F5 after the last board plays again; HOME
puts the filter and the tempo back as they were.

## Install

1. Back up your projects, presets and samples.
2. In Chrome or Edge, open **https://boysclubcabo-prog.github.io/surf-sloop-fm1/**
3. Plug in the FM-1, press **Install**, keep it plugged in until it restarts.

Rescue: hold OCT− while switching on. Back to stock: M-VAVE's M-UPGRADE.

## Build

Every push builds on GitHub (Actions → Build firmware); pushes to `main` publish the installer page.

## Credits

SLOOP by isod89, based on Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only (`LICENSE`,
`LICENSING.md`). The surfer art is original (made with PixelLab for this project).
