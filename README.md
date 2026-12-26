# Shimmizita Fast

**An optimized build of Guitarix Gxshimmizita for MOD Dwarf.** A stereo reverb with pitch shifting inside an eight-line feedback network. Blend the motion of the notes you play with a free-running LFO, or keep the pitch at zero for a more natural tail.

![Shimmizita Fast with the twelve MOD controls](lv2/fast/screenshot.png)

[Download for MOD Dwarf](downloads/ShimmizitaFast-Dwarf.tar.gz) · [Complete source](downloads/ShimmizitaFast-source.zip) · [SHA-256](downloads/SHA256SUMS) · [Original Guitarix](https://github.com/brummer10/guitarix) · [Optimization proposal](https://github.com/brummer10/guitarix/pull/308)

**MOD panel update (LV2 2.2)** · Drag any of the twelve knobs up or down to adjust it. The pedal stays in place. Drag the logo or title to move it on the board.

## Play

Save your pedalboard. Upload the intact Dwarf archive through MOD SDK. Search for **Shimmizita Fast** and connect both channels. The original effect can stay installed. This independent build has its own identifier, `urn:plugarikehitys:shimmizita-fast`, and the same twelve controls as the original. Existing boards with Fast keep their parameter mapping. The desktop builds are distributed separately on the [plug-in page](https://awkinnunen.github.io/audio-plugins/).

1. Start with **Bass ambience** and play a long note. Adjust Mix and the two decay times.
2. Set Pitch shift to +5 for a fourth above the note. Bring up Pitch mix gradually. Even at zero shift, the pitch path adds a short delay.
3. Turn Mod source towards zero for envelope control or towards one for the LFO. Use Mod depth to bring in movement.

## Dwarf performance

Median CPU time as a percentage of one core in a separate LV2 process on MOD Dwarf, 48 kHz, 256 frames, six four-second runs. The reference is the installed Gxshimmizita 28.3. The numbers describe this effect in isolation. Whole-board load depends on the rest of the signal chain.

| Setting | Guitarix | Fast | CPU time saved |
|---|---:|---:|---:|
| Bass ambience, pitch 0 | 17.715% | 3.617% | 79.6% |
| Same settings, pitch +5 | 34.100% | 9.222% | 73.0% |

At zero shift the six-second synthetic test matched all 576,000 channel samples exactly. At +5 the RMS difference was 198.9 dB below the original signal. Other settings, long feedback tails and different compilers can give different results. The Fast DSP in this package is byte-identical to the one measured on the Dwarf.

[Measurements](results/summary.csv) · [Individual runs](results/cpu.csv) · [Audio comparisons](results/null.csv) · [Test host](tests/bench.cpp)

## Build and test

Use Bash, Python 3, GNU binutils and a Dwarf-compatible AArch64 GNU/Linux cross-compiler. Run `./compile.sh` with CXX and STRIP set to your cross tools, then `python3 package.py`. The release used the Bootlin AArch64 glibc stable 2018.02-2 toolchain and Zig 0.17.1 as the Clang frontend. For that combination, set TC to the extracted toolchain root, CXX to aarch64-linux-g++ and ZIG to the full path of the Zig executable. The native tests need a Linux C++ compiler with sanitizers.

- Run `./tests/sanity.sh` for in-place stereo, automation, variable buffers, reactivation and dry pass-through at 44.1, 48 and 96 kHz.
- On ARM64, place the generated bench executable and fast.so in an isolated folder. Set GX_REFERENCE to the path to the original Gxshimmizita shared library. Run `./bench check board 256 6 1 stock fast` and repeat with shift in place of board. For timing use `./bench time board 256 4 6 stock fast`. Only time the plug-ins on hardware. Do not benchmark during live playback.

The build uses bounded blocks, double-precision delay lines and paired AArch64 NEON pitch calculations. It keeps modulation and delay history across parameter changes. See [credits and licenses](NOTICE.md). The MOD Dwarf bundle includes an English panel, Default and Bass ambience. This is a community build, independent of the upstream release.
