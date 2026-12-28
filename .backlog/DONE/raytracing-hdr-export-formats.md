# HDR image export: Radiance .hdr, OpenEXR and the UI

## Motivation

`HDRImage` reads and writes only Portable Float Maps (`saveAsPFM`, `loadPFM`; `DONE/raytracing-testability.md`, 3).
PFM is exact and needs no library, but few image tools open it. The formats other tools read are Radiance `.hdr`
(RGBE) and OpenEXR. The renderer doesn't export HDR at all yet: the UI saves PNG and BMP only, both 8-bit and after
the AgX view transform.

Goal: save the rendered image scene-linear in the common HDR formats, from the library and from the UI.

## Scope

### 1. Radiance `.hdr`

- `HDRImage::saveAsHDR` and `HDRImage::loadHDR`: the header (`#?RADIANCE`, `FORMAT=32-bit_rle_rgbe`, a blank line,
  `-Y <height> +X <width>`), then RGBE pixels: 8-bit mantissas sharing an 8-bit exponent, about 1% precision.
- The file stores the top row first, `HDRImage` the bottom row first: flip on both sides.
- Writing may store flat scanlines; reading must also decode the run-length encoded scanlines (widths 8 to 32767)
  that other tools write, and the old-style RLE if it's cheap.
- No library needed.
- The reading half also serves HDR environment images (`DONE/illumination-environment-light.md`, part 2): whichever item
  starts first brings `loadHDR`.

#### Resolution

Radiance `.hdr` without a library: `saveRadianceHDR` (`save_radiance_hdr.cpp`) and `loadRadianceHDR`
(`load_radiance_hdr.cpp`), which `HDRImage::saveAsHDR` and `loadHDR` call. Radiance's rounding: the mantissas truncated
on writing, read back in the middle of their step, so a channel stays within 2^-8 of the pixel's largest one. Negative
channels and NaN are written as 0 (RGBE has no sign), values beyond 2^127 as the largest value, pixels whose largest
channel is at most 1e-32 as black (Radiance's limit, which also keeps the mantissas' scale a normal float). The writer
run-length encodes scanlines of 8 to 32767 pixels as Radiance does (flat ones outside), the reader takes those, flat
scanlines, the old-style encoding (`(1, 1, 1, n)` repeats, shifted by 8 per repeat in a row), any `#?` line, other
variables and comments, and all eight orientations of the resolution line (`-Y`/`+Y`, `-X`/`+X`, transposed). It
rejects other formats (XYZE), broken and truncated scanlines and images beyond 2^28 pixels. `EXPOSURE` lines are
ignored. The scale of each pixel is one scalar `ilogb` and `ldexp`, the channels are scaled and floored in `Float4`
lanes (the vectorization library has no `frexp`). The environment light's part 2 can load backgrounds with `loadHDR`
now; `Resources` doesn't yet.

### 2. OpenEXR

- `HDRImage::saveAsEXR` and `HDRImage::loadEXR`, RGB as half or float channels (pick one, or a parameter), with a
  lossless compression (ZIP or PIZ).
- Needs a library: the `openexr` vcpkg port (it throws exceptions, so the target that wraps it opts in like mesh
  loading does, see the root `CLAUDE.md`) or `tinyexr` (single header, no exceptions, `miniz` or `zlib`). Add it to
  `vcpkg.json` for the `x64-windows-static` triplet and keep it in one source file, like WIC in `save_png.cpp`.

#### Resolution

