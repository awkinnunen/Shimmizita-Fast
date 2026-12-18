# Guitarix reference

These files document the starting point for the independent Shimmizita Fast implementation. They come from [Gxshimmizita 28.3 in the MOD Guitarix tree](https://github.com/mod-audio/guitarix/tree/589dd79b2d7ad2b5e0db4c18c25279d6e94a1552/trunk/src/LV2). See [the MOD recipe](https://github.com/mod-audio/mod-plugin-builder/tree/master/plugins/package/guitarix) and [the original Guitarix project](https://github.com/brummer10/guitarix).

The Faust equations are in `faust/shimmizita.inc` and `faust/shimmizita.dsp`. The reference LV2 code, including generated C++, is in `gx_shimmizita.lv2`. These excerpts retain the original copyright notices and [Guitarix licensing information](COPYING). Fast compiles its own `src/shimmizita.cpp` directly. No Faust compiler or Guitarix build is required.
