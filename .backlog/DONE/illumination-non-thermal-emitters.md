# Non-thermal emitter SPDs (done parts)

Carved out of `.backlog/illumination-non-thermal-emitters.md`. The irradiance records' shift of narrow bands in
previews, the previews' bias of lines and the full renders' first-round colour of lines stay open there.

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
the Lamps scene's render, its convex hull of the caps' 64 points 41 to 42 % and that hull's sort alone 24 to 25 %.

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

## Commits

- `20e96ea` feat: lamps light in their own spectra: the CIE's fluorescent, high pressure and LED illuminants, sodium,
  mercury and neon lines, narrow bands and lasers
- `5cc5722` fix: thermal lights normalized over 400 wavelengths 1 nm apart, not one hero's 8 (a D65 light was 1.25 %
  dim)
