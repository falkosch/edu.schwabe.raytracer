# Non-thermal emitter SPDs

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped — `LightInfo` already dispatches over `EmitterKind`)
- **Blocks:** nothing

## Motivation

`EmitterKind` currently covers thermal emitters (`Blackbody`, `D65`, `IlluminantA`) plus the
generic `RGB` Smits fallback. Thermal emitters can only produce chromaticities on the
Planckian locus — they cannot represent saturated green, magenta, cyan, or purple light.
Real-world non-thermal sources cover those gaps:

- **Gas discharge** (sodium ~589nm orange, mercury 405/436/546/578nm violet-green mix,
  neon multiple red-orange lines) — line spectra
- **LEDs** — narrow-band gaussian emission around a peak wavelength (e.g. green LED ≈ 530nm);
  white ones a blue peak plus a broad phosphor band, or three narrow bands
- **Lasers** — single-wavelength monochromatic emission
- **Fluorescent** — broad phosphor SPD with characteristic peaks
- **Filtered illuminants** — broad source × absorption spectrum (D65 through a colored gel);
  spot lights have this already (`SpotLightGeometry::gel`), the other lights don't

Today the only ways to get a saturated green or magenta light are `EmitterKind::RGB`, which is
art-directed (a tint without spectral meaning), and a spot's gel. Adding physical non-thermal SPDs unlocks
spectrally-correct rendering of LEDs, sodium-vapor street lights, neon signs, laser pointers,
and stage lighting.

## Scope

Add new `EmitterKind` values and the corresponding SPD evaluators in
`sources/raytracing/include/raytracing/shading/spectral/`:

1. **`NarrowBand`** — gaussian SPD `exp(-((λ - peakλ)/σ)²)` parametrized by peak wavelength
   and bandwidth σ. Covers LEDs and (with very small σ) lasers. Single dispatch case.

2. **`LineSpectrum`** — sum of up to N delta-like gaussians at fixed wavelengths with
   per-line intensity weights. Covers sodium (one strong line), mercury (3-4 lines), neon
   (many lines, may need to cap N or split into multiple light entries). Data tables for
   common gas discharges (Hg, Na, Ne) compiled in.

3. **`Fluorescent`** — tabulated SPD for common phosphor mixes (CIE F2 cool-white,
   F7 daylight, F11 narrow-band tri-phosphor). Same lookup pattern as `D65`/`IlluminantA`.
   White LEDs the same way: the CIE's LED illuminants (CIE 015:2018, LED-B1 to B5 and the others).

4. **Filtered emission** — extend `LightInfo` so any spectral emitter can carry an optional
   RGB tint that is Smits-upsampled and multiplied in. Cheaper than a new `EmitterKind`;
   composes orthogonally. Example: filtered D65 = D65 × Smits(RGB tint). Shipped for spot lights
   (`SpotLightGeometry::gel`, `SpectralContext` multiplies the light's spectrum by the gel's
   reflectance spectrum): what is left is to move the gel to `LightInfo`, for every light.

5. **Lines between the wavelengths.** A sub-sample's context has 8 wavelengths 50 nm apart
   (`spectral::DELTA_LAMBDA`). Over a preview's 8 pixel contexts or a full render's 9 sub-samples
   they lie about 6 nm apart, in an undenoised image with one sub-sample 50 nm. A line of 1 nm falls
   between them in most pixels: noise, or no light at all. Three places to settle:
   - the light's spectrum: widen each line to the spacing of the samples (the mean of the SPD over
     the stratum, which keeps the line's energy and moves its colour little), or pick the hero
     wavelengths by the lights' spectra
   - the brightness: the factories normalize by 8 wavelengths 50 nm apart (`photopicLuminance` in
     `LightInfo.cpp`), where a line may weigh 0: integrate in fine steps, as
     `scenemodel::color_conversion` does

6. **The glowing objects' spectrum.** An area light's emitter object shows `emitterRadiance`, the
   light's colour in linear sRGB, upsampled as any RGB light: a metamer of a blackbody, hardly
   noticeable, but the wrong spectrum for lines (in a coloured mirror or through coloured glass)
   and clipped where the lamp's colour lies outside sRGB (sodium, lasers). It should take the
   light's own spectrum from the `SpectralContext`.

7. **Scene model, files and explorer** — a `ColorSpace` per kind (as `Blackbody`, `D65` and
   `IlluminantA` are: spectral, of luminance 1, so that a light takes the spectrum and everything
   else its colour), their values (peak and bandwidth, the lamp by name), `scene.schema.json`, the
   colour editor's list and swatch, the conversions between the spaces. A test scene of lamps
   (or more pools in the Lighting scene) over colour patches: the same patches under different
   lamps of one colour show the metamerism, which RGB lights can't.

`LightInfo` factory functions:

```cpp
static LightInfo led(Float peakWavelengthNm, Float bandwidthNm, Float brightness);
static LightInfo laser(Float wavelengthNm, Float brightness);
static LightInfo sodiumVapor(Float brightness);
static LightInfo mercuryVapor(Float brightness);
static LightInfo neonTube(Float brightness);
static LightInfo fluorescent(FluorescentKind kind, Float brightness);
```

All photopic-luminance-normalized like the existing factories: `brightness=X` produces
spectrum Y = X regardless of color.

### Resolution

#### Spectra by their integral

One emitter kind for all of them, `EmitterKind::Banded` (`LightInfo::banded(bands, brightness)`), instead of one kind
per family: the spectrum is a `spectral::CumulativeSpectrum`, its integral tabulated every 0.5 nm from 330 to 833.5 nm
(1008 values, 4 KB, a value built without allocating; shared between the lights by a `shared_ptr`). Its mean over a
band is two lookups per the band's width, 8 wavelengths at a time (`meanAt`). A line is a step of the integral, a
narrow band a steep slope: taken as the mean over the band each wavelength stands for, a line between the sampled
wavelengths keeps its light. The factories:

- `ofTable(first, step, values)`: linear between the values, 0 beyond them (the CIE's tables)
- `ofLines(lines)`: `SpectralLine`s, each a step at its wavelength
- `narrowBand(peak, width)`: a Gaussian of the full width at half maximum; width 0 is a line (a laser)

Each scales itself to luminance 1 (its mean in 1 nm steps against y-bar from 380 to 780 nm, `xyz()`), so a brightness
gives that luminance whatever the spectrum (item 5's third point, for these spectra).

`lampSpectrum(Lamp)` (`lamp_spectrum.h`, each built once) gives the 44 lamps of `spectral::Lamp`:

- Low pressure sodium, mercury and neon: lines of NIST's Atomic Spectra Database (air wavelengths from 360 to 830 nm,
  their relative intensities). Neon's 3p-3s lines alone: a sign's orange-red; all of its lines give a pink.
- The CIE's fluorescent (F1 to F12, FL3.1 to FL3.15), high pressure (HP1 to HP5) and LED illuminants (LED-B1 to B5,
  BH1, RGB1, V1, V2) of CIE 015:2018, from the CIE's data tables (CC BY-SA 4.0; DOIs 10.25039/CIE.DS.ukaymjdn,
  .f6rvvnev, .vgssnyfg), 5 nm steps.

