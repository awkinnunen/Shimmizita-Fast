**MOD panel fix (LV2 2.2)** · Turning a knob now leaves the pedal in place. Drag the logo or title to move it on the pedalboard. The sound, presets, port assignments and plug-in ID are unchanged.

After updating, reload the MOD interface to pick up the new panel.

An independent optimization of **Guitarix Gxshimmizita** for MOD Dwarf. Many thanks to the [Guitarix developers](https://github.com/brummer10/guitarix) for the original stereo shimmer reverb.

Upload **ShimmizitaFast-Dwarf.tar.gz** intact through MOD SDK. The Fast version has its own LV2 identifier, so you can keep the original effect. Try **Bass ambience**, then turn Pitch shift up to +5.

In a standalone test on Dwarf at 48 kHz with 256-frame buffers, Fast used 79.6% less processing time at zero pitch shift and 73.0% less at +5. Results depend on settings. [Test method and measurements](https://github.com/awkinnunen/Shimmizita-Fast#dwarf-performance) · [Credits and license](https://github.com/awkinnunen/Shimmizita-Fast/blob/main/NOTICE.md)

The corresponding source and build scripts are in **ShimmizitaFast-source.zip**. GPL-2.0-or-later.