tinyexr 3.2.0 (the vcpkg port, with miniz; no exceptions), not the `openexr` port (exceptions, and Imath, libdeflate,
OpenJPH and zstd with it): `saveEXR` (`save_exr.cpp`) and `loadEXR` (`load_exr.cpp`), the only files that include
`tinyexr.h`, as WIC is in `save_png.cpp` and `load_png.cpp`; `raytracing` links `unofficial::tinyexr::tinyexr`
privately. `HDRImage::saveAsEXR(filename, EXRPixelType)` writes R, G and B (stored B, G, R, by name) as half floats by
default or as 32-bit floats, ZIP compressed, scanlines, the top row first; `loadEXR` reads half and float channels,
scanlines and tiles, the data window, a file of one channel into all three (tinyexr's `LoadEXR`), and ignores alpha.

### 3. Export from the UI

- The save dialog (`OpenGLWindowsRaytracerUI.cpp`) offers PFM, `.hdr` and `.exr` next to PNG and BMP and picks the
  writer by extension.
- The HDR formats save `RaytraceConfiguration::image` (sRGB-linear), not `RaytracerUI::outputHDR`: for the image
  view that one is replaced by the AgX display image. Decide whether the exposure applies (probably not: the file
  stays scene-referred, a viewer applies its own).
- Maybe a command-line option next to `--exit-after-render` (e.g. `--save-hdr=<file>`), so test renders can be
  compared in float.

#### Resolution

- `saveImageFile` (`save_image_file.h`, by `imageFileFormat` and `ImageFileFormat`) saves PNG and BMP as shown, PFM,
  `.hdr` and `.exr` from `RaytracerUI::outputSceneLinear`: the shown map before the exposure and the view transform,
  for the image view `RaytraceConfiguration::image` (the timing and depth maps as shown, they have no view transform).
  Decided: no exposure, the files stay scene-referred.
- The dialog lists PNG, BMP, PFM, Radiance HDR, OpenEXR with half floats and OpenEXR with 32-bit floats (by the filter
  picked, index 6).
- `--save-hdr=<file>` saves the first image besides `ray-traced.png`, as `.pfm`, `.hdr` or `.exr` of 32-bit floats;
  other extensions are refused with an error in the log.
- `ImageFileFormatTest` and `SaveImageFileTest` cover the choice by extension and which image each format gets.
- Tried 2026-12-05: `--save-hdr` with all three formats (Cornell box); the user saved the image view from the dialog
  as PFM, `.hdr`, half and 32-bit `.exr`, which an independent Python reader decoded: 512 x 512 each, scene-linear
  (up to 8.2), the 32-bit EXR the PFM's floats bit for bit, the half EXR within 2^-11, the `.hdr` within 2^-8 of each
  pixel's largest channel, the rows the right way up. Not tried: saving the timing and depth views (the same code
  with another map).

## Tests

- Round-trips through each format: exact for EXR float channels, within the format's precision for RGBE and half
  floats (values beyond [0, 1], tiny and huge ones, black).
- `.hdr`: a hand-written RLE scanline decodes; the row order is flipped; broken and truncated files are rejected.
- EXR: a file written by the library reads back with the expected channel order and row order.

### Resolution

- `HDRImageTest`: `saveAsHDRLoadHDRRoundTrip` (9 and 3 pixels wide: encoded and flat scanlines; each channel within
  2^-8 of the pixel's largest, black exactly), `saveAsEXRLoadEXRRoundTripWithFloats` (exact, also negative, tiny, huge
  and infinite values), `saveAsEXRLoadEXRRoundTripWithHalfFloats` (within 2^-11 of normal halves, 2^-25 below them,
  infinite beyond 65504).
- `LoadRadianceHDRTest`: a hand-written run-length encoded scanline (runs and literals per component), old-style runs
  (with the shift), flat scanlines, black, `-Y` and `+Y`, `-X` and a transposed file, other `#?` lines and variables
  with CR LF, and 16 broken or truncated files.
- `SaveRadianceHDRTest`: the header and the top row first byte by byte, an encoded scanline, the clamping (negative,
  NaN, infinite, below 1e-32), an unwritable path.
- `LoadEXRTest`: files written by tinyexr itself (`SaveEXRImageToFile`): the channels by name and the top row first,
  alpha ignored, one channel spread, and a non-EXR, a truncated and a red-less file rejected. `SaveEXRTest`: ZIP,
  scanlines, the data window, half channels B, G, R by default, float ones when asked.
- All 4930 tests pass in Release, `raytracing` and `raytracerui` also in High Precision. In the Cornell box render
  (`--save-hdr`) 16 % of the pixels have slightly negative sRGB-linear channels (down to -0.014, the saturated walls
  out of the sRGB gamut), which RGBE can't store: the `.hdr` matches the PFM within 2^-8 against the values clamped
  at 0, PFM and EXR keep them.

## Key files

- `sources/raytracing/include/raytracing/common/HDRImage.h`, `sources/raytracing/src/raytracing/common/HDRImage.cpp`
- `sources/raytracing/CMakeLists.txt`, `vcpkg.json` (OpenEXR)
- `sources/raytracerui/src/OpenGLWindowsRaytracerUI.cpp` (save dialog), `sources/raytracerui/src/RaytracerUI.cpp`
- `tests/raytracing.native-test/src/raytracing/common/HDRImage_test.cpp`

## Related backlog items

- `DONE/illumination-spectral-output-formats.md`: writes the 8 spectral channels as PFM and leaves multi-channel OpenEXR
  as a follow-up; an EXR writer from here could take more channels later.
- `DONE/illumination-environment-light.md`: environment images in these formats.
- `DONE/raytracing-testability.md` (3): the PFM I/O this item builds on.