#### Lines between the wavelengths

`SpectralContext::bandwidth`: each wavelength stands for its sub-sample's stratum, `DELTA_LAMBDA / subSamplesCount`
(`Raytracer::createSpectralContexts`). A full render's 9 sub-samples take 5.6 nm each: every pixel sees each line in
one sub-sample, exact. A preview's one sub-sample takes 50 nm: every pixel sees every line, with a small bias (the
CMFs at the wavelength, not at the line): sodium's x -0.017, a green laser 9 % darker (y 0.758 against 0.797).

Rejected: the pixel contexts' strata (6.25 nm in previews). They lit one pixel in 8 at 8 times the light, and the
denoiser kept the dots (the Lamps scene's sodium and laser niches).

The irradiance records (item 5's second point): full renders interpolate their own contexts' records, exact. Previews
take the other pixel contexts' records shifted between their wavelengths 50 nm apart (`shiftWavelengths`), which
moves a narrow band's colour. Measured in the Lamps preview, records on against off, each niche's mean from a PFM:

| Niche     | Records on (x, y) | Records off (x, y) |
|-----------|-------------------|--------------------|
| LED 530   | 0.2015, 0.7226    | 0.1936, 0.7399     |
| Laser 532 | 0.1939, 0.7401    | 0.1875, 0.7562     |
| Sodium    | 0.5508, 0.4476    | 0.5545, 0.4440     |

The other niches agree within 0.003, luminance within 2 %. Left open (the item).

#### The glowing objects

`Raytracer::trace`: a glowing object of a light that isn't RGB shows `SpectralContext::emittanceOf(light)` (its
spectrum through its gel), per its cross-section for a sphere light, not the RGB colour of its emittance channel
upsampled: lines in mirrors and through coloured glass, and colours outside sRGB (sodium, lasers) unclipped.

#### The gel on every light

`LightInfo::gel` replaces `SpotLightGeometry::gel`: `SpectralContext::emittanceOf` multiplies any light's spectrum by
the gel's reflectance spectrum, its glowing object's too. The scene model's `LightModel::gel` replaces `SpotModel::gel`
(the scene files had `"gel"` at the light's level already); `gelTransmission` (linear sRGB within [0, 1]) dims the
emitters' radiance, and `spotAxisBrightness` takes it.

#### Scene model, files, explorer, schema

- `ColorSpace::Lamp` (`Color::lamp`) and `ColorSpace::NarrowBand` (values: peak and width in nm), spectral as the
  thermal spaces: a light takes the spectrum, everything else the colour. `compileLight` makes them `banded` lights.
- Conversions: `lampXYZ`, `nearestLamp` (nearest chromaticity in CIE 1960 uv). Into a narrow band, the hue first: per
  width, the peak by bisection of the hue (16 steps), then the width by bisection of the distance from white; a width
  whose band can't reach the hue (2e-3 rad) counts as too wide. From 550 nm on the spectral locus is nearly straight,
  so orange and red bands stay saturated (at least 0.27 from D65): such a colour gets the widest band of its hue.
- Files: `{"lamp": "F11"}`, `{"band": {"peak": nm, "width": nm}}` (width 0 left out), `"gel"` on every light type.
  The schema has both colours and the gel per type.
- Explorer: the colour's space combo lists Lamp (a combo by the CIE's names and types, with its xy and, near the
  Planckian locus, its correlated colour temperature) and Narrow band (peak and width, every valid value); the gel
  rows for every light (`gelRows`), not in the spot's filter rows.

#### The Lamps scene

`data/scenes/lamps.json` (`lamps` in the catalog): a cabinet of 4 x 3 niches, each lit by a tube light under its top
over the same eight sRGB patches: whites of about 4000 K (a blackbody, F2, F11, LED-B3: the patches change between
them), sodium, HP1, mercury, neon, a 530 nm LED of 20 nm, a 532 nm laser, LED-RGB1 and 3200 K through a blue gel.
Black background, no ambient light: the diffuse rays give the interreflection. The preview takes 1.3 s.

#### Review fixes

An inline review of the change found nine points; all fixed (2026-12-10):

- The reader took no `"gel"` on sphere and box lights, which the schema has: `scene_json.cpp`'s keys.
- `narrowBandOf`: a colour paler than every band of its hue got 200 nm, the bisection's middle; it gets the widest
  band (400 nm).
- The bands nearest the ends of the visible range reach them (`CumulativeSpectrum::meanAt`), so a pixel's bands tile
  380 to 780 nm. Centered, a line near either end lit only the pixels whose band reached it (half of them at 381 nm),
  and one beyond 780 nm leaked into the last band. A line in an end band weighs 50 nm per that band's width (25 to
  75 nm): 1.10 on average at the very ends, part of the previews' bias that stays open.
