# Chrome Horizon — ECHOSCAPE

A synth for the Akai MPC (standalone) with 31 built-in sounds, each drawn as a chrome sculpture over a liquid sea at sunset.
Chord mode, a 32-step arpeggiator, a 32-step stereo gate, three envelopes, three LFOs, six effect slots, MPCe pad corners and mod cables.

## Install

1. MPC OS 3.10.1 or newer. On the MPC: **Preferences → Enhancements (Beta)** → turn on **Enable Enhancements** and **External Plugin Support**.
2. Delete the old folder `ECHOSCAPE - VST - Chrome Horizon` from **VST2 Plugins** on your MPC drive, if there is one.
3. Copy the new folder `ECHOSCAPE - VST - Chrome Horizon` into **VST2 Plugins**.
4. Restart the MPC and load **Chrome Horizon** as a plugin instrument. Projects made with 1.0 open as they were.

## The pages (press a key again for its second page)

| Key | Page | What's on it |
| --- | --- | --- |
| F1 | HORIZON | The sound as a sculpture, eight main dials, the 18 ready-made sounds (arrows, or tap the name), ARP / GATE / FX, chord, voices |
| | LIBRARY | Your own presets, arp patterns, gate patterns and effects |
| F2 | SOUND | All 31 sounds. Tap a sculpture to play it |
| | VOICE | Tuning, voices, glide, chord, vibrato, noise, reverse |
| F3 | SUN | Drag the sun: left and right is the cutoff, up and down the resonance |
| | PEAKS | The volume, filter and pitch envelopes as mountains. Drag a peak |
| F4 | TIDES | Three LFOs. Tap a wave to change it |
| | PADS | What the four corners of an MPCe pad do. Off until you switch it on. Turn on MPE for the track too |
| | CABLES | Six cables from anything that moves (wheel, velocity, pressure, pad position, slow waves...) to the sound |
| F5 | ARP | The arpeggiator as a skyline: drag a tower, tap its number to mute the step |
| | GATE | The gate as lights on the water: above is left, below is right |
| F6 | FX | Six effects in a row. Tap a name to choose, a sculpture to edit |
| | POLISH | Drive, shine, stereo width, output |

## Your own library

Chrome Horizon reads presets, `.arp`, `.tgp` and `.fxi` files in the Lethal format. Put the library folder in one of these places:
`<drive>/VST Sound Banks/Lethal`, `<drive>/Lethal`, or `Content/Lethal` inside the plugin folder. The `Samples` folders are not needed: sample files are
not read, and each preset plays the built-in sound that fits its name best (shown on the LIBRARY page as "Plays with").

## Building it

    g++ -std=c++17 -I<MPC Plugin SDK 1.2>/framework mpc/tests/dump_params.cpp -o dump_params -lpthread && ./dump_params > build/params.json
    node mpc/skin/art/render.js && python3 mpc/skin/build_skins.py
    python3 <MPC Plugin SDK 1.2>/tools/build.py mpc && python3 tools/make_zips.py

- `src/ch_synth.h` voices, arpeggiator, gate · `ch_osc.h` the 31 sounds · `ch_fx.h` effects · `ch_lethal.h` library reader · `ch_params.h`, `ch_page.h` parameters
- `skin/art/` draws every picture: `chrome.js` the sculptures and the sea (three.js), `kit.js` controls, `pages.js` the pages
- `tests/touch_test.cpp` drives the pages, pads and cables the way an MPC does
