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

## Key files

- `sources/raytracing/include/raytracing/common/save_exr.h`, `sources/raytracing/src/raytracing/common/save_exr.cpp`
  — channels beyond RGB
- `sources/raytracing/include/raytracing/RaytraceOutput.h`, `RaytraceConfiguration.h` — the spectral image beside
  `image`, `depthMap`, `timingMap`
- `sources/raytracing/src/raytracing/Raytracer.cpp` — the bins accumulated where the sub-samples' spectra go to XYZ
- `sources/raytracerui/src/main.cpp` — the option beside `--save-hdr`