- The firefly clamp weighs a ray's spectrum per wavelength (`SpectralContext::clampWeights`, `spectral::limitPeak`'s
  weighed overload): where a banded light's radiance per its luminance exceeds white light's (D65), its lane counts
  less, so that a line is limited as white light of its luminance is. With a single scale per context (the ratio of
  the narrow bands' peak to the 50 nm one), the white niches' rays were limited less too. Without banded lights the
  weights are 1 and the images byte-identical. Luminance lost to the clamp (4 against 0) in the Lamps scene, the
  niches' means (whites about 3.1 to 3.4, lines 0.7 to 1.0):

  | Y lost       | Whites, before | Whites, now    | Lines, before | Lines, now     |
  |--------------|----------------|----------------|---------------|----------------|
  | Preview      | 0.074 to 0.078 | 0.027 to 0.056 | 0.10 to 0.21  | 0.045 to 0.069 |
  | Full render  | 0.087 to 0.133 | 0.048 to 0.084 | 0.13 to 0.31  | 0.049 to 0.096 |

  The weights are the context's, so a white's ray whose peak lies in a line's lane is limited a little less (the
  blackbody's niche lost 0.056 against 0.078 in the preview).
- Adaptive sampling with lines (`SubSampleSpread::pairedError`): in a full render a line lights one sub-sample of
  nine, so a line-lit pixel's sub-samples spread by its strata, and the error of their own spread asked for every
  round. With a line in one sub-sample (`SpectralContext::lineConcentration`), a pixel's error pairs its sub-samples
  with those of the pixel two columns on, at the same wavelengths. Lamps full render at the default clamp, the same
  build with either estimator, noise per niche from two seeds:

  |                           | Own spread      | Paired          | No adaptive sampling |
  |---------------------------|-----------------|-----------------|----------------------|
  | Adaptive pass, CPU        | 371 s           | 217 s           |                      |
  | Primary rays              | 5.33 M          | 4.14 M          | 2.36 M               |
  | Noise, white niches       | 0.44 to 0.77 %  | 0.46 to 0.76 %  | 0.50 to 0.94 %       |
  | Noise, Na, LED 530, laser | 6.4, 4.0, 6.9 % | 6.7, 4.8, 6.6 % | 9.2, 6.8, 9.2 %      |

  The noise's variance times the rays is 0.7 to 1.1 of the own spread's in most niches (F11 1.4; HP1 and mercury
  were dominated by single fireflies): as efficient, with 41 % less CPU in the adaptive pass; the full render takes
  22 s instead of 24.
- `Raytracer::trace` takes a glowing object's spectrum from the context's list (`SceneShader::lightIndexOf`, the scan
  `lightPointSampler` had), not per hit; the explorer computes the lamps' readouts once.
- `lampSpectrum` allocates nothing (the spectra in a static array, a pointer that owns nothing), so `lampXYZ` and
  `nearestLamp` are `noexcept` rightly; `bandedXYZ`'s and `xyz()`'s divisions by selects.
- The glowing-object test's RGB half couldn't fail (a white channel): a red one, which the RGB light shows and the
  banded one doesn't.
- Docs: `compileSpot` no longer names the gel, `SpectralContext::bandwidth` is the sub-sample's stratum, the
  raytracing `CLAUDE.md`'s bandwidth per the sub-samples' count.

#### Not built as proposed

- No `led`, `laser`, `sodiumVapor`, ... factories or a `Fluorescent` kind: `banded` with `lampSpectrum` or
  `narrowBand` covers them all with one dispatch case.
- No `line_spectrum.h`, `narrow_band.h`, `fluorescent.h`: `CumulativeSpectrum.h`, `SpectralLine.h`, `Lamp.h`,
  `lamp_spectrum.h`.

## Lines in full renders, the thermal factories

From the open file's scope (1. Lines between the wavelengths):

   - the full renders' noise of lines: a line lights one of the 9 sub-samples per round, so a line-lit pixel has one
     sample of its light where a white-lit one has nine. In the Lamps scene the line niches' noise (two seeds, the
     default clamp, adaptive sampling) is 2.4 to 6.7 % of their luminance against the whites' 0.5 to 0.8 %, 3 to 5
     times as much in absolute terms. Sampling wavelengths by the lights' spectra as well (the lines' wavelengths as
     a strategy, weighed against the uniform hero wavelengths) would give every sub-sample the lines.
   - the thermal factories' brightness: `LightInfo::blackbody`, `d65` and `illuminantA` still normalize by 8
     wavelengths 50 nm apart (`photopicLuminance` in `LightInfo.cpp`). A D65 point light of brightness 3 (an
     intensity of 3 pi = 9.425) has a luminance of 9.307 averaged over the contexts: 1.25 % dim. Integrating in fine
     steps, as `CumulativeSpectrum::xyz()` does, changes every image with these lights.

### Resolution

#### Lines in three sub-samples

A full render's wavelengths stand for the band of three sub-samples' strata (`createSpectralContexts`' `LineStrata`:
16.7 nm; at most `DELTA_LAMBDA`, so previews keep 50 nm), so a line lights the three sub-samples whose wavelengths
lie within half a band of it, each with a third of what one sub-sample carried. The Lamps scene's full render, noise
per the niche's mean luminance (two seeds, the default clamp, adaptive sampling):

| Niche     | One stratum | Three strata |
|-----------|-------------|--------------|
| Sodium    | 6.65 %      | 3.94 %       |
| Mercury   | 6.84 %      | 2.65 %       |
| Laser 532 | 6.61 %      | 4.37 %       |
| LED 530   | 4.77 %      | 3.81 %       |
| Neon      | 2.74 %      | 2.46 %       |
| HP1       | 2.82 %      | 3.18 %       |
| F11       | 0.76 %      | 0.68 %       |
| 4000 K    | 0.46 %      | 0.50 %       |

The render takes as long (20 to 22 s). The wider bands shift a narrow band's colour a little more: the green LED's y
-0.005, the laser's x +0.002, sodium's x -0.001; white light doesn't change (the Cornell box, Lighting, Showcase and
the Lamps preview byte-identical). The user chose this over each sub-sample's own stratum. The first round's colour
of lines stays open.

#### Not built: wavelengths sampled by the lights' spectra

The proposal above, as a `WavelengthSampler`: each band divided by a distribution of half even, half the lights'
light (their spectra times x-bar + y-bar + z-bar, 100 cells of 0.5 nm), the strata at its quantiles, each lane weighed
by the width of its part, lamps by their mean over it, the XYZ by a constant normalization. The direct light was
exact over 9 sub-samples (a laser's, F2's, 4000 K and D65 within 4e-4 of their integrals), the line niches' noise 10
to 35 % lower (sodium 5.3 %, the laser 6.0 %). But one sub-sample's view of white light swung with its parts' widths
(y 0.28 to 0.49, Y 0.72 to 1.28; exact only over all nine), and a sub-sample keeps its place in the pixel: where a
pixel's sub-samples see different things (the glowing tubes' edges), its colour was off, the white niches' means y
-0.004 to -0.005 and Y +2 to 3 % (without the clamp and adaptive sampling too, and with direct light only). Two seeds
didn't show it as noise: both take the same strata. Removed.

#### The thermal factories' normalization

`photopicLuminance` (`LightInfo.cpp`) takes the mean over 50 hero wavelengths 1 nm apart, 400 wavelengths as
`CumulativeSpectrum::xyz()`, for blackbody, D65 and illuminant A. Lighting and Showcase change by at most one level
in 5 to 7 % of their pixels, the Cornell box (RGB lights) not at all.

#### Performance review

Both parts run per frame or per light, not per hit or sample. The build before them against the build after (median
of 9 alternating runs each for previews and 4 for full renders, CPU time of the `Pass trace` line): Cornell box 1.009,
Lighting 0.952, Showcase 0.980, Lamps 0.974; full renders: Lamps 0.965 (491 to 474 s CPU), Lighting 0.987; no
regression. A sampling profile (`/Z7`, `/DEBUG`; 20 previews each of Lamps, Cornell box, Lighting and Showcase, a
full render each of Lamps and Showcase) has the changed code under 0.2 % of the busy samples in every scene: the
contexts' set-up, the bands' means and the emitters' spectra not sampled at all, `limitPeak` 0.1 to 0.2 %,
`pairedError` 0.03 %. A thermal factory takes 0.72 microseconds (50 heroes instead of 1), once per compiled light.
The profile's largest item is older code: a tube light's outline (`SpotLightPatch::shapeOutline`) is 60 to 63 % of
the Lamps scene's render, its convex hull of the caps' 64 points 41 to 42 % and that hull's sort alone 24 to 25 %
(`.backlog/DONE/rendering-tube-light-outline.md`).

