# SLOOP + Filter Surfer

[SLOOP](https://github.com/isod89/sloop-fm1) 2.8.5 for the M-VAVE FM-1, with **Filter Surfer**: a hidden
surf game that plays on your own SLOOP music. A knob steers the board up and down the wave and sweeps the
filter; the wave rolls in time with your beat.

This is a separate firmware from the dojo fighter (boysclubcabo-prog/monkey-jedisloop-fm1). The FM-1 runs one
firmware at a time: install whichever you want to play.

![Riding, an air trick, a wipeout](docs/surf/screens.png)

## Play

**Hold GLO + SAVE for 1 second.** Your music keeps playing, and the game plays its filter.

| | |
|---|---|
| F3 (the lowest key) / G5 (the highest), or KNOB 1 | ride up / down the wave: low = a muffled low-pass, high = a bright high-pass |
| F5, at the lip | air trick (a spin): +500, **+1000 on the beat** |
| A3, held | tuck: faster, double points |
| HOME | quit (the filter goes back as it was) |

Dodge the rocks (three boards), grab the gold notes. Rocks and notes come in on the beat; it speeds up every
16. A wipeout slams the filter shut. F5 after the last board plays again.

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
