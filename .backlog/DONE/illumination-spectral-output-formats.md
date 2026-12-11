# 8-channel spectral output formats (.pfm / .exr)

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped)
- **Blocks:** nothing

## Motivation

Each sub-sample's `Spectrum` goes to XYZ and display RGB as soon as its primary ray returns (`spectrumToXYZ` with its
context's XYZ context, `xyzToDisplayRGB`, `Raytracer.cpp`), and the pixel averages the RGB values. `--save-hdr` saves
that scene-referred RGB image (PFM, Radiance HDR or OpenEXR, `DONE/raytracing-hdr-export-formats.md`); the PNG takes
the view transform. All spectral information is collapsed to three channels.

For uses where preserving full spectral fidelity matters — re-grading under different illuminants, spectral comparison
against reference renderers, scientific visualization, post-process color science experiments — the current path is
lossy in a way that can't be recovered. A wide-channel output format (8 channels for unpolarized, or 32 for polarized
Stokes at level 3) keeps the spectral information available downstream.

The original unpolarized-spectral implementation flagged this as *"explicit non-goal in this item, log a follow-up if
requested."* This is that follow-up.

## What a pixel's spectrum is

A pixel has no spectrum of its own on a fixed grid: each sub-sample samples 8 wavelengths of its context, 50 nm apart,
the hero in the first stratum (380 to 430 nm); previews spread 8 strata over neighbouring pixels (`pixelContext`),
full renders take one per sub-sample and round. But lane k of every context lies in [380 + 50 k, 430 + 50 k): averaging
the lanes over a pixel's sub-samples gives its spectrum in 8 bins of 50 nm, whatever the number of sub-samples. Finer
bins (25 or 10 nm) would hold a pixel's lanes in some bins only: they need many sub-samples per pixel, or neighbouring
pixels pooled.

## Scope

- An 8-channel image of the bins' mean radiances (`Float8` per pixel, beside the RGB `HDRImage`, only when asked:
  512 x 512 x 32 bytes = 8 MB), from the same sub-samples as the RGB image, adaptive rounds included.
- The denoiser filters RGB: the spectral image stays undenoised, or the a-trous passes apply the RGB image's weights
  to its channels too.
- **Format:** OpenEXR with 8 named channels (tinyexr is already a dependency, `save_exr.h`: it writes R, G and B only
  today), readable by DCC tools and numpy; or PFM generalized to N channels (no standard, but trivial to read). EXR
  first, now that the dependency is there.
- A CLI option beside `--save-hdr` (`--save-spectral=<file>.exr`), and possibly a key in the UI.

## Acceptance criteria

- The file loads as a `[height, width, 8]` float32 array (numpy via an EXR reader), channel names telling the bins.
- The bins integrated against the CIE 1931 functions averaged over each bin match the RGB image within the binning's
  error (measure it: the renderer integrates at the exact wavelengths), exactly for a flat spectrum.

## Out of scope

- Stokes-vector (polarized) output — that's level 3, file under `illumination-polarized-spectral.md` follow-ups.
- A spectral viewer / falsecolor visualization tool. Standard image viewers handle the sRGB PNG output already.

## Resolution

- **The image:** `SpectralImage` (`common/SpectralImage.h`), a `Float8` per pixel, lane k the bin [380 + 50 k, 430 +
  50 k) nm. `RaytraceParameters::spectralOutput` (off by default) makes the run allocate it beside the image
  (`RaytraceOutput::spectralImage`; null otherwise, also after a run that had one). `traceFirstRound` adds each
  sub-sample's spectrum times its share of the pixel (`ssAvg`, as `PixelRays::samplePixel` adds its colour),
  `refinePixel` takes the rounds' sub-samples into the mean as it does the colour's. The spectra are the radiances
  the colours come from, before `spectrumToXYZ`: a flat spectrum of 1 has luminance 1.
- **Denoising:** the a-trous passes filter the spectra with the colours' weights (`ATrousDenoiser::denoise`'s
  `spectra`: each pass's taps and weights a second time, over the 8 bins; pixels without a surface keep theirs), and
  the outlier limit of previews scales a limited pixel's spectra as its colour. The spectra stay the denoised image's.
- **The file:** OpenEXR in the spectral layout of Fichet, Pacanowski and Wilkie ("An OpenEXR Layout for Spectral
  Images", JCGT 10(3), 2021; `saveSpectralEXR`, `SpectralImage::saveAsEXR`): channels `S0.405nm` to `S0.755nm` (the
  bins by their middles; the layout's default filter, a gate between the neighbours' middles, is exactly the 50 nm
  bin), the render's sRGB-linear R, G and B beside them (which the layout encourages), the attributes
  `spectralLayoutVersion` "1.0" and `emissiveUnits` "W.m^-2.sr^-1", 32-bit floats (the reference reader takes no
  others), ZIP. The layout converts a spectrum by the integrals of S times the CIE functions (no normalization), so
  the bins are saved per the integral of y-bar over 380 to 780 nm (106.86 nm): a flat spectrum then gives the
  renderer's luminance. `saveEXR` and `saveSpectralEXR` share the writer.