## Tests (done parts)

- LED at 530nm + bandwidth 20nm → spectrumToXYZ → xyzToDisplayRGB ≈ saturated green
- Sodium at 589nm with σ → 0 → near-monochromatic orange (matches the sodium-lamp
  acceptance criterion from the original unpolarized-spectral implementation)
- Mercury 4-line → green-tinged cool white, characteristic mercury chromaticity
- Photopic normalization: two emitters at different peak wavelengths but same `brightness`
  produce the same XYZ Y component
- A glowing object shows its light's spectrum, not its RGB colour

### Resolution

- `CumulativeSpectrum_test`: a line's mean is its power per the width, in one band where it falls between two
  wavelengths; the factories give luminance 1; an even table is 1 within its ends and 0 beyond; a band is half its
  peak at half its width, width 0 a line; a green LED of 20 nm is saturated; a line's colour over the contexts is its
  own (a full render's within 0.01 of the integral, the preview's bias pinned).
- `lamp_spectrum_test`: the lamps' chromaticities against the integral of their data (within 3e-3: sodium, mercury,
  neon, F2, F11, FL3.1, HP1, HP3, LED-B3, LED-RGB1), luminance 1, shared spectra.
- `LightInfo_test`: banded lights of one brightness are as bright (9 strata).
- `SpectralContext_test`: any light's gel filters its spectrum.
- `Raytracer_test`: a glowing object shows its light's band, an RGB light's emitter its channel's red; irradiance
  records keep a line's colour and brightness (a laser's bounce off a white plate, 16 sub-samples with their own
  records against diffuse rays).
- Review fixes: a preview pixel's bands tile the visible range (`CumulativeSpectrum_test`); the clamp's weights per
  lane, 1 without banded lights (`spectrum_test`, `SpectralContext_test`); the paired error leaves the strata out
  (`SubSampleSpread_test`); a pale colour gets the widest band; the files' gels on sphere and box lights.
- Scene model: `Color` and `LightModel` compare their new members; the conversions (luminance 1 and chromaticities,
  the nearest lamp, narrow bands keep hue and purity where a band can); the files' lamps, bands and gels, their
  errors; `compileLight` of lamps, bands and gels (kind, intensity, luminance over 9 strata, a gel per channel).
- The UI test draws the Lamps scene's lights and objects in the explorer.
- `LightInfo_test`: the thermal factories' luminance is 1 in the mean over 50 hero wavelengths 1 nm apart (`meanY`,
  within 1e-3), alike across kinds.

## Lines between the wavelengths: tents, the previews' records

From the open file's scope:

1. **Lines between the wavelengths.** A sub-sample's context has 8 wavelengths 50 nm apart
   (`spectral::DELTA_LAMBDA`). Over a preview's 8 pixel contexts or a full render's 9 sub-samples
   they lie about 6 nm apart, in an undenoised image with one sub-sample 50 nm. A line of 1 nm falls
   between them in most pixels: noise, or no light at all. Left to settle (the light's spectrum and the lamps'
   brightness are done):
   - the irradiance records: a hit of another context takes them by linear interpolation between
     their wavelengths (`spectral::shiftWavelengths`), which smears a line over 50 nm. Records store
     the irradiance spectrum, so a scene with line spectra needs records of its own context only, or
     another representation

     Full renders interpolate their own contexts' records (exact); previews take the other pixel contexts' records,
     shifted. Measured in the Lamps preview (`data/scenes/lamps.json`), records on against off, each niche's mean from
     a PFM:

     | Niche     | Records on (x, y) | Records off (x, y) |
     |-----------|-------------------|--------------------|
     | LED 530   | 0.2015, 0.7226    | 0.1936, 0.7399     |
     | Laser 532 | 0.1939, 0.7401    | 0.1875, 0.7562     |
     | Sodium    | 0.5508, 0.4476    | 0.5545, 0.4440     |

     The other niches agree within 0.003, luminance within 2 %.
   - the previews' lines: each wavelength stands for its sub-sample's band (`SpectralContext::bandwidth`), 50 nm in a
     preview, so a line lights every pixel, but at the colour matching functions of the wavelength, not of the line:
     the sodium D lines' x -0.017, a 532 nm laser 9 % darker (y 0.758 against 0.797). The pixel contexts' strata
     (6.25 nm) were exact on average but lit one pixel in 8, dots the denoiser kept. Full renders take 16.7 nm, a
     line in three of nine sub-samples (see their first round below).
     The bands nearest the range's ends reach them, 25 to 75 nm wide by the pixel's hero wavelength, and a line in one
     weighs 50 nm per that width: 1.10 on average at 380 and 780 nm.
   - the full renders' first round: its strata are the same in every pixel, so a full render sees a line at the
     wavelengths of the strata near it, not at its own. Over 9 sub-samples against the integral: a 532 nm laser's x
     +0.008 and y -0.007, the sodium D lines' x -0.006 and y +0.006 (each sub-sample's own stratum as its band: +0.006
     and -0.005); in the Lamps scene's full render, with the adaptive rounds' shifted strata, x +0.006 and -0.004.
     Strata shifted per pixel (as the previews' pixel contexts) would average it over neighbouring pixels, but take
     the records of other contexts, shifted (the first point).

   Sampling the strata by the lights' spectra (half even, half the lights' light, each lane weighed by its part of
   the band) is ruled out: one context's view of white light swung with its parts' widths (y 0.28 to 0.49), which
   stayed in the pixels whose sub-samples see different things, at edges (`DONE/illumination-non-thermal-emitters.md`).

From its tests:

- A line spectrum's colour and brightness in the mean over the pixel contexts, also where the
  irradiance records light the surface, against the integral in fine steps (done for full renders:
  `Raytracer_test`'s `irradianceRecordsKeepALinesColour`; previews' pixel contexts open)

### Resolution

#### Tents

