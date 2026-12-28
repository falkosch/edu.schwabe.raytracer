# Packed textures: 8-bit images in smaller formats than four floats

## Motivation

Every image that `Resources` loads becomes an `HDRImage`: four floats, 16 bytes per texel, with its mip levels 21.3 MB
per 1k image, although most of the files are 8-bit PNG, JPEG or PPM images with three channels or one. Kept as bytes
(4 per texel, decoded in the lookup) they take a quarter. The benefit is memory and loading time; the render time stays
what it is (Findings).

Decided on 2026-12-25: the textures stay floats for now. Worth doing when scenes get 2k or 4k textures, or when memory
runs short: the Interior scene with 4k images takes 9.7 GB as floats and 2.7 GB as bytes, and its render starts after
3.9 s instead of 1.4.

## Findings

Measured with prototypes in `HDRImage.cpp` that aren't in the repository (i9-14900KF, DDR5-4000, MSVC, previews of
512 x 512 with the texture filtering on, if nothing else is said). The bytes: R, G, B and a spare one in rows, decoded
by a table of 256 floats per coding (sRGB, linear) with two `Float8` gathers per bilinear lookup. The full image's
texels are exactly the floats' (without the texture filtering, Materials, Shading, Forms and Interior render
byte-identical); its mip levels are rounded to 8 bits.

### Memory and loading

Whole runs with all threads, both builds in turn (8 rounds for Interior, 10 for the others); render times as the ratio
of the bytes' to the floats' with its standard error:

| Scene     | Images | Peak of private bytes | Until the render starts | Render time     |
|-----------|--------|-----------------------|-------------------------|-----------------|
| Interior  | 28     | 935 to 488 MB         | 1.25 to 1.14 s          | 1.023 +- 0.015  |
| Shading   | 5      | 243 to 208 MB         | 0.13 s for both         | 1.033 +- 0.020  |
| Materials | 2      | 222 to 206 MB         | 0.08 s for both         | 1.021 +- 0.029  |
| Forms     | 2      | 231 to 214 MB         | 0.10 to 0.09 s          | 0.987 +- 0.016  |

The Interior scene's 28 images: converted from their bitmaps in 20 ms for 125, their mip levels built in 27 ms for 37.

### Very large textures

The images enlarged as they are loaded, each texel repeated n x n times; render times against the 1k floats' of the same
round (8 rounds):

| Interior scene | Render time             | Until the render starts | Peak of private bytes |
|----------------|-------------------------|-------------------------|-----------------------|
| 1k, floats     | 3.26 s                  | 1.24 s                  | 0.92 GB               |
| 1k, bytes      | 1.008 +- 0.008          | 1.14 s                  | 0.48 GB               |
| 4k, floats     | 1.026 +- 0.017          | 3.85 s                  | 9.68 GB               |
| 4k, bytes      | 1.007 +- 0.005          | 1.44 s                  | 2.67 GB               |

Without the texture filtering, where every lookup reads the full image, the four are within 0.5 % of each other (errors
of 1.2 to 1.8 %). Materials, Forms and Shading with images eight times as wide (up to 8192 texels): 1.006 to 1.040 as
floats, 1.007 to 1.032 as bytes (errors of 1.4 to 5.8 %).

### Why the render time doesn't change

- **Few lookups:** the Interior scene's preview takes 21.3 M bilinear lookups in 3.3 s, which touch 2.03 cache lines
  each as floats and 1.54 as bytes: at most 0.8 and 0.6 GB/s if every line came from memory, whose peak is about
  64 GB/s. Its full render (with the preview before it, 60 s) takes 350 M, at most 0.7 GB/s.
- **The decoding** is as small: about 10 ns more per lookup at random places (30 to 40 ns, below), 0.2 s of the
  preview's 113 s of CPU time.
- **The image's size doesn't matter:** the mip levels are picked by the rays' footprints, so the pixels decide what is
  read. With 4k images the preview takes the same lookups in the same levels as with 1k ones: 1 % in the level 1024
  texels wide, 4 % in 512, 58 % in those of 8 and less, none in 2048 and 4096. In the full render 1 % are in 2048, 5 %
  in 1024. Larger images and close-ups weren't measured: they read finer levels.
- Every lookup done twice took 0.997 (Interior, +- 0.012), 1.032 (Shading), 1.011 (Materials) and 1.014 (Forms) of the
  render time: about what any faster lookup could gain at most.

A benchmark of nothing but lookups shows what would count if they dominated. Four images of 8192 x 8192, millions of
lookups per second (the Interior scene needs 6):

| Layout          | Full image, bilinear: 1 thread | 32 threads | A 512 pixel view's levels, trilinear: 1 thread | 32 threads |
|-----------------|--------------------------------|------------|------------------------------------------------|------------|
| Floats, rows    | 23.4                           | 235        | 24.4                                           | 328        |
| Floats, quads   | 19.1                           | 211        | 22.6                                           | 380        |
| Bytes, rows     | 17.8                           | 186        | 26.6                                           | 482        |
| Bytes, 4 x 4    | 18.8                           | 190        | 28.6                                           | 433        |

### The texels' order: keep the rows

Texels grouped for the cache, so that an anisotropic footprint across the rows doesn't fetch a line per row, gained
nothing. The images as floats are byte-identical in every order. Lookups alone in 24 images of 1k, one thread, ns per
filtered sample (medians of 6 runs):

