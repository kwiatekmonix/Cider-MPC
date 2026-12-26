# Cider

**[Paczka do instalacji na MPC](release/Cider_1.3.0_MPC.zip)** · **[Paczka DAW (Windows, Linux)](release/Cider_1.3.0_DAW.zip)** · **[Instrukcja obsługi (PL)](INSTRUKCJA.md)** · MIT
High gain guitar distortion with a noise gate, for the Akai MPC (insert effect). By Ml Dean.

![screen](screen.png)

| Knob | What it does |
|---|---|
| Volume | output level |
| Tone | dark (0) to bright (10) |
| Gate | 0 = off, higher mutes more noise between notes |
| Gain | amount of distortion |
| Input | -24..+24 dB before the distortion, to match your source |
| Blend | parallel mix: 0 = untouched input, 100 = Cider only (default) |

Put a speaker cabinet simulation (or a real amp) after it.

The voicing was fitted to measurements of a hardware overdrive pedal. The fitting scripts are in `fit/`; the captures
are not included (`fit/sygnal.py` makes the test signal; set `CIDER_DATA` to the folder with your captures).

Tried on an MPC One+: it works.
Build with the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk): put this folder in its `plugins/` as `Cider`, then run `tools/build.py plugins/Cider`.