Each wavelength stands for a tent instead of a box (`CumulativeSpectrum::meanAt`: the spectrum's mean weighted by
max(0, 1 - |lambda - w| / h) / h, the second difference of its double integral, three lookups 8 wavelengths at a
time; the spectrum mirrored at 380 and 780 nm, so a pixel's tents cover the range), two of the frame's strata wide to
either side (`createSpectralContexts`' `TentStrata`, at most `DELTA_LAMBDA`): a full render's half-width 11.1 nm, a
preview's 12.5. The tents of a lattice whose half-width is a whole number of its steps sum to the same everywhere and
reproduce it linearly, so every pixel gets all of a line's light, to first order at the line's own wavelength; a box
saw it at the mean of the strata it covered. Over the contexts against the integral in 1 nm steps
(`CumulativeSpectrum_test`, the item's model in Python):

| Contexts                          | Laser 532 (x, y, Y)    | Sodium (x, y)  |
|-----------------------------------|------------------------|----------------|
| Full render, boxes of 3 strata    | +0.008, -0.007         | -0.006, +0.006 |
| Full render, tents of 11.1 nm     | +0.003, -0.004, 0.986  | -0.001, +0.002 |
| Preview, boxes of 50 nm           | +0.013, -0.038, 0.909  | -0.017, +0.017 |
| Preview, tents of 12.5 nm         | +0.004, -0.005, 0.984  | -0.001, +0.002 |

A single line swept from 440 to 660 nm stays within 0.008 to 0.011 in x, 0.014 to 0.015 in y and 5 to 6 % in Y.
Tents of one stratum were closer (the laser +0.001, -0.0015) but leave a line in two strata; a preview's tents of
four strata (25 nm, the line in all eight pixel contexts) +0.014 and -0.021, a tent of 50 nm worse than the box. The
double integral is kept less the quadratic of the spectrum's mean over the visible range (`meanLevel`), so that an
even spectrum's second differences keep their digits in single precision (it was 1.00024 instead of 1).

#### The previews' records per pixel context

With the tents a line lies in about four of a preview's eight pixel contexts, and the records of the others, shifted
50 nm (`spectral::shiftWavelengths`), smeared it. Where a frame's contexts concentrate lines (`concentratesLines`)
and its sub-samples have pixel contexts, the irradiance cache keeps them apart (`IrradianceCache::separatesContexts`,
part of `fits`): a record traces its 256 rays at its sub-sample's eight contexts, a run of 32 of the sample sequence
each (a stride would put a context's points along a line), limits each context's rays against their own mean
(`RecordOutlierFactor`) with that context's clamp weights, and keeps the irradiance at each
(`RaytracerCache::recordingContexts`, `addLevel`'s `levelIrradiances`); a query takes its own context's, unshifted.
Full renders and scenes without lines keep one spectrum per record. `Raytracer_test`'s
`aPreviewsIrradianceRecordsKeepALinesColour` (a laser's bounce off a white plate in a denoised preview of one
sub-sample): records and diffuse rays within 0.005 of the line's xy, the records within 1 % of the rays' brightness;
with the shifted records x +0.014, y -0.021 and 5 % dark.

#### The Lamps scene

Each niche's mean from PFMs (without the tubes' edge rows: there the tubes' coverage decides, which a render of 49
sub-samples resolves finer than one of 9) against a full render of 49 sub-samples (`--super-sampling=7`, no clamp, no
adaptive rounds, no records; with records the same xy within 0.0005):

| Niche     | Reference      | Full render    | Full, before   | Preview        | Preview, before |
|-----------|----------------|----------------|----------------|----------------|-----------------|
| Sodium    | 0.5698, 0.4288 | 0.5695, 0.4292 | 0.5662, 0.4325 | 0.5691, 0.4294 | 0.5510, 0.4474  |
| HP1       | 0.5387, 0.4142 | 0.5382, 0.4149 | 0.5381, 0.4150 | 0.5362, 0.4149 | 0.5244, 0.4258  |
| Mercury   | 0.2388, 0.2408 | 0.2401, 0.2429 | 0.2355, 0.2389 | 0.2415, 0.2379 | 0.2514, 0.2517  |
| Neon      | 0.6020, 0.3953 | 0.6017, 0.3963 | 0.6005, 0.3973 | 0.6035, 0.3939 | 0.5934, 0.4030  |
| LED 530   | 0.1653, 0.7889 | 0.1697, 0.7834 | 0.1701, 0.7828 | 0.1705, 0.7822 | 0.2026, 0.7201  |
| Laser 532 | 0.1709, 0.7955 | 0.1730, 0.7923 | 0.1769, 0.7899 | 0.1771, 0.7864 | 0.1947, 0.7376  |
| F2        | 0.3818, 0.3800 | 0.3814, 0.3801 | 0.3814, 0.3802 | 0.3812, 0.3802 | 0.3817, 0.3885  |
| F11       | 0.3912, 0.3820 | 0.3913, 0.3819 | 0.3915, 0.3820 | 0.3917, 0.3807 | 0.3899, 0.3921  |
| LED-B3    | 0.3858, 0.3760 | 0.3862, 0.3774 | 0.3862, 0.3775 | 0.3860, 0.3772 | 0.3894, 0.3878  |

The renders in the default configuration (clamp, adaptive rounds, records). The full render's remaining offset of
the LED and the laser is the tents' second order (9 strata against 49 in the model: the laser +0.002, -0.003). Under
low pressure sodium the preview's patches are shades of orange, as in the full render; before, they had olive and red
hues. Previews of a lamp of one line are 5 to 6 % darker than the full render (the laser, sodium; before the laser 8
%, sodium 2.6 %): the denoiser on the pixel contexts' dither, open in the item.

Noise (two seeds, the RMS of the pixels' luminance difference over the root of 2, per the niche's luminance without
the tubes' rows; so higher than the table above, whose means included the bright tubes):

| Niche     | Preview | Preview, before | Full render | Full, before |
|-----------|---------|-----------------|-------------|--------------|
| Sodium    | 1.50 %  | 1.71 %          | 4.02 %      | 3.93 %       |
| HP1       | 1.96 %  | 1.94 %          | 3.15 %      | 3.22 %       |
| Mercury   | 1.24 %  | 1.63 %          | 2.50 %      | 2.69 %       |
| Neon      | 1.54 %  | 1.98 %          | 2.44 %      | 2.47 %       |
| LED 530   | 1.90 %  | 1.87 %          | 3.99 %      | 4.05 %       |
| Laser 532 | 2.07 %  | 1.53 %          | 4.65 %      | 4.67 %       |
| F11       | 1.40 %  | 1.98 %          | 2.27 %      | 2.20 %       |
| 4000 K    | 1.98 %  | 2.01 %          | 1.73 %      | 1.70 %       |

The Cornell box, Lighting and Showcase render byte-identical, with the same counters.

#### Performance review

The tents' means run per light and context, per frame; the records' contexts per record (8 limits of 32 rays instead
of one of 256) and per query (one sum instead of eight shifted ones). The build before against the build after, the
median of 9 alternating runs for previews and 5 for full renders, CPU time of the `Pass trace` line: Lamps 0.981,
Cornell box 1.010, Lighting 0.992, Showcase 1.002; the Lamps full render 0.998. The Lamps preview traces 3 % fewer
shadow rays (5.79 M against 5.98 M): a lamp of lines is dark in the contexts whose tents miss its lines. A sampling
profile (`/Z7`, `/DEBUG`; 10 previews each of Lamps and the Cornell box, a full render of Lamps) has the changed code
under 0.2 % of the Lamps renders' busy samples (`traceDiffuseReflection`'s own time, the records' limits, 0.08 and
0.11 %; `IrradianceCache::addLevel` 0.16 and 0.05 %; `interpolate` 0 and 0.14 %), in the Cornell box, whose records
keep one spectrum each as before, 0.5 %, 0.25 % and 1 %; the tents' means and the contexts' set-up not sampled.

## The denoiser's loss of light on the pixel contexts' dither

From the open file's scope:

1. **The denoiser and the pixel contexts' dither.** With tents a line lies in about four of a preview's eight pixel
   contexts (`DONE/illumination-non-thermal-emitters.md`): a lamp of one line lights about half the pixels, one in
   eight up to four times its mean. Undenoised, such a preview is exact within 1 to 2 % (a temporary build that kept
   the pixel contexts without the denoiser, the default clamp off: the Lamps scene's laser niche Y +1 % and xy 0.1737,
   0.7914 against a full render's 0.1731, 0.7924, sodium +2 %). The denoiser (`ATrousDenoiser`: SVGF's luminance
   weights, which don't keep the mean where neighbouring pixels differ this much, and grow stricter pass by pass as
   the variance shrinks) takes 6 to 7 % of their light and shifts their colour (the laser's x +0.0035 and y -0.005,
   mercury's y -0.004 against the undenoised preview), and narrow strips seen at grazing angles keep specks of the
   line's colours at the strata's wavelengths (the laser niche's right wall). Lamps of many lines (mercury, neon, the
   fluorescents) and bands lose about nothing. A wall lit by a line alone in `Raytracer_test` (16 x 16 and 48 x 48
   pixels, a directional and a sphere light, the denoised preview against 3 x 3 sub-samples) loses 0.2 to 0.5 %:
   the Lamps scene's niches (patches, corners, the falloff from the tube) show it, those test scenes don't.

   | Niche, Y      | Full render | Preview | Preview undenoised |
   |---------------|-------------|---------|--------------------|
   | Laser 532     | 0.7572      | 0.7190  | 0.7654             |
   | Sodium        | 0.9249      | 0.8748  | 0.9428             |
   | Mercury       | 0.8747      | 0.8765  | 0.8843             |
   | LED 530       | 0.7619      | 0.7736  | 0.7637             |

   (The clamp off, the niches without the tubes' edge rows.) The 50 nm boxes before had every context see the line,
   at its colour matching functions' value there: less dither, the laser 8 % dark by the boxes themselves.

From its tests:

- A denoised preview keeps a line's brightness and colour over the pixel contexts' dither, in a scene where the
  denoiser loses them now (the walls of `Raytracer_test` don't)

### Resolution

#### The cause

The luminance weights normalize per pixel. A pixel of a context whose tent holds the line is brighter than its
neighbours of the other contexts, and has fewer like it: its weights sum to less, so it takes a larger share of their
light than they take of its own, and the surface's mean drops towards the dim pixels' (a bilateral filter's pull to
the mode). The outlier limit isn't it: without it the laser niche keeps 0.7198 instead of 0.7190. A temporary test of
a 64 x 64 plane: random bright pixels (1.6 against 0.2, by a hash) lost 18 % at a share of 1/8 and 10 % at 1/4, at
1/2 they gained 0.8 %; the contexts' dither of a line in contexts 2 to 4 (1/2, 1, 1/2) lost 7.4 %.

#### Approaches

Lamps previews (the clamp off) against the undenoised preview (the temporary build); the noise of the default
previews between seeds 0 and 1 (of 255), and of the Cornell box; the line of `aBrightLineStays` (4 on 0.5):

| First pass compares                                      | Laser, sodium | Lamps noise | Cornell box noise | Line |
|----------------------------------------------------------|---------------|-------------|-------------------|------|
| the luminance (before)                                   | -6.1, -7.2 %  | 1.011       | 1.043             | 1.97 |
| the 3 x 3 same-surface mean, a third of the spread       | -1.7, -2.2 %  | 1.010       | 0.973             | 1.50 |
| pairs weighing each other alike, all passes              | -0.4, -0.2 %  | 1.218       | 1.383             | 2.54 |
| the luminance less its context's excess (chosen)         | -0.2, -0.1 %  | 1.043       | 1.043 (no lines)  | 2.03 |

- The 3 x 3 mean spread a line one pixel wide over three columns (1.37 beside it), and the random dither at a share
  of 1/8 lost 6 to 10 % still.
- Pairs alike: the weights symmetric in each pair (the smaller of the two pixels' spreads, normalized by the larger
  of their weight sums, the rest of the weight to the pixel itself), so each pass keeps every surface's light exactly
  (the contexts' dither and the random one at 1/2: +0.00 %; at 1/8 -3.6 % from the outlier limit alone). But single
  bright pixels stay where the luminance weights keep them apart, which the normalization per pixel takes into the
  surface: white specks on the Cornell box's wall, yellow ones in the Showcase's background, the dither as grain on
  the Lamps niches' patches (their noise 40 to 75 % higher). With the mean of the two spreads a line washed out (1.16
  to 1.38); the pixel itself taking the weight the luminance takes from its neighbours (normalized by the geometric
  weights alone) lost 3.6 % at a share of 1/4; either only in the first one or two passes, the later passes took the
  light again (-11 % at 1/8).
- The context's excess as a ratio of the means (the dither as a factor on the light) brightened sodium by 2.5 %: a
  context with almost no light makes the ratio noisy. A least weight of the context's neighbours (2 or 3) below which
  a pixel keeps its luminance lost light again (sodium -0.8 and -1.8 %) without less noise (1.042 and 1.053).

#### The change

`ATrousDenoiser::denoise(image, moments, contexts)`: where the pixel contexts dither a lamp's lines
(`Raytracer::Frame::lineContexts`: a sub-sample's pixel contexts where their tents hold lines, as
`IrradianceCache::separatesContexts`; 1 elsewhere), the first pass compares each pixel's compressed luminance less the
amount by which its context's pixels around it exceed all (`contextGuide`: the 7 x 7 pixels of its surface by the
guides' weights, without the pixel itself, the pixels' contexts gathered 8 at a time, the four sums in the lanes of one
vector); the later passes compare what it left. A line one pixel wide changes its context's mean around it as much as
all pixels', so it stays. `pixelContext` moved from `Raytracer.cpp` into `raytracing/pixel_context.h`, which both
take. The variance and the outlier limit stay as they were; frames without lines (the Cornell box, Lighting, Showcase)
are byte-identical.

#### Lamps

The niches' Y against the undenoised preview (the clamp off), seeds 0 and 1, and their xy (seed 0):

| Niche     | Undenoised Y | Before         | After          | xy undenoised  | xy before      | xy after       |
|-----------|--------------|----------------|----------------|----------------|----------------|----------------|
| bb 4000   | 0.9830       | -0.2, -0.3 %   | -0.0, -0.1 %   | 0.3917, 0.3790 | 0.3917, 0.3790 | 0.3917, 0.3790 |
| F2        | 0.9790       | -0.1, +0.0 %   | +0.0, +0.2 %   | 0.3817, 0.3808 | 0.3817, 0.3807 | 0.3817, 0.3809 |
| F11       | 0.9932       | +0.2, +0.1 %   | +0.5, +0.4 %   | 0.3908, 0.3825 | 0.3919, 0.3810 | 0.3905, 0.3826 |
| LED-B3    | 0.9894       | -0.3, -0.2 %   | -0.1, -0.1 %   | 0.3862, 0.3771 | 0.3862, 0.3771 | 0.3861, 0.3771 |
| Sodium    | 0.9428       | -7.2, -6.8 %   | -0.1, +0.1 %   | 0.5692, 0.4295 | 0.5690, 0.4295 | 0.5691, 0.4295 |
| HP1       | 0.9149       | +0.1, +0.2 %   | +0.1, +0.2 %   | 0.5377, 0.4152 | 0.5361, 0.4150 | 0.5366, 0.4146 |
| Mercury   | 0.8843       | -0.9, -0.9 %   | +0.0, -0.1 %   | 0.2392, 0.2421 | 0.2412, 0.2384 | 0.2407, 0.2428 |
| Neon      | 0.9440       | -1.5, -1.3 %   | +0.3, +0.4 %   | 0.6018, 0.3962 | 0.6039, 0.3936 | 0.6014, 0.3961 |
| LED 530   | 0.7637       | +1.3, +1.3 %   | +0.7, +0.7 %   | 0.1687, 0.7833 | 0.1688, 0.7832 | 0.1688, 0.7832 |
| Laser 532 | 0.7654       | -6.1, -6.0 %   | -0.2, -0.2 %   | 0.1737, 0.7914 | 0.1772, 0.7866 | 0.1769, 0.7872 |
| LED-RGB1  | 0.8060       | -0.1, -0.0 %   | +0.0, +0.1 %   | 0.4704, 0.4176 | 0.4696, 0.4182 | 0.4698, 0.4183 |
| Gel       | 0.1945       | -0.7, -0.6 %   | -0.5, -0.4 %   | 0.2847, 0.2907 | 0.2847, 0.2907 | 0.2848, 0.2907 |

Mercury's and neon's colour are back to the undenoised preview's; the laser's isn't (still open). The niches' noise
between the seeds is the same or less (HP1 1.24 against 1.13, neon 0.61 against 0.55, the others within 0.04); the
whole image's 1.043 against 1.011, on the narrow strips seen at grazing angles, where the 7 x 7 pixels of a surface
hold one or two of each context.

#### Performance

The guide is a pass over the 7 x 7 pixels as the variance's: the denoiser of a 512 x 512 surface 34 ms without it, 37
to 40 ms with it (best of 10, alternating, two runs: +9 and +20 %). In the Lamps preview the denoising pass took 31
to 45 ms either way and the render 19.3 to 20.5 s CPU either way (5 alternating rounds, `--pass-load`): under 1 %.
Frames without lines don't run it.

#### Tests

- `ATrousDenoiser_test`: `aDitherOfThePixelContextsKeepsItsLight` (the line in contexts 2 to 4: -7.4 % without the
  guide, -0.5 % with it, its spread a 300th), `aBrightLineStaysWhereThePixelContextsDither` (the line on a plain
  surface 2.03 of 4, on the dither 1.57; without the guide 1.63)
- `Raytracer_test`: `aDenoisedPreviewKeepsALinesLight` (a laser-lit white panel, 32 x 32 pixels: the preview -1.1 %
  against 4 x 4 sub-samples, without the guide -9.8 %)
- `pixel_context_test`: every 5 x 5 pixels take all 8 contexts, every 3 x 3 at least 6; a pixel's context lies within
  the count

Checks: the Cornell box, Lighting and Showcase previews byte-identical; the release and high-precision builds pass
the raytracing (1052), scenemodel (192) and raytracerui (41) tests.

## The denoiser's colour shift and the specks on narrow strips

1. **The denoiser and the pixel contexts' dither.** With tents a line lies in about four of a preview's eight pixel
   contexts (`DONE/illumination-non-thermal-emitters.md`): a lamp of one line lights about half the pixels, one in
   eight up to four times its mean. Undenoised, such a preview is exact within 1 to 2 % (a temporary build that kept
   the pixel contexts without the denoiser, the default clamp off: the Lamps scene's laser niche Y +1 % and xy 0.1737,
   0.7914 against a full render's 0.1731, 0.7924, sodium +2 %). The denoiser (`ATrousDenoiser`) shifts their colour
   (the laser's x +0.0035 and y -0.005 against the undenoised preview), and narrow strips seen at grazing angles keep
   specks of the line's colours at the strata's wavelengths (the laser niche's right wall). The Lamps scene's numbers
   here were measured with its former patches, the ColorChecker's sRGB values; they are the CIE's test colour samples
   now (`DONE/illumination-spectral-colours.md`), so niches measured anew differ by the patches too.

   Since the denoiser keeps the dither's light (`DONE/illumination-non-thermal-emitters.md`), the laser niche is
   0.1769, 0.7872 against the undenoised 0.1737, 0.7914 (0.1772, 0.7866 before), and without luminance weights at all
   0.1869, 0.7755; mercury's and neon's colour are back to the undenoised preview's. A uniformly lit panel keeps its
   colour in the denoiser (`Raytracer_test`'s `aDenoisedPreviewKeepsALinesLight`: the preview 0.1738, 0.7914, 4 x 4
   sub-samples 0.1714, 0.7948, the line 0.1708, 0.7956): the filter's mixing within the niche moves it, not the
   weights of the dither. The specks are where the 7 x 7 pixels of a surface hold one or two of each context; the
   whole image's noise between two seeds rose from 1.011 to 1.043 there.

### Tests

- A denoised preview keeps a line's colour over the pixel contexts' dither in a scene of patches and corners, as the
  laser niche (its brightness: `Raytracer_test`'s `aDenoisedPreviewKeepsALinesLight`)

### Resolution

#### The cause

Not the filter's mixing within the niche. With the niches beside it dark (their lamps at brightness 0), the laser
niche's denoised preview was 0.1734, 0.7916, as the undenoised one; in the whole scene 0.1806, 0.7820 (the CIE's test
colour samples as patches). The niches lie behind one back wall and one shelf per row, and the passes' taps, up to 32
pixels apart, reached over the partitions' fronts (7 pixels wide, 7 % of the depth in front of the wall) onto the
next niche's wall: its normal, depth and albedo the same, its luminance about the same (LED-RGB1 4.06, the laser
4.00), so that no weight stopped them. The specks were the same light: the strips beside the partitions are the
back wall (the camera stands in the middle partition's plane, the partitions' sides hardly show), whose pixels took
the other niche's colour where the luminance let them; with the neighbours dark they were clean.

#### Approaches

- The objects' pass indices: one back wall and one shelf per row span all niches.
- A colour term in the weights (Dammertz et al. compared colours, SVGF only the luminance): the first pass's pixels
  differ in hue by the pixel contexts' dither of lines, which such a term would keep, and it would take noise
  wherever the colour is noisier than the luminance. Not built.
- A tap only where the surface leads to it: built.

#### The change

`ATrousDenoiser::reaches`: per pixel how many pixels its surface goes on before and after it in its row and its
column (up to 32, the farthest tap), where two pixels next to each other are connected if their depths differ by at
most 64 times the smaller of their depth gradients along the step plus the depth tolerance (on a wall facing the
camera about 2 % of its depth; the smaller gradient, so that a pixel between two jumps doesn't join its neighbours
beyond them). Computed with the gradients, 8 rows or columns at a time in `Float8` lanes. A tap counts where one of
the two ways to it stays on the surface: first along the pixel's row and then along the tap's column, or first along
the column and then along the row; the pixel's reach towards the tap and the tap's back towards the pixel, two
gathers per 8 taps, in every window (the passes', the variance's and the contexts' guide's).

The factor, by the noise between two seeds (`--seed=0` and `1`) against the build before, and the Lamps niches:

| factor | Cornell box | Showcase | Lamps' niches |
|--------|-------------|----------|---------------|
| 4      | +10.5 %     | +9.5 %   | separate      |
| 16     | +3.7 %      | +5.4 %   | separate      |
| 64     | +1.6 %      | +3.4 %   | separate      |
| 256    | +0.1 %      | +1.7 %   | separate      |
| 1024   | 0.0 %       | +0.4 %   | mercury's and neon's take their neighbours' light |

A tolerance of 0.003 to 0.03 of the depth instead of 0.001 changed little. The noise rises inside glass and mirrors,
whose guides are the surfaces seen through them (the teapot, the mirror sphere, the diamond's facets): their depths
jump between their parts, and fewer taps count there. 64 keeps a margin of 4 to 16 from where the Lamps' partitions
stop separating.

#### Lamps

The preview's niches before and after: the laser 0.1806, 0.7820 to 0.1733, 0.7916; HP1 x 0.5271 to 0.5321; mercury
0.2393, 0.2360 to 0.2359, 0.2345; neon 0.5954, 0.3979 to 0.5984, 0.3995; the others within 0.001. The strips beside
the partitions keep their niche's colour. The whole image's noise between two seeds 0.723 % of its mean luminance
before, 0.699 after.

#### Performance

Paired runs (both builds at once, one thread each pinned to a P-core of its own, swapped every round, 6 rounds): the
Cornell box's denoising pass +11 % CPU time (standard error 3 %; the two gathers per 8 taps and the scans, about 30
ms of one thread per frame), its render +0.4 % (0.4 %); the Lamps scene's render +0.6 % (1.6 %), its denoising pass
the same (the CPU times' ticks of 16 ms blur it). The cost is the check itself; the ray counters stay the same.

#### Tests

- `ATrousDenoiser_test`: `surfacesBehindSomethingInFrontDontBleed` (one plane in two colours as bright as each other,
  a black strip 7 and 1 pixels wide in front of it between them: each side keeps its red within 0.02; without the
  reaches the red beside the wider strip 0.70 of 0.9)
- The test asked for above, a scene of patches and corners as the laser niche: the cause lies in the denoiser's taps
  over what stands in front of a surface, which the test builds in the guides; the Lamps scene's niches are measured
  above, `Raytracer_test`'s `aDenoisedPreviewKeepsALinesLight` stays as it was

Checks: the Cornell box, Lighting and Showcase previews as before but for the denoising (their ray counters and
irradiance records the same); the release and high-precision builds pass the raytracing (1064), scenemodel (224) and
raytracerui (44) tests.

## Commits

- `20e96ea` feat: lamps light in their own spectra: the CIE's fluorescent, high pressure and LED illuminants, sodium,
  mercury and neon lines, narrow bands and lasers
- `5cc5722` fix: thermal lights normalized over 400 wavelengths 1 nm apart, not one hero's 8 (a D65 light was 1.25 %
  dim)
- `18fc8ff` feat: a lamp's lines at their own colour in every pixel: each wavelength the mean over a tent two strata
  wide, the previews' irradiance records kept per pixel context
- `73471a2` fix: the denoiser keeps the light of a lamp's lines in previews: its first pass compares each pixel less
  its pixel context's excess around it (the Lamps scene's laser and sodium niches lost 6 and 7 %)
- `c88affb` fix: the denoiser's taps don't reach over what lies in front of a surface (the Lamps scene's niches took the
  light of the niches beside them: the laser's colour shift, specks beside the partitions)

## Out of scope

- Light source geometry. The emitter kind is independent of it: every light (point, sphere, box,
  directional, spot, disc, tube, photometric: `DONE/illumination-light-types.md`) takes its
  spectrum from `sampleEmitter`, so the new kinds work with all of them. Neon letters need mesh
  lights (`DONE/illumination-emissive-surfaces.md`).
- Time-varying SPDs (flicker, lightning, candle).
- Wavelength-dependent angular emission patterns.

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` — the luminance weights, the variance estimate, the
  contexts' guide (`contextGuide`)
- `sources/raytracing/src/raytracing/Raytracer.cpp` — the pixel contexts (`createSpectralContexts`, `lineContexts`)
- `sources/raytracing/src/raytracing/pixel_context.cpp` — `pixelContext`

## Related backlog items

- `DONE/illumination-light-types.md`: the light types and the spots' gels
- `DONE/illumination-emissive-surfaces.md`: mesh lights (neon letters)
- `DONE/rendering-preview-spectral-bias.md`: the pixel contexts' wavelengths