| Layout                         | Floor, long axis along v | along u | at 45 degrees | Random, bilinear | trilinear | 6 trilinear |
|--------------------------------|--------------------------|---------|---------------|------------------|-----------|-------------|
| Floats, rows (now)             | 34.2                     | 39.6    | 42.0          | 30.2             | 49.3      | 201         |
| Floats, 2 x 2 quads            | 41.2                     | 50.4    | 44.3          | 33.8             | 55.6      | 206         |
| Floats, quads in pages of 4 KB | 48.8                     | 48.5    | 50.2          | 37.1             | 58.0      | 219         |
| Half floats, rows              | 40.4                     | 43.5    | 42.5          | 31.1             | 48.2      | 178         |
| Half floats, 4 x 2 in pages    | 54.8                     | 55.8    | 55.2          | 37.5             | 56.5      | 196         |
| Bytes, rows                    | 50.0                     | 53.4    | 52.5          | 39.7             | 48.5      | 193         |
| Bytes, 4 x 4 in pages          | 65.1                     | 65.0    | 64.1          | 37.1             | 53.2      | 186         |

Render times against the rows of floats (one thread each on a P-core, all variants at once and moved on by a core every
round, 7 rounds, standard errors of 0.010 to 0.017; the control is a copy of the same build):

| Scene     | Control | Quads | Quads in pages | Bytes, rows | Bytes, 4 x 4 in pages |
|-----------|---------|-------|----------------|-------------|-----------------------|
| Interior  | 0.996   | 1.002 | 0.996          | 1.003       | 0.998                 |
| Shading   | 1.000   | 1.004 | 1.002          | 0.995       | 0.984                 |
| Materials | 1.003   | 1.006 | 1.013          | 1.014       | 1.019                 |
| Forms     | 1.003   | 1.009 | 1.010          | 1.013       | 1.016                 |

A cache line holds 4 texels of floats: a bilinear lookup touches 2.25 lines on average in quads and 2.5 in rows, and the
quads' address takes more instructions. In bytes a line holds 16 (1.56 lines in 4 x 4 tiles, 2.13 in rows), and still
nothing shows in the renders.

### Image quality

Previews against the floats', the root mean square of the 8-bit values' differences: Shading 0.02, Materials 0.13, Forms
0.05, Interior 0.89, each mip level made from the rounded one before it. With each level rounded from the exact floats:
Shading 0.02, Materials 0.11, Interior 0.70.

## Scope

- **8-bit images as bytes in rows**, decoded in the lookup, by the coding they were loaded with (`getTexture` sRGB,
  `getLinearTexture` linear). HDR images (`.pfm`, `.hdr`, `.exr`) and the images the renderer writes stay floats.
- **The mip levels**: made from the exact means, not from rounded levels, and bytes too, or half floats (8 bytes per
  texel: the full image's 4 bytes and its levels' 2.7 instead of 1.3) if the rounding shows. To be decided by the
  renders.
- **Images read for one channel**: a byte per texel. The Interior scene's nine roughness images take 144 MB as floats
  (without mip levels), 36 MB with 4 bytes per texel, 9 MB with one. `HDRImageChannelShader` picks the channel, so the
  image kept has to be the channel's: `Resources` shares an image by its name between the channels that name it.
- **Where it belongs**: `HDRImage` is the textures' type and the render's output (`getData()`, `operator[]`, the files
  it writes). A texture type of its own, with a format, a coding and the mip levels, keeps the outputs plain;
  `CutoutMask` and `NormalMap` keep bytes of their own already (the Interior scene's 14 normal maps and its cutout mask
  57 MB) and sample them by `BilinearTexels`.
- **All builds**: the prototype was AVX2 in single precision, compiled with MSVC. AVX and SSE 4.2 have no gathers, and
  `high-precision` decodes to doubles (its texels take 32 bytes now).

Not in this item: block compression (BC1, BC7: half a byte and a byte per texel), which would bring the Interior scene's
4k images well below the 2.7 GB. It loses quality and needs an encoder at loading or files in that format; not
measured.

## Tests

- The full image's texels decode to exactly what `HDRImage(Bitmap)` gives, for both codings and all 256 values.
- `sampleBilinear` of a packed image is the floats' bit for bit; `sampleFiltered` within the levels' rounding.
- The mip levels keep the image's mean within half a step of the coding, also for odd sizes.
- An image read for one channel gives that channel's values.
- The three check renders, and Shading, Materials, Forms and Interior against the floats'; the Interior scene's peak
  memory, start and render time as above.

## Related backlog items

- `DONE/scene-textured-models.md`: the models whose images take the memory
- `DONE/rendering-texture-minification.md`: the mip levels and the lookups along a footprint
- `DONE/resources-cache-eviction.md`: what the resources hold, and for how long
- `DONE/geometry-mesh-memory-footprint.md`: the facets' memory

## Key files

- `sources/raytracing/src/raytracing/common/HDRImage.cpp` (`HDRImage(Bitmap)`, `buildMipLevels`,
  `Level::sampleBilinear`, `sampleFiltered`)
- `sources/raytracing/src/raytracing/scene/Resources.cpp` (`loadBitmap`, `getTexture`, `getLinearTexture`)
- `sources/raytracing/src/raytracing/shading/shaders/HDRImageShader.cpp`, `HDRImageChannelShader.cpp`,
  `EnvironmentShader.cpp`, `sources/raytracing/src/raytracing/shading/LightSurface.cpp`: who samples textures
