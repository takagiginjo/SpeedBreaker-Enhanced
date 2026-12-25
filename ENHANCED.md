# SpeedBreaker Enhanced — 0.2.8 Optimized (experimental)

An independent Windows/Vulkan graphics-enhancement development branch for **Need for Speed: Most Wanted (2005), Xbox 360 edition** on [SpeedBreaker](https://github.com/SpeedBreakerProject/speedbreaker). It builds on upstream v0.2.8 / Windows beta.11 and the custom CPU-history branch. It is not the PC edition and is not an official EA product.

## Graphics settings

| Setting | Behavior |
| --- | --- |
| Motion Blur Type | Original (enhanced radial integration), Vector (experimental), Off. Modern MB removed. |
| Motion Blur Samples | Performance: 8 total scene taps; Quality: 16 total scene taps (native center + seven weighted radial groups). Lens filtering may add texture reads. |
| Motion Blur Strength | Live shutter/ray strength adjustment. |
| Vector Motion Blur | Experimental symmetric shutter with depth/velocity rejection and original-blur fallback where velocity is missing. Not a replacement for the stock path until tested. |
| Chromatic Aberration / CA Radius | Separate strength and peripheral coverage controls; applied to scene samples before motion blur. |
| Peripheral Defocus / Defocus Radius | Independent intensity and sampling radius; weighted nine-tap Gaussian kernel before motion blur. |
| Vignette | Adjustable peripheral darkening at scene composite, before HUD. |
| Enhanced Bloom | Original bloom chain with scale-aware filtering (restart required). |
| Enhanced DOF Filtering | Optional higher-quality cinematic DOF reconstruction, independent of peripheral defocus. |
| Alternative Anti-Aliasing | Original or native-resolution NVIDIA DLAA, supported RTX hardware and matching 1080p/1440p/4K scene/output dimensions only. No DLSS upscale presets. |
| DLAA Sharpness | Independent optional clamped local sharpening; only while native reconstruction is actually active. |

All incremental lens effects and DLAA sharpness default to zero. The original blur is the default; start with 8 samples. On CPU-limited machines keep experimental vector mode off unless specifically testing it. Lens taps multiply with the blur tap count, so reduce defocus/sharpness for GPU-limited scenes. Old Modern MB/AO debug settings and DLSS modes are obsolete; select Original or DLAA in the menu if migrating.

## Optimization changes

Retains reusable CPU motion-history storage, packed constant history validation, and cached draw-path settings. Removes the inactive experimental AO/coverage mask pipeline, Modern MB, vector diagnostic overlay and custom temporal frame traces/scanline overrides. Keeps upstream error reporting and necessary renderer tracking intact. Motion history remains conditional on experimental VMB or live DLAA.

## Build and installation

The custom [Windows workflow](https://github.com/takagiginjo/SpeedBreaker-Enhanced/actions/workflows/windows-experimental.yml) builds the Windows host and native DLAA add-on. Use the matching artifact for the commit, and back up the existing installation and settings before testing. Follow the upstream [README](README.md#quick-start) for supported installation. You must supply your own legally obtained Xbox 360 disc backup; do not share game files.

## Development status

This is experimental source, not a measured performance or visual-quality guarantee. Runtime shader translation, native DLAA, cinematic DOF, rain, night races, HUD isolation and motion-vector stability require in-game validation. No new game assets are committed. Existing upstream licenses and credits remain in effect (see [README](README.md), [COPYING](COPYING) and [NOTICE](NOTICE)).