- **The option:** `--save-spectral=<file>.exr` saves the first image's spectra besides `ray-traced.png`.
- **The UI** (asked for after the first version, which kept the spectra only for `--save-spectral`): a fourth display
  mode, the spectral image (`DisplayMode`: E or the Config panel's combo), shows the bins' colours as a spectral
  OpenEXR reader would (`SpectralImage::colours`, `spectral::makeBinnedXYZContext`: each bin constant over its 50 nm),
  exposed and tone-mapped as the image. Every render of the UI keeps its spectra and the UI keeps all four outputs of
  the last render (image, timing map, depth map, spectra: `RaytracerUI::renderedImage` ...), so a change of the
  display mode repaints the window with the mode's output without rendering again (before, E and the combo requested
  a preview). Save As saves what the mode shows (`RaytracerUI::saveShownOutput`): the image and the maps as before,
  the spectral image as a spectral OpenEXR file only (one filter, 32-bit floats; other extensions refused), each at
  the render's own resolution. A fast preview rendered `min(512, width) x min(512, height)`, 512 x 512 for any larger
  window, whose aspect ratio the camera takes: its image was distorted, and Save As saved it so. It now takes the
  window's aspect ratio within 512 x 512 (`previewResolution`: 512 x 384 for a 1024 x 768 window); the check renders'
  hidden window is 512 x 512, so they stay byte-identical.

### Acceptance

- Loading: `save_exr_test.cpp` reads the file back with tinyexr (the channels, their names and order, the
  attributes, the compression, the bins per 106.86, the rows' order, R, G and B). The renders' files read with the
  OpenEXR Python bindings (3.5) as eight float32 planes of 512 x 512 named `S0.405nm` to `S0.755nm`, beside R, G and
  B, with both attributes.
- The bins' colours (each bin's integral of the CIE 1931 functions, as the layout converts) against the image's
  (`Raytracer_test.cpp`, `binningError`):
    - A flat spectrum keeps its luminance exactly and its chromaticity within 0.002 (a flat background: xy 0.00008; a
      light of a flat table on white surfaces with diffuse rays, 2 x 2 sub-samples and adaptive rounds: xy at most
      0.001, the mean 0.00005, Y 0).
    - A saturated colour differs by the binning: the renderer weighs each sub-sample's wavelengths by the CIE functions
      there, the bins by the functions' mean over 50 nm. A red of (0.9, 0.05, 0.05), whose sigmoid reflectance rises
      across 580 to 630 nm where y-bar falls, comes out brighter: in a red and blue scene with diffuse rays and rounds
      the mean colour's luminance +12.7 % and its chromaticity 0.020 off (pixels up to 32 % and 0.048, the blue's,
      whose luminance is low); a denoised preview of a red panel +7.1 % and 0.024. This is the error of the bins, not
      of their sums: the flat cases, through the same sums, match, and a model outside the renderer gives the same (the
      sigmoid spectrum fitted to the colour under D65 with the renderer's tables, 4000 heroes through both
      conversions: the red +7.4 % and 0.024, the blue (0.05, 0.05, 0.9) +15 % and 0.017, D65 itself -0.1 % and 0.002).
    - The renders' files (the OpenEXR bindings, the bins converted as the layout does against the file's R, G and B;
      the mean of the pixels brighter than 1 % of the brightest): Cornell box -1.1 % and 0.003 (a preview and a full
      render alike; pixels' ratios 0.94 to 1.01 between their 5th and 95th percentiles), Lighting +1.1 % and 0.005,
      Showcase -0.7 % and 0.002, the Lamps scene's full render -5.2 % and 0.013 (its lines: a line's light lies at its
      own wavelength's CMFs in the image, at its bin's mean in the file; pixels 0.74 to 1.04).

### Checks and cost

- The three check renders are byte-identical to the state before, with and without `--save-spectral` (Cornell box,
  Lighting, Showcase; the same ray counters and irradiance records): the spectra are a by-product of the sums.
- Without spectra (paired runs, one thread each on P-cores of their own, swapped every round, against a build of
  `6df7067`): the Cornell box's trace +0.6 % CPU time over 18 rounds (its first round +1.4 %, its denoising 1.00: a
  pointer test per sub-sample and per pixel), the Showcase's -0.9 % over 6: within the runs' scatter.
- With spectra (paired, 6 rounds each, against the same build without): the trace +0.0 % (Cornell box) and +0.3 %
  (Showcase), the denoising +12 and +8 % (its taps' weights a second time over 8 bins); on all cores the Showcase
  preview's denoising pass 42.4 ms against 37.4 (medians of 6 alternating runs each, +13 %), its render time the
  same within the runs' scatter. 8 MB for the image at 512 x 512 (32 bytes per pixel: 118 MB for a full render at
  2560 x 1440); the file 10.6 MB (ZIP, 32-bit floats). Since the spectral display mode the UI pays this for every
  render; the check renders stay byte-identical with it.

## Key files

- `sources/raytracing/include/raytracing/common/save_exr.h`, `sources/raytracing/src/raytracing/common/save_exr.cpp`
  — channels beyond RGB
- `sources/raytracing/include/raytracing/RaytraceOutput.h`, `RaytraceConfiguration.h` — the spectral image beside
  `image`, `depthMap`, `timingMap`
- `sources/raytracing/src/raytracing/Raytracer.cpp` — the bins accumulated where the sub-samples' spectra go to XYZ
- `sources/raytracerui/src/main.cpp` — the option beside `--save-hdr`
- `sources/raytracing/include/raytracing/common/SpectralImage.h`, `src/raytracing/common/SpectralImage.cpp` — the
  bins per pixel
- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` — the spectra filtered with the colours' weights
- `sources/raytracerui/src/RaytracerUI.cpp`, `include/DisplayMode.h` — the outputs kept, the display modes, Save As
  by the mode, the first image's spectra saved
- `tests/raytracerui.native-test/src/RaytracerUI_test.cpp` — the modes switched without a render, Save As by the mode
  at the output's resolution
- `sources/raytracerui/src/preview_resolution.cpp` (and its test) — a fast preview's size by the window's aspect ratio
- `tests/raytracing.native-test/src/raytracing/common/save_exr_test.cpp`, `ATrousDenoiser_test.cpp`,
  `Raytracer_test.cpp` — the file, the denoising, the binning error
