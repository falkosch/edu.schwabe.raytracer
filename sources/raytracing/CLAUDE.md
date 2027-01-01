# Raytracing Library

Core rendering engine. Static library depending on `primitives`, `shading` and `vectorization`.

The measurements below name the scenes as they were called then: Lighting is Light Colors now, Shading is Textures,
Showcase is Studio, Lamps is Color Rendering; Procedural, a grid of 8000 marble spheres and boxes with 343 point
lights, became a city with 628 in a haze (where a measurement tells of that haze, it is the city); Outdoors and Clear
Sky, five objects under an image of a sky and under a physical one, became one scene, a terrace under the physical sky.

## Rendering pipeline

1. `Raytracer::trigger()` starts a render on the worker thread, with a copy of the camera as it is then
   (`RaytraceConfiguration::view`: the UI moves its own while the worker reads)
2. `Raytracer::trace()` runs the frame's passes one after the other (`Raytracer::Frame` holds what they share): the
   photons of the caustics (13), the irradiance records level by level, every pixel's first round, the further rounds
   of adaptive sampling, the denoising. The two pixel passes go over the image's tiles (`ImageTiles`: squares of
   `RaytraceParameters::tileSize` pixels per side, whatever the super-sampling), each tile to the next free thread
   (`schedule(dynamic, 1)`: their cost is uneven), in the order of a spiral from the image's center (`ImageTiles::spiralTile`), and with a fresh
   shadow cache (`RaytracerCache::resetShadowCache`), as the records in chunks (1 to 16, `MostRecordsPerChunk`, so that
   a level has at least `LeastRecordChunks`, whatever the number of threads; with 16 always, a preview's coarsest level
   kept half of 32 threads waiting): a tile traces the same way whichever thread takes it, so the counters don't depend
   on the scheduling. `PixelRays` interpolates the pixels' and subsamples' primary rays on the camera's planes, where
   they are traced, or through a lens (15). With `logPassLoad`, `PassLoad` logs how busy the threads were in each pass (a `Pass ...` line: the
   threads' busy times, the imbalance, the tail, the cores busy by CPU time). `RenderProgress`
   (`Raytracer::getProgress()`, one per run) tells a UI how far the run is while
   it runs: the pass, the share of its items done, and per tile how often it was rendered (counted after its pixels
   are written, so a reader that has seen the count may read the tile's pixels in the run's image). A newer request
   stops a render whose parameters say `cancellable` at its next tile or record: its observer doesn't get the
   unfinished image (other renders finish and are delivered, `RaytraceOutput::state` telling that a newer request
   waits). One that has taken longer than `cancellableAfter` seconds (0: never) is stopped like that too: a render
   that was expected to be quick and isn't. A render after a canceled one whose parameters say `centerFirst` renders a
   quarter of its tiles first (`ProtectedTilesShare`), so that requests in a row don't keep every render from showing
   anything. The photons (13) have a rule of their own (`Frame::causticsCancelled`): only a request that needs others
   stops them (`Raytracer::causticsRunId`), one that merely moves the camera lets them finish and takes them
   (`keepsCaustics`), as stopped again and again they would never be there; and a slow render's stop also before
   the protected tiles, which then come without caustics. `stop()` (the
   worker's stop token, `Frame::cancelled`) stops any render at its next tile or record, its protected tiles too,
   and nobody gets its image: the app closing doesn't wait for a full render
3. Primary rays are generated from `Camera` frustum parameters; each subsample gets a stratified
   `heroLambda` for hero-wavelength spectral sampling (Wilkie 2014), the strata dividing one wavelength step
   (`DELTA_LAMBDA`: a context's 8 wavelengths lie a step apart, so strata of the whole range would repeat the same 8
   wavelengths for 1, 2, 4 or 8 subsamples). With fewer subsamples than 8 in a denoised image, each subsample's
   stratum splits into 8 / n, and the pixels take them in turn (`pixelContext`: Roberts' R2 sequence over the pixels,
   every 5 x 5 pixels take all), since the same 8 wavelengths in every pixel are a fixed quadrature that shifts
   saturated colors (the Cornell box's red wall was +6 % in previews). Undenoised images (Whitted ray tracing,
   `denoise` off) keep that quadrature: their pixels' dither would show on saturated colors. It does show in the tiles
   of a slow preview, which the window has before the denoiser: they get it taken out (`evenPixelContexts`, into an
   image of their own, `Raytracer::shownTiles`, which the `RenderProgress` hands out; the denoiser and the finished
   image know nothing of it). Per frame, the
   raytracer builds one `SpectralContext` per subsample and pixel context (wavelengths, upsampling, the observer's or a
   sensor's weights (`signal`, see 14),
   ambient and light spectra; `createSpectralContexts`, the contexts by the threads, each on its own: one after the
   other they were most of a frame's set-up, 65 ms of the Procedural scene's 628 lights for 13 and 17 ms of
   Halloween's for 8, 2 to 3 ms of the check scenes' for 1.7 to 1.9; `--pass-load` logs it as `Frame set-up`; a frame that keeps the irradiance records keeps the contexts too,
   `Raytracer::keptContexts`, `Frame::contextsOf`: they depend on the scene, the sensor, the numbers of sub-samples and
   rounds and the fog's samples, not on the view, so a camera move's set-up is 0.01 to 0.02 ms, and any request without
   `keepIrradianceRecords`, work on the scene or a render stopped before its contexts were built starts them anew,
   `contextsOutdated`), and every `Raytrace` points to the context of its subsample and pixel. Each wavelength
   stands for a tent two of the frame's strata (its subsamples' and pixel contexts') wide to either side, at most
   `DELTA_LAMBDA` (`SpectralContext::bandwidth`, its half-width: a full render's 11.1 nm, a preview's 12.5): a lamp's
   spectrum is its mean weighted by the tent (`CumulativeSpectrum::meanAt`), so a line between the sampled
   wavelengths lights the strata whose wavelengths lie within the half-width of it, each by its distance. The tents of
   the strata's lattice sum to the same everywhere and reproduce it linearly, so every pixel sees all of a line's
   light, to first order at the line's own wavelength: a green laser's xy within 0.005 of its exact integral over a
   full render's nine subsamples or a preview's eight pixel contexts, sodium's within 0.002. In the Lamps scene's
   niches against a full render of 49 subsamples: a full render's within 0.003, but the green LED's and the laser's
   x +0.002 to +0.004 and y -0.003 to -0.006; a preview's within 0.003, but the laser's +0.006 and -0.009 and the
   LED's +0.005 and -0.007 (boxes of three subsamples' strata, which saw a line at their strata's mean, had the
   full render's laser at +0.006 and -0.006 and sodium at -0.004 and +0.004; a preview's 50 nm boxes the laser at
   +0.024 and -0.058, sodium at -0.019 and +0.019, its patches in hues that low pressure sodium doesn't show). The
   tents nearest the ends of the visible range take the spectrum mirrored there, so a pixel's tents cover it: a line
   near 380 or 780 nm lights each pixel, one beyond none. A line's light lies in about four of a full render's nine
   subsamples (`SpectralContext::lineConcentration`, how much higher a banded light's peak is than over 50 nm): with
   each subsample's own stratum (5.6 nm) it lay in one, and the Lamps scene's line niches had 1.1 to 2.6 times the
   noise (sodium 6.7 % of its luminance against 3.9, mercury 6.8 against 2.7, the laser 6.6 against 4.4; two
   seeds). In a preview it lies in about four of the eight pixel contexts: the denoiser evens that out on surfaces
   (the Lamps scene's niches 1.3 to 2.3 % noise, as with the 50 nm boxes; the laser's 2.1 against 1.5) and keeps
   its light and colour (its first pass compares the pixels without that dither, and its taps don't reach over what
   lies in front of a surface, see 10), but not on small round things, whose normals keep it from their neighbours:
   a pattern of pixels. For a sensor of one channel, which shows no hue that wider tents would shift, the pixel
   contexts' tents are a whole step wide, and a banded light's spectrum is scaled so that a white surface is as bright
   as the sensor sees the band (`calibrationOf`, `SpectralContext.cpp`): every pixel has all of the line's light, and
   nothing is dithered (the Night Yard's figure in the light of an 850 nm illuminator: a small ball's pixels up to 30 %
   off their neighbours, now 1.5 %)
4. KD-tree traversal finds nearest geometry intersection
5. `ObjectShader::shade()` evaluates 10 material channels (a film's thickness is `filmAt`'s, the normal
   `bendNormal`'s), upsamples
   RGB to `Spectrum` by Jakob and Hanika's sigmoid spectra (2019: S(c0 t^2 + c1 t + c2), t the wavelength over the
   visible range; `spectral::SigmoidTable`, three tables of 64^3 nodes by the largest channel, fitted to the renderer's
   own CMFs and D65 in 0.07 s on their first use, as the scene's materials are set or at the first render;
   `RGBUpsampling.h` with the context's `upsampling`): smooth, within [0, 1], every colour of sRGB its own under D65
   (through the renderer's sampling a CIE76 difference of 0.06 on average, 0.33 for 99 % of colours, at most 1.15 for
   saturated ones between nodes), greys flat without the tables. A colour that stays the same is prepared once, its
   coefficients and in w its spectrum's scale (`spectral::reflectanceColour`, `unboundedColour`, `colourSpectrum`; a
   grey the coefficients 0 times twice its value): a material's constant channels (`ObjectShader::PreparedChannels`, as
   the material is set) and the RGB background's colour, whose hits evaluate the sigmoid alone, bit for bit what their
   RGB gives (2 ns, the lookup 10). The reflectances (diffusion, reflectance, specular) within `[0, 1]` at every
   wavelength, white 1 (`SpectralContext::reflectanceFromRGB`, `spectral::rgbToReflectance`, channels clamped to [0,
   1]), the emittance as a light (`fromRGB`, as the RGB lights, backgrounds and the ambient light:
   `spectral::rgbToIlluminant`, the colour's spectrum under D65, so that white is D65 of luminance 1 and a light
   displays as its RGB), the absorption lengths through a transmittance (`absorptionLengthsFromRGB`: lengths don't mix
   across wavelengths as light does, so the colour that white light has after a reference distance, the sample's w or
   the largest length, is upsampled as a reflectance and gives the lengths back: white is clear and grey lengths stay
   what they are at every wavelength, 0 is opaque), the mean free paths of subsurface scattering without a bound
   (`meanFreePathsFromRGB`, `spectral::rgbToUnbounded`: as pbrt-v4, the colour per twice its largest channel upsampled
   and scaled back; lights above 1 alike; the subsurface channel may be missing: none), the translucency as a
   reflectance (may be missing too). A metalness (null in most materials: none) is glTF's: its share m of the
   diffusion's colour becomes F0, specular (1 - m) + diffusion m, and the diffusion keeps 1 - m of it (`metalnessAt`;
   `sampleDiffusion`, the denoiser's albedo, too), both per wavelength after the upsampling, so an image of it tells
   bare metal from paint and rust within one material. The diffusion, reflectance, specular, emittance and translucency
   may take a measured spectrum (`ObjectShader::ChannelSpectrum`: an index into the scene's colour spectra,
   `SceneShader::addColorSpectrum`, or `setColorSpectrum` for an index no material takes any more, each a
   `spectral::CumulativeSpectrum::measured`, whose means over its tents the `SpectralContext` keeps, `colorSpectra`):
   alone it is the channel (an emittance's is light already: the scene model registers D65 through it, or a lamp's, a
   narrow band's or a measured emission's spectrum at luminance 1, times `ChannelSpectrum::scale`, an emissive
   material's brightness), with other factors it multiplies their RGB upsampled (a branch per channel, which most
   channels skip); what takes RGB (the denoiser's albedo, `sampleDiffusion`) takes its colour under D65. A measured
   metal's specular channel is its F0 table, and its material's `edgeSpectrum` its reflectance at F82-tint's edge, a
   colour spectrum too (`SurfaceShading::specularEdge`, `edged`). A measured absorption colour (`transmittanceSpectrum`)
   is what white light has left after the distance in the transmittance's w: its lengths per wavelength by
   `SpectralContext::absorptionLengthsOf` (-distance / ln), for the camera's rays and the shadow rays alike
   (`ObjectShader::absorptionLengthsAt`); a measured scattering tint (`subsurfaceSpectrum`) times the distance in the
   subsurface channel's w is the mean free paths. Both keep the RGB lengths in the shaders, for what takes RGB
6. `SceneShader::sampleLighting()` computes per-light contributions in spectral domain (the diffuse irradiance,
   the highlights of a `shading::Lobe`, the hit's GGX reflection unless another is given, with the specular lobe's
   Fresnel, inverse-square falloff, shadow rays with caching). At the hits
   of diffuse rays (`Raytrace::diffuseBounce`), `manyLightSamples` (0 in the library) bounds the shadow rays to point
   lights: with more of them, systematic sampling picks that many by their unshadowed diffuse light, each picked light
   weighed by its picks per their expected number (unbiased; exact for the diffuse light without shadows). That
   weighs every light at every such hit: from `PointLightTree::MinLights` = 256 point lights on (those without a
   spot's cone) a tree over them picks instead (`PointLightTree`, in the `SpectralContext`: 8 wide, each child its
   lights' box as a sphere and their power, a leaf's children the lights; a pick descends by the power times the
   best cosine per the squared distance, a light's own unshadowed diffuse light, by the same stratified variable
   stretched at every level; a light takes its picks per their expected number; the lights the tree doesn't hold
   are all taken). Unbiased, no longer exact without shadows. Paired runs against the pass over all lights: 64
   lights 1.045 of the CPU time, 125 1.02, 343 0.85 (the Procedural scene 0.87), 2744 0.68 and 10648 0.62 in single
   runs, the noise between two seeds the same (Procedural 14.2 % for 14.0 %, undenoised); the primary hits, which
   take every light, are the rest. The plain
   point lights (no radius, no box, not directional, and spotlights with a point emitter behind a plain shutter: no
   tilt, lens or barn doors) come 8 lights at a time (`PointLightLanes`, in the `SpectralContext`: their positions
   component-wise and their emittance summed over the
   wavelengths): their directions, distances and cosines, the weights of the picks and the terms of their highlights
   in lanes, a spot's cone (its shutter, cosine and honeycomb) in blocks that hold one, their shadow rays one by one
   (`addPointLight`); the other lights go through `pointLightIncidence`.
   Shadow rays start from the curved surface that a coarse mesh's or lathe's smoothed normals tell of, not from its flat
   facet (`Raytracer`'s `asLit`, `Form::smoothPointAt`, Hanika 2021, "Hacking the Shadow Terminator"): a facet that
   faces away from a low sun lies in its own shadow while the normals still show light, which left dark triangles on
   hills. Half of his offset, which is exact on a sphere. Everything else stays at the hit, and so do the shadow rays
   where the surface is hollow. The three check scenes take as long as before, bare hills 8 % more CPU time (19 % more
   shadow rays: facets that lay in their own shadow need none)
7. `brdf::applyBRDF()` composites: Lambert's diffusion / pi, the highlights, the reflected and transmitted light
   (weighed by the specular lobe's Fresnel reflectance, `brdf::SpecularFresnel`, and what it leaves), Beer-Lambert
   absorption
8. Reflection/transmission rays are traced recursively up to `maxTraceDepth`; the `SpectralContext` propagates.
   Every ray a hit traces on (mirror and glossy reflection, refraction, a dispersed refraction's groups, diffuse rays,
   the entry points' and a far side's gathering) checks `maxTraceDepth` before it is spawned, and how many a hit
   spawns is at most a setting: `glossySamples` (glossy reflection, rough refraction), `diffuseSamples` (diffuse rays,
   a far side's gathering, the irradiance records' 16 times as many, at least 256), `subsurfaceSamples`,
   `dispersionRays`; the shadow rays `areaLightRays`, those of the points in the fog `fogSamples`. Keep it so for new
   kinds of rays, with a setting of their own
   where they sample another distribution. Depth and breadth alone still allow 16^31 rays: what ends a path is the
   visibility cutoff, so its tests take a share that is no number as below it (`belowCutoff`: `!(share >= cutoff)`;
   `share < cutoff` let NaN through, and `clamp` gives a NaN sample count its upper bound), and nothing may give a
   path more light than it brings (a reflectance above 1: then paths aren't cut either). A
   surface rougher than `brdf::MirrorRoughness` reflects up to `glossySamples` VNDF-sampled rays
   (`traceGlossyReflection`, fewer the less the reflection adds to the pixel); `Raytrace::seed` (pixel and subsample,
   `<shading/sampling.h>`) makes the sampling deterministic. `RaytraceBaseParameters::glossySamples` and
   `areaLightRays` cap the rays of this distribution ray tracing (default 16; the latter for sphere and box
   lights); 0 is Whitted ray tracing (mirror reflections, hard shadows). The seeds and sequence shifts hash in SIMD
   lanes (`deriveSeeds`, 8 at a time; `sequenceOffset2D`, once per hit; the sequence sums in 0.32 fixed point, so
   its points are the same in lanes and on every compiler), and the samples of a hit are computed 8 at a
   time in `Float8` lanes (`Float3x8`, the vectorization library's SoA type; `sequencePoints2D`,
   `brdf::VisibleNormalSampler`, `brdf::sampleLambert`, the
   area lights' `samplePoints` and the `Float8` overloads of the BRDF terms and `powerHeuristic`: directions, cosines,
   densities, masking and weights of the glossy, diffuse and shadow rays, the refractions of rough transmission),
   their rays traced one by one, with the angular part of each ray's Fresnel reflectance from its block
   (`SpecularFresnel::angularTerms`, `reflectanceOf`). A glossy ray that finds an emitter takes its terms from its
   block's lanes, and the light as the hit sees it once per hit (`SceneShader::lightPointSampler`). The
   subsamples of a pixel share one sample sequence (`Raytrace::strataSeed`, `stratum`, `stratifiedIndex`);
   `seedOffset` picks another sample pattern. Against
   fireflies, `glossyClamp` limits the radiance of one glossy ray (`spectral::limitPeak`, its spectrum weighed by the
   context's `clampWeights`: where a banded light peaks above white light of its luminance, so that a line is limited
   as that white is), and `regularizePaths` keeps
   `Raytrace::glossy` along mirror and refraction chains, so that the mirrors after a glossy or diffuse ray show no
   emitters (both biased, off by default in the library). The sample
   budgets shrink with `Raytrace::visibilityIndex` (divided among a glossy reflection's rays), the cutoffs of dim rays
   and lights read `Raytrace::importance` (not divided: each glossy ray estimates the whole reflection), so that more
   glossy rays don't darken the image. Both read a reflectance (the reflection's, the diffusion, the transmission) by
   its largest value weighed by how visible its wavelengths are (`SpectralContext::visibleMax`: the largest of the
   colour matching functions, each per its own peak; a flat spectrum's value): by its plain largest value, which a
   near grey's sigmoid spectrum reaches at the ends of the visible range, the Showcase took 6 % more CPU time. A ray
   reads it over the lanes it carries, per white light's value over them (`visibleMaxOf`: a dispersed group's own
   lanes): by all lanes' largest value, the groups inside a prism of Abbe number 1 reflected at full importance by a
   violet lane's total reflection, up to the trace depth (4.6 times the rays, a full render 50 s instead of 13). With
   shadow rays, the highlights of area lights on rough surfaces combine
   both strategies by multiple importance sampling (power heuristic, `power_heuristic.h`): the shadow rays' part is
   weighed in `SceneShader::sampleLighting` (it gets the hit's number of glossy rays), a glossy ray that hits an
   emitter (`Raytrace::weighsEmitters`) returns its light (`IlluminatedIntersection::emitterLight`,
   `ObjectShader::getEmittedLight`) and adds its weighed part to the highlight, unclamped. Both estimate the same
   light: `SceneShader::lightPointDensity` gives the glossy side the shadow rays' density, 0 where they don't sample
   the highlight (horizon, cutoff, seen from inside), and the light's radiance as they take it; a point off the
   light (an emitter moved away from it) is no light, and a lobe that doesn't reflect (F0 = 0, equal indices) has no
   highlight on either side. The shadow rays pass transmissive surfaces, so an emitter behind glass is theirs too:
   the rays that carry a glossy or diffuse ray on through such surfaces (its refractions, `Raytrace::lightShare`)
   take of an emitter what the ray's weight at the hit it left gives it (`LightShare::emitterWeight`: the density of
   the emitter's point as that hit sees it; the emittance times the weight comes back through the surfaces, as part
   of the reflection, which `glossyClamp` limits), nothing for a diffuse ray. Counted whole, as it was, a wall behind
   a clear pane was lit twice (`Raytracer_test`), the Cornell box around its glass teapot up to 4 % too bright and
   the Showcase's floor at its glass 6 %. Glass that bends the rays sends the light elsewhere: there the
   shadow rays take none, the rays that a bent refraction or a mirror carries on to an emitter neither, and the photons
   bring it (13). Without photons (`causticPhotons` 0) the shadow rays spread it as without the glass, and the light
   it focuses is lost (under a ball lens below a lamp 37 % less light than a reference by diffuse rays alone, 45 % more
   with both counted). Highlights, mirror and glossy reflections take one Fresnel reflectance
   (`brdf::SpecularFresnel`, built per hit in `Raytracer::trace`): Schlick's of the specular channel on an opaque
   surface, the indices' at a transmissive one, times the reflectance channel as the lobe's weight (at most 1); each
   glossy ray takes its microfacet's, and the VNDF samples' exact weight G2 / G1(V) (height-correlated, as the
   highlights). Highlights, glossy reflections and rough transmission compensate the multiple scattering between the
   microfacets that the single-scattering lobe loses (`SpecularFresnel::multipleScattering`, Turquin 2019). A rough
   dielectric whose refracted lobe is wider than a mirror's (|1 - eta| / 2
   times the reflected lobe's width) reflects and refracts through VNDF-sampled microfacet normals, each with its own
   Fresnel reflectance (`traceGlossyReflection`, `traceRoughTransmission`, Walter et al. 2007): a microfacet that
   reflects totally refracts nothing and reflects all, a masked direction counts as black. The refraction takes fewer
   rays than a reflection of that roughness; a narrower refracted lobe refracts as a mirror, both lobes with the smooth
   surface's Fresnel, as at the smooth surface's total reflection. Diffuse interreflection (`diffuseSamples`, 0 in the
   library): a diffuse hit gathers the light of other surfaces with up to that many rays of Lambert's distribution
   (`traceDiffuseReflection`, `brdf::sampleLambert`, fewer the less the diffuse reflection adds to the pixel, on a
   sequence of its own); pi times their mean radiance adds to the lights' irradiance, in place of the ambient light. One
   bounce: their hits (`Raytrace::diffuseBounce`, also along mirror and glossy rays after them) trace none and keep the
   ambient light, as the stand-in for the further bounces (Ward's ambient value). Diffuse rays are `Raytrace::glossy`
   (an area light's emitter adds nothing, its light is the shadow rays'), `glossyClamp` limits each. Irradiance
   caching (`irradianceCaching`, off in the library; Ward et al. 1988): before the pixels, `Raytracer::trace` records
   the irradiance of 16 times `diffuseSamples` rays, at least 256, each limited to 64 times their mean against rare
   bright paths (`RecordOutlierFactor`; at 16 times the surfaces that a small bright part of their view lights, the
   Space Station's panels by its patch of sunlight, were 11 to 15 % too dark against a render without records, now
   within 2.5 %: `.backlog/DONE/rendering-irradiance-ray-limit.md`) (`IrradianceRecord`, with the harmonic mean distance
   of the rays that hit as the radius, valid
   by at least 1.5 pixels, `minRadius`, and at most twice the grid, `maxRadius`) at the primary hits of each first-round
   subsample, on grids of 32 down to 4 pixels where the coarser grids' records don't cover the hit fully
   (`RaytracerCache::recording`); a level's rays see only the coarser levels' records, so the records don't depend on
   the threads. Each level clamps the radii by the neighbors' (`R_i <= (R_j + d) (1 + d / R_j)`, d their distance,
   after Krivanek et al. 2006; `clampedRadius`, 8 neighbors per step), so
   that a record in a seam, whose rays pass through the other surface, can't spread; the clamp takes the neighbors'
   own radii without these bounds (a fine grid's cap would shrink the coarser records it was placed between, and open
   holes that no level fills). The paper's `R_i <= R_j + d` is without the second factor, the share of the view that
   what the neighbor sees around it still fills from d away: records in gaps and beside frames, a few pixels of
   radius, shrank those of the open surfaces around them below what the grid of 4 pixels covers, whose pixels then
   traced their own rays. With it previews take 20 to 44 % less CPU time (six scenes, paired runs), full renders 20 %
   (Space Station) and 54 % (Cornell box), at less noise per pixel, and no light leaks past a thin wall; fewer records
   carry the light, so their own noise shows as soft spots on the Space Station's panels in previews (3 to 4 % there
   before, 6 to 8 % now), and as faint bands of up to 5 % on a ceiling beside its light. The factor's square left a halo
   of 16 % along a light's rim, and leaving out the neighbors behind a record's plane let light through beside the
   wall (`.backlog/DONE/rendering-irradiance-clamp.md`). Each subsample has records of its own, each record at one of
   the subsample's contexts (by a hash of its pixel). Diffuse hits of the same subsample interpolate the records valid
   there, those of its other
   contexts at their own wavelengths (`IrradianceCache`, `spectral::shiftWavelengths`: linear between the record's
   wavelengths, 50 nm apart; accuracy 0.1, the normals' term at half Ward's weight, so valid up to 16 degrees from a
   record's normal; weights `1 / eps - 1 / a`, one grid per level, whose cells keep their records' points, normals and
   radii component-wise so that a query tests 8 records at once, and which a query finds by an open-addressing table
   of the cells' keys per level, `Level::index` after every level): where their coverage (the weight sum times a)
   reaches 0.5 instead of tracing diffuse rays, below it blended with the rays by the coverage, so that no seam shows
   between the two. Where a preview's narrow tents hold a lamp's lines (`IrradianceCache::separatesContexts`: a
   context's `lineConcentration` above 1 and pixel contexts), shifted records would smear a line over 50 nm (a laser's
   light x +0.014 and y -0.021 off and 5 % dark in `Raytracer_test`) and light their surroundings in blotches: there
   each record keeps the irradiance at every context of its subsample, each from its share of the rays (32 of 256,
   traced at that context and limited against their own mean), and a query takes its own context's, unshifted. The
   records are the scene's, not the view's: a render whose request says
   `RaytraceParameters::keepIrradianceRecords` (nothing but the view changed since the request before: the UI's
   camera moves, field of view, window size, exposure and tile size in previews) adds to the records of the render before it (`Raytracer::irradianceRecords`) and traces
   new ones only where the levels' pixels aren't covered: 20 to 40 % less time per moved frame. Any request
   without it since (`recordsStale`: requests replace each other before they render; `recordsOutdated` until a render
   has got as far as records of its own, as one that is cancelled before leaves those of the scene before), work on the
   scene (`enqueueWork`), other contexts (another number of sub-samples) or more than `MaxKeptRecords` start anew, so a
   single render and every full render are what they were. The later records merge into the grids there are
   (`addLevel`'s `merge`: a grid whose cells are 1 to 4 times the record's validity, else a new one), so a query's
   cells don't grow with the frames, and the clamp takes the new records against all and the earlier against the new.
   A kept record keeps the radius of the view it was made in (at least 1.5 of that view's pixels): coarser than a
   new one where the camera has come closer.
   Adaptive sampling (`adaptiveRounds`, `adaptiveThreshold`, off in the library and for Whitted ray
   tracing), in two passes: every pixel of at least 2 x 2 subsamples takes its first round and keeps the spread of
   its display luminance (`SubSampleSpread`, the standard error of the mean); then each takes the further rounds that
   its neighbors' spread asks for (`AdaptiveRounds`: the root-mean-square of their errors, never its own, which would
   bias it dark where rare bright rays dominate), on the grid shifted by Roberts' R2 sequence, at hero wavelengths of
   their own (one set of `SpectralContext`s per round), continuing the pixel's sample sequence. Their diffuse hits take
   the first round's irradiance records, shifted to their wavelengths (`IrradianceCache::setContexts`'
   `laterContexts`), but where a lamp's lines would smear: there they trace diffuse rays. With a lamp's lines in
   a few subsamples (a context's `lineConcentration` above 1), a pixel's first-round error pairs its subsamples with
   those of the pixel two columns on in its tile row, at the same wavelengths (`SubSampleSpread::pairedError`; not a
   neighbour, so a pixel's own samples don't decide its rounds; tiles narrower than 4 pixels take the spread): the
   spread of its own subsamples, 0 but those with the line, would count the strata as noise
   Subsurface scattering (`subsurfaceSamples`, 0 in the library; `Raytracer::traceSubsurface`): a hit on a surface
   with mean free paths (`SurfaceShading::subsurface`) takes the lights' diffuse light not at the hit but at up to that
   many entry points around it, each weighed per wavelength by the reflectance profile at its distance
   (`brdf::BurleyProfile`, Christensen and Burley 2015) per the density it was picked with, over the weights' sum (a
   ratio estimator: the profile's share of the surface there is, so small and thin objects and edges keep their light,
   and an evenly lit surface has no noise). The points come from probe rays against the hit's object only (King et
   al. 2013): from a disk sampled by the mean of the wavelengths' profiles (its quantiles, `sampleRadii`: the
   wavelengths share the points without colour noise), along the shading normal (half) or one of two tangents (a
   quarter each), through the sphere of the profiles' reach; each of a ray's crossings is an entry point (picking one
   added its noise where one side is much brighter: a thin part with a lamp behind it); the axes weigh
   each other by the balance heuristic. Samples in fours (each axis its share, each with a sequence of its own), fewer
   the less the diffusion adds to the pixel. An entry point is lit as a hit seen along its normal
   (`sampleLighting`: what the specular lobe leaves at each light's direction is the Fresnel transmittance in; the
   diffuse coupling at the hit the one out). The indirect light is the entry points' too where the hit gathers
   any (see below), else the hit's own (the ambient light). The diffusion is the albedo of all the surface reflects,
   taken at the hit.
   Lambert's diffusion instead
   (the same light without the spread) at the hits of diffuse rays, where the surface adds less than one sample
   would, and with 0 samples. The profile assumes a flat, semi-infinite medium: no light through to a far side beyond
   its reach (16 widths). Where the hit gathers indirect light, its entry points do (the profile's and the walks'):
   from the irradiance records that cover them, and by one diffuse ray of their own for what the records don't cover
   (`gatherEntryIrradiance`: a far side, which the camera doesn't see, or no records at all), in place of the hit's
   own (`BRDFParameters::entryIndirect`, `entryCoverage`; the hit traces no diffuse rays of its own then).
   A random walk instead (`SubsurfaceMethod::RandomWalk`, per material; `Raytracer::traceSubsurfaceWalk`): from the
   hit into the object in a direction of Lambert's distribution, distances by the medium's extinction and turns by
   Henyey and Greenstein's phase function (`shading::RandomWalkMedium`, `HenyeyGreensteinLobe`, the medium's
   single-scattering albedo from the diffusion by van de Hulst's inversion, as Cycles), the 8 wavelengths sharing a
   walk, until it crosses the surface again: there the light entered, lit as the profile's entry points are. All
   orders of scattering, the single scattering too, for any shape: light passes through thin parts and to the far
   side (the BSSTDF). Also a ratio estimator (the walks' light over their throughputs' sum): an evenly lit object
   reflects its albedo without noise, what a thin part lets through it doesn't reflect, and walks given up take no
   light away (few are: long walks go through Russian roulette, `RandomWalkMedium::RouletteBounces`, so a nearly
   white medium keeps its albedo; one that leaves the medium's bounds, by a crossing lost to rounding, ends). After
   a surface that is none (another piece's of the medium) a walk goes on from just behind it: from the surface
   itself it would cross the coincident faces of two pieces in turn and get nowhere. The walks are guided (`shading::RandomWalk`,
   `DwivediGuide`): back to the surface, and where a probe ray along the normal finds the far side within
   `FarWalkDepth` = 7 diffusion lengths, half as many walks again, two of three (`FarWalkCycle`) to that side,
   weighed against the others: the light through the object with less noise (the Scattering scene's back-lit sphere:
   a deviation of 0.70 of the mean per pixel instead of 1.07, undenoised). More noise than the profile where the
   light is uneven, and 10 to 100 probe rays per walk instead of a few.
   A scattering group (`ObjectShader::setScatteringGroup`: touching or overlapping objects of one medium, which the
   scene model finds) shares its light: the profile's probe rays and the walks cross all its objects, and a crossing
   inside another of them is no surface (`insideAnother`: a face two pieces share, the part of one inside the
   other). A group's members name their object and which of its materials is the group's
   (`ObjectShader::ScatteringMember`, resolved by the scene model as it builds the group: no cast or search per
   crossing). An object has a group per material: its own and those its CSG form's operands name (the hit's,
   `FacetIntersection::material`). Within a CSG form the medium is the part of the hit's material
   (`Form::findMaterialSpans`: what the operands of that material build, without what any operand takes away;
   `ObjectGeometry::findMaterialCrossing`, `SceneObject`'s by those spans where its operands name materials): probe
   rays and walks cross that part's bounds, and where the part of another material begins inside the form
   (`within`) there is no entry point and a walk ends without light. A hit that doesn't lie on its material's part
   (a subtracted operand's material is its cut's surface only) takes the whole form (`mediumMaterialAt`).
   Thin translucency (`SurfaceShading::translucency`, the ninth channel; `Raytracer::traceTranslucency`): a diffuse
   transmission lobe, Lambert's on the far side. The far side is the surface's own back or, for a thin solid, where a
   ray along the normal leaves it; its lights as a hit seen along its normal, and where the hit gathers indirect
   light, diffuse rays into the far hemisphere (`gatherIrradiance`, which takes any `Lobe`; records where they cover
   the point). `applyBRDF` takes the translucency's share of that irradiance (`LightShading::translucent`) in place
   of the near side's. No scattering distance: for leaves, paper and lampshades, not for thick objects. A surface
   with a measured spectrum for either side (a leaf's reflectance and transmittance) has the colour spectrum of all
   that it sends on as its diffusion, and its translucency's spectrum is what passes: `ObjectShader::shade` divides
   that by the whole (`ObjectShader::Material::translucencyWhole`, a branch for such materials alone), both the
   means over the context's tents, so each side has exactly its measured share. A gloss over such a surface is the
   specular channel's, as on any surface: the diffuse base of both sides is coupled to it, and the far side's lights
   enter by what the lobe leaves (`entryIrradiance`). A white translucent plate with a gloss in a white surrounding
   is as bright as it (`Raytracer_test`, within 2 % at three roughnesses and shares).
   Milk glass is a transmissive surface with a diffusion and mean free paths: the diffusion takes its share of what
   the specular lobe lets pass and spreads it (profile or walk), the refraction the rest.
   Glass within glass (`RayMedia`, `Raytrace::media`; an ice cube in a drink, a liquid in its glass, a bubble in
   water): a ray that a surface refracts into an object knows the objects it is inside of, up to
   `RayMedia::Capacity` = 4 within each other, each a `RayMedium` with its index (per wavelength) and absorption
   lengths as its surface told where the ray entered. It sees the back faces of these objects alone and the front
   faces of all others (`RayCast::insideIds`, `SceneObject`'s `cullingFor`), so it enters what lies in its medium,
   and its reflections and diffuse rays stay in there (`Raytrace::within`). A hit's surface has its indices against
   the medium on its other side (`RayMedia::meet`, in `Raytracer::trace` before anything reads them: the one the ray
   is in where it enters an object, the one around where it leaves one), so glass in water refracts and reflects by
   the ratio of the two, a ball of its surrounding's index is no surface, and a bubble reflects totally at its rim.
   Behind an inner object the ray is in the outer one again, which absorbs along the refracted ray's way
   (`traceTransmission`'s `beyond` and `absorbing`). Objects that overlap without one being inside the other: the
   one entered last is the medium, and the other's exit within it is no surface (no priorities, Schmidt and Budge
   2002). A ray in air has no media (one branch per hit), and scenes without glass in glass render byte for byte as
   before. The camera's own medium is its primary rays' first (`ViewMedium::enter`, by the d line's index). A ray
   that doesn't cull faces (`cullingOrientation` 0) knows none and tells its side by the normal, as before. As
   before too: an object that isn't closed (a single sheet as a pane) has an inside without an end, and what a
   surface reflects back into a medium isn't absorbed on that way (only a refracted ray's way is). The shadow rays
   pass straight, as they do: the parts of an object's chord that lie in transmissive objects inside it are theirs
   (`SceneShader::findOpaqueInside`: their absorption there and their surfaces' Fresnel transmission by the two
   indices, in place of the outer object's absorption; one that bends the light blocks it, as in air, and the
   photons bring it; one within another in there counts as that one's medium). A shadow ray that starts inside an
   object (a stone in a pond) takes what lies between it and the surface as objects in air.
   Dispersion (`ObjectShader::Material::dispersion`, `spectral::Dispersion`): a dielectric's index per wavelength,
   n(lambda) = n_d + (n_d - 1) curve(lambda), n_d the index of its refraction eta (at the d line, 587.56 nm, so that a
   scene keeps its look). A named glass (`spectral::Glass`: SCHOTT's N-BK7, F2 and SF11, water by Daimon and Masumura,
   diamond by Peter) by its Sellmeier equation, the curve relative to its own n_d, so that another index keeps the
   glass's Abbe number; any other by Cauchy's two terms from an Abbe number (V = (n_d - 1) / (n_F - n_C)), which must
   keep every index from 380 to 780 nm above 0 (`keepsIndicesPositive`, by `indexRange`: the bounds on n_d that each
   law keeps from its curve at the ends of that range; `leastAbbeNumber(n_d)`, 0.22 for 1.5, and `indexRangeOf(V)`
   give Cauchy's either way): at a negative index the Fresnel reflectance exceeds 1, a path gains light at every
   reflection, and the visibility cutoff never ends it (an Abbe number of 0.1 at 1.5168 in the Dispersion scene never
   finished: up to 16 glossy rays at each of 31 levels). A hit outside the domain doesn't disperse (`ObjectShader::
   shade`), as the scene model's materials don't.
   `ObjectShader::shade` gives the hit's indices at the context's wavelengths (`SurfaceShading::refractionIndices`,
   `dispersive`). The Fresnel reflectance per wavelength (`SpecularFresnel::dispersiveInterface`: each lane by its own
   indices, reflecting totally where its index asks for it; the albedo tables and the samples' angular terms take the
   d line's). A mirror refraction (`traceDispersedTransmission`, option A of the backlog item): where the directions of
   the first and the last refracting lane lie more than a pixel's angle apart (the chord between them against
   `RaytracerCache::dispersionThreshold`, 2 tan(fov / 2) / height), the ray splits into as many groups of neighbouring
   lanes as the chord holds that angle (up to one per lane and `dispersionRays`, 8 in the library; 1 is one ray by the
   lanes' mean index: no rainbow), each refracted by its lanes' mean index and carrying its
   lanes on (`Raytrace::lanes`: a later interface splits only what it spreads apart, and total reflection counts only
   them); the groups share the transmission's visibility index and importance by their lanes' visibility, the one
   that sees the most takes the denoiser's guides, each lane takes its group's light and absorption. Below the
   threshold one ray by the lanes' mean index. The paths after a diffuse surface (`diffuseBounce`) refract by the d
   line's index. A rough interface (`traceRoughTransmission`) refracts each of its samples by one lane's index (the
   lanes the ray carries take the samples in turn, from one of the pixel's sample sequence on), and every lane takes
   each sample by its own density of the direction per the lanes' mean (the balance heuristic over the lanes'
   refractions, one strategy per sample: spectral multiple importance sampling, Wilkie et al. 2014;
   `GGXRefractionLobe::densities`), with its own microfacet's Fresnel reflectance (`SpecularFresnel::reflectanceAt`):
   the rays carry all their lanes on, as many as without dispersion. Behind a prism of SF11 of roughness 0.15 a white
   slit blurs into a band from bluish to reddish (x 0.30 to 0.33 across it), with a twentieth of the colour noise of a
   lane per ray (option B) and the spread that groups of lanes refracted by their mean index lost half to two thirds
   of; it takes 6 % more CPU time in full renders and 3 % in previews (each sample's 8 densities and Fresnel
   reflectances; 1.8 % more rays). The glossy reflection and the highlights take each wavelength's Fresnel
   reflectance at their microfacets too (`SpecularFresnel::angularTerms` keep a dispersive interface's cosines,
   `reflectanceOf` takes the indices per wavelength): a wavelength past its critical angle at a microfacet reflects
   all there. A ray all of whose lanes reflect totally at the smooth normal reflects as a mirror, as rough glass
   without dispersion does; while one of them refracts there, all pass the microfacets that let them through. (Each
   lane by the smooth normal's test instead, as a ray of that lane alone: the band behind the prism of SF11 as a
   render of a lane per ray, x 0.304 to 0.334, 2 % darker, but twice the colour noise, 0.084 of the luminance for
   0.040: a hard edge per wavelength where the microfacets give a soft one. Not built in.) Whitted renders refract
   rough interfaces as mirrors and disperse. The rainbow that a prism in a lamp's light
   throws on a wall is the photons' (13). The Cornell box with its teapot of SF11 takes 8 % more
   secondary rays and about 8 % more CPU time than with a plain one of the same n_d, of N-BK7 1.7 % more rays and no
   measurable time; the Dispersion scene, whose flint prism spreads the lanes over 9.5 degrees (8 groups at its first
   face), 29 % more CPU time in previews and 42 % in full renders (twice the secondary rays)
9. Output: `SpectralContext::signal.displayOf` (to the observer the spectrum's XYZ and from there linear sRGB, to a
   sensor its channels' colours, see 14) per pixel → HDRImage (sRGB-linear) +
   depth map + timing map + pass index map (`PassIndexMap`: the `ObjectGeometry::getPassIndex` of the
   object each pixel's middle subsample of the first round hits first, 0 for the background; `Raytrace::passIndex`
   points into it for that primary ray only), which the UI picks objects in. A render takes the buffers of one
   before that nobody holds any more (`Raytracer::outputSets`, `takeOutputBuffers`: as that render left them;
   sets of its resolution, up to 1024 x 1024 pixels), since new memory cost a preview of 512 x 512 4 ms per frame.
   The first round starts each pixel's sums at 0 where it writes them (`traceFirstRound`: the image, the spectra, the
   pass index, the denoiser's guide sums) and writes every pixel of the maps: a pass of zeros over the buffers
   before took 0.45 ms per frame. So a buffer holds a frame only where that frame's first round has been (a stopped
   render's is handed to nobody; `RenderProgress` counts the tiles a reader may read);
   the timing and depth maps are scaled to [0, 1] per channel after the trace unless the parameters say `rawMaps`
   (the UI, which scales the one it shows: 0.3 ms per frame; `HDRImage::normalizeEachChannel`,
   which maps a channel whose scale would be subnormal to 0: the depth map's fourth, a missed ray's reach, whose
   products took microcode assists, 2.3 ms per frame; `.backlog/DONE/rendering-frame-output-costs.md`). Where the
   parameters ask for it
   (`RaytraceParameters::spectralOutput`, off by default, on in the UI), the pixels' spectra too (`SpectralImage`,
   `Float8` per pixel, `RaytraceOutput::spectralImage`): each lane the mean of the sub-samples' wavelength of that
   lane, adaptive rounds included. A context's lane k lies in [380 + 50 k, 430 + 50 k) nm whatever its hero (the
   strata divide the first step), so the lanes are 8 bins of 50 nm; the denoiser filters them with the colours'
   weights. Converted as bins (each constant over its 50 nm), a flat spectrum gives the image's luminance exactly and
   its chromaticity within 0.002; a saturated colour's luminance comes out higher where its reflectance rises across a
   bin in which y-bar falls (a red of (0.9, 0.05, 0.05): +7 to +13 %, its chromaticity 0.02 off): the error of 50 nm
   bins, not of the sums.
   The Cornell box, Lighting and Showcase within 1.1 % and 0.005 on average, the Lamps scene's lines 5 % dark
10. Denoising (`denoise`, off in the library and for Whitted ray tracing): the primary rays leave their guides
    (`PixelFeatures` via `Raytrace::features`: the normal, albedo and path length of the first hit that isn't a
    smooth mirror or glass; the albedo is the diffusion's RGB, `ObjectShader::sampleDiffusion`, the same at every hero
    wavelength, or the light of the stars, moons and planets behind such glass), summed per pixel;
    `ATrousDenoiser` filters the image with them (edge-avoiding a-trous
    wavelets, Dammertz et al. 2010, with SVGF's edge-stopping weights, Schied et al. 2017; a pixel's taps are gathered
    and their weights computed 8 at a time, one `exp` per 8 taps; the weights' and the variance's sums in lanes, the
    colours' tap by tap into a sum per block, the variance's 3 x 3 Gaussian a separable prepass per pass,
    `smoothVariance`: 7 to 11 % less time for the pass on one thread, `.backlog/DONE/rendering-denoiser-tap-sums.md`;
    its buffers a workspace the raytracer keeps between the frames of one size, `ATrousDenoiser::Workspace`, as the
    frame's guide sums, `Raytracer::frameImages`: new memory per frame was a third of the pass, 35 ms for 22,
    `.backlog/DONE/rendering-frame-output-costs.md`;
    its passes over the rows scheduled dynamically, 4 rows
    at a time: the threads aren't alike, the efficiency cores and other processes', and with equal shares the pass took
    1.7 times as long). A tap counts only where the pixel's surface leads to it (`reaches`: how many pixels each
    pixel's surface goes on along its row and its column without a jump in depth of more than 64 times the smaller
    depth gradient of the two pixels, about 2 % of the depth on a wall facing the camera; one of the two ways, first
    along the row or first along the column, the pixel's reach and the tap's back): the passes' taps, up to 32 pixels
    apart, reached over what lies in front of a surface, and the Lamps scene's niches, behind one back wall, took the
    light of the niches beside them where these were about as bright (the laser's x +0.007 and y -0.010, and specks
    of the other niche's colour beside the partitions). Inside glass and mirrors, whose guides are the surfaces seen
    through them, fewer taps count: the Cornell box's noise between two seeds +1.6 %, the Showcase's +3.4 %; the
    denoiser takes about a tenth more time.
    The luminance weight
    compares against the variance of each pixel's mean from its subsamples, or with one subsample against the
    surrounding variance among pixels of the same surface. With one subsample, a pixel brighter than the mean of
    its surface around it (7 x 7) by more than 2.5 of its deviations is limited to that mean first, unless two
    pixels next to it are as bright (a line one pixel wide, a highlight's peak): a sample's rare bright path (a walk
    that found the lamp behind the object, a caustic path, a ray through rough glass that found a small source),
    which the luminance weight would keep as a speck. Its light above the mean stays: a layer of its own
    (`ATrousDenoiser::Layers::excess`), which the passes filter by the image's weights (their luminance is the
    image's, without that light, so a pixel's own brightness doesn't keep it where it is) and which is added to the
    image again: it spreads over its surface as the image's noise does, up to 62 pixels, so a highlight one pixel
    small becomes a faint glow. Dropped, as it was, a preview lost the light of
    what few of its pixels find: a white slit seen through a rough prism (roughness 0.15: its rays find the slit in
    about one pixel of 30) 85 % of it, and behind a prism of roughness 0.06, whose mirror exit splits the wavelengths
    into groups, the green groups' pixels, the brightest, the most: a purple band (y 0.225 for 0.339). Now 95 % and
    88 % stay, the band from blue over white to orange as the full render's (its y +0.008). The other scenes'
    previews look the same (their light up to +0.2 %, their noise between two seeds -3 % to 0 %: the limited
    pixels at their surface's mean, not at the limit); the denoiser takes 8 to 15 % more time, behind the rough
    prism, where every pixel has such light among its taps, a third. Variants that lost: the light above the limit
    spread over the 7 x 7 neighbours before the passes stood as squares, which the luminance weights kept (76 % of
    the light); the limit applied only to the luminance that the first pass compares left 59 % and specks; the
    layer filtered by weights without the luminance's kept 3 % more for twice the added time. Where the pixel
    contexts dither a lamp's lines (`Raytracer::Frame::lineContexts`: pixel contexts whose tents hold lines, as
    `IrradianceCache::separatesContexts`), the contexts that hold a line are brighter than the others on every
    surface it lights, and the fewer: compared as they are, the luminance weights keep their pixels apart, each
    takes more of the others' light than they take of its own, and the surface loses light (the Lamps scene's laser
    and sodium niches 6 and 7 % in previews, a laser-lit panel 10 %). The first pass compares each pixel's
    luminance less the amount by which its context's pixels around it exceed all (`contextGuide`: 7 x 7 of its
    surface, without the pixel itself; `pixelContext` gives the contexts); the later passes compare what it left.
    The niches then keep their light within 0.7 %, at the same noise, and a line one pixel wide its own (a mean of
    3 x 3 pixels as the first pass's luminance spread it over three columns). Filters that keep the light by their
    weights instead (each pair of pixels weighing each other alike, or the pixel itself taking the weight that the
    luminance takes from its neighbours) kept single bright pixels as specks, which these weights take into the
    surface (Cornell box 33 % more noise).
    9 to 20 % more time for the denoiser in those frames; others stay as they were.
    A pixel whose colour or spectrum is no number (a sample's NaN or infinity) counts as black, and the log warns of
    it (`Denoiser : n pixels are no numbers`): compared as it is, every weight against it was no number either, and
    the five passes spread one such pixel to a block of 125 x 125 of the image and its spectra. The denoiser takes
    the render's spectra and gives the filtered ones back (moved, not copied)

11. Texture filtering (`textureFiltering`, off in the library, on in the app): textures and the environment are the
    mean over what each ray stands for, not their value at its point, where minified textures alias (checker floors far
    away, small objects, curved mirrors). Each ray carries a `RayCone` (`shading/RayCone.h`; Amanatides 1984,
    Akenine-Moeller et al. 2021): its width and how much it grows per unit, from the sub-sample's part of the image
    (`PixelRays::coneOf`); a mirror or a refraction turns it by the surface's mean curvature; a sample of a glossy,
    diffuse or rough refraction lobe adds its share of the lobe's solid angle, 1 / (samples density) (Colbert and
    Krivanek 2007); a diffuse ray's hits count as flat (their curvature took the Showcase 3 % more CPU time, for cones
    that are wide already). At a hit whose material samples images (`ObjectShader::samplesImagesAt`: `Shader::samplesImage` of
    its channels), the cone's ellipse on the surface times the texture coordinates' gradients there
    (`SurfaceDifferentials`, `ObjectGeometry::differentialsAt`: per form in closed form, a mesh's per facet, a CSG form's
    its operand's, all through the object's and the texture's transforms) is `FacetIntersection::textureFootprint`,
    which the image shaders take. Cones rather than ray differentials (Igehy 1999): one curvature per hit instead of the
    normals' derivatives, the same in all directions around the ray (what a cylinder mirrors is filtered by the mean of
    its two curvatures). Not filtered: procedural noise, a transmittance where a shadow ray passes
    it, the images on lights and gobos, and the background where a ray shares it with an environment light's shadow rays
    (`Raytrace::lightShare`: its weight is for the light in its direction alone). A scene without any image
    (`SceneShader::samplesImages`, asked once per render) traces without cones, and a lobe's share is worked out only
    where a hit asks for the cone (`RayCone::angle`).
    Previews against a render of 8 x 8 sub-samples (the root mean square of the 8-bit values' differences): Forms 11.7
    to 6.3, Materials 11.7 to 8.5, Shading 12.9 to 5.5, its floor at the horizon 28.2 to 5.5; full renders 1.6 to 1.5,
    3.1 to 3.1 and 2.0 to 1.6. Paired runs: Showcase 1.5 %, Forms 2.1 %, Shading 3.4 % more CPU time in previews (a
    floor of grey instead of black squares takes diffuse rays everywhere: 9 % more rays), full renders the same within
    their noise.
    A mesh's normal maps are filtered as its textures are, but over half the footprint (`NormalMap::sampleFiltered`,
    mip levels of the mean normals as bytes; `ObjectGeometry::filterNormal` bends the hit's smooth normal by the mean in
    place of the map's normal at its point, `SceneIntersection::reflectAlong` turns the reflection along), not at the
    hits of diffuse rays: the means of the levels' texels reach over more than a footprint, and by all of it full
    renders lost detail. The variance of the normals that a mean leaves out isn't counted as roughness (Toksvig 2005,
    LEAN mapping 2010): it made no surface better and lacquered ones worse.
    A mesh's cutouts, leaves smaller than a pixel, let a part of a ray through: a ray with a width
    (`RayCast::width`, `takeWidth`: the primary rays and what smooth mirrors and glass send on of them; the samples of
    a lobe are many and take the mask at their point, as shadow rays do) hits a facet where its mask covers at least
    `Mesh::MinCoverage` = 2 % of the ray, the hit tells the share (`FacetIntersection::coverage`,
    `CutoutMask::coverage`: mip levels of the shares above the threshold, within a texel by the edge's distance), and
    `Raytracer::traceThroughCutouts` adds the hit's light by that share and goes on behind it with the rest, hit by hit
    in a loop, until a hit covers the ray whole or the rest doesn't count in the image (the last hit takes it then).
    Each ray behind a leaf is a secondary ray, the denoiser's guides are mixed by the same shares, the pass index is
    that of the hit where half of the ray is covered.
    The error of the pixels that the maps change, against 8 x 8 sub-samples (furniture with normal maps at 5 to 40 m,
    potted plants at 2 to 28 m): normal maps 5.2 to 4.2 in previews and 1.7 as before in full renders (2.0 and 1.4
    without the maps), cutouts 11.7 to 6.8 and 2.3 to 2.1 (2.2 and 1.5); the whole images 10.8 to 10.7 and 14.2 to
    11.9, the rest are the edges of the geometry. Paired runs: these scenes and the Interior scene take 1 to 3 % more
    time in previews and full renders, scenes without such maps are byte-identical and the same within their noise
    Noise has no mip levels: a material that takes it (`Shader::takesWidth`, `ObjectShader::takesWidthAt`: a
    `SolidNoiseShader`, the patches of a `LayeredShader`, a `BumpShader`'s samples; `Scene::samplesImages` asks for the
    cones, as for images) gets the diameter of the
    ray's ellipse on the surface (`FacetIntersection::width`, the mean of its two diameters: by the longer one the
    horizon lost what the shorter one still tells apart), and each octave fades to its mean as its features get as small
    as that. The slopes that fade aren't counted as roughness, as with normal maps: against 15 x 15 sub-samples (a far
    lake, stones, lacquer) that took the error from 13.0 to 15.7 in previews and from 7.2 to 12.2 in full renders, and
    the lake's horizon was too dark
12. Fog (`SceneShader::setFog`, `shading/fog/`; none by default, and then the images are byte-identical): up to
    `Fog::MaxVolumes` = 8 `FogVolume`s, everywhere, in a box, in an ellipsoid or in a form (`FogShape`), whose
    densities add up where they overlap. No fog is inside objects: everywhere is all the space they leave free. Each
    has a mean free path (`distance`), an albedo (RGB or one of the scene's colour spectra), Henyey and Greenstein's
    anisotropy, and optionally a density that falls exponentially with the height, a soft edge and wisps. Single
    scattering: every ray but one inside an object loses what the fog takes up to its hit and gains the light that the
    fog scatters towards it (`Raytracer::fogAlong`, `scatterInFog`, in `trace` and `traceThroughCutouts`); the shadow
    rays lose the fog's part too (`SceneShader::throughFog`). The ambient light stands in for the light scattered more
    than once: the albedo times (1 - transmittance) times its radiance
    - What a ray loses (`Fog::transmittance`, `transmittances` for 8 rays, `FogVolumeLanes`: a volume per lane): in
      closed form, with a height falloff too (Wenzel 2006). A soft edge or wisps multiply the depth by the mean of their
      density at 8 places of the ray, one per stratum of the closed form's depth (`unevenShares`): their middles for
      a soft edge alone, which is smooth (no noise), shifted by the ray's own numbers for wisps. The mean of 8 places
      scatters around the ray's own, and exp(-depth) of what scatters is too bright on average: half the depth's
      variance, by the places' spread, comes off again (`unevenSharesAt`). Within 0.6 % at the depths 1 and 2 (3.4 %
      without it at the depth 2 and 30 wisps along the ray, 14 % at 4). Ratio tracking (Novak et al. 2014) isn't
      biased, but would take all or twice the light from every twentieth ray through a fog of the depth 0.05
    - A form (`FogVolume::form`: any solid, `Form::isSolid`: CSG nodes and layers, closed meshes, the analytic forms, a
      plane's half-space) from -1 to 1 fills the volume as the box does, its half extents the form's scale. The lanes
      hold the box around it (`FogForm::boxOf`, everywhere for an infinite form), and only a ray that meets that asks
      the form for the parts of the ray inside it (`Form::findSpans`, again beyond a full list's `knownUntil`;
      `FogSpans`: up to `Capacity` = 32 parts, 8 at a time; those beyond are one with the last, at their mean density,
      so the ray loses what all of them take). The falloff and wisps work as in the other shapes
    - A form's soft edge (`FogVolume::formDepth`, a `FormDepth`): how deep a point lies in the form, per the deepest
      point's depth, as a table of 48^3 points over the form's box, by gathers. The forms don't tell a distance to
      their surface, so the table takes it from their spans: the ends of the spans along lines of all three axes, and
      each point the nearest of them that a jump flood finds. At most 20 ms per form, built by whoever sets the volume
      (the scene compiler keeps it while the form stays); details below a 48th of the form blur. The Fog Shapes scene
      takes 3 % more CPU time with soft edges
    - `WispNoise`: the wisps' noise as a periodic table of 64^3 (8 wisps per side, 3 octaves smoothed by cubic
      B-splines, mean 0), 8 points by 8 gathers, half a millisecond to build. The materials' noise generators, a point
      at a time, took a scene with a mist 200 s of CPU time for the table's 118 (103 without fog)
    - Samples (`fogSamples`, 8 in the library, fewer by `visibilityIndex`): each a point of the ray, a light and one
      shadow ray, picked together. A `FogRow` per light holds the part of the ray its light reaches (`FogLight::clip`:
      a spot's cone, a one-sided light's half-space) in 8 strata, each with about the light it brings unshadowed (with
      a beam's soft edge, `FogLight::sharesAt`); the samples lie at even distances over all the rows' light side by
      side. No stratum goes over a jump of the density: the ray's fog is cut into segments wherever a volume or a
      form's part begins or ends (`FogWay::segments`, up to 16), and with several of them a row has 16 strata, each
      lit segment at least one, the others by the light it brings. (A stratum half in a gap or in another fog was
      weighed by its middle: the samples on the other side of the jump were up to 20 times too bright, specks wherever
      fogs or a form's parts meet, in full renders too.) Within a segment the strata are even in what varies more over
      it: the light's falloff, then in the angle under which the light sees the ray (equi-angular, Kulla and Fajardo
      2012), or what the fog lets pass, then in the transmittance. A fog that thins out with the height ends for the
      samples where all but a thousandth of its depth lies before (a ray into the sky has no end). The light's point
      is one of 8 by what they bring (`LightFluence`, resampled importance sampling, Talbot et al. 2005): the factor
      is their mean, so only the shadow is noisy. All light types, with gobos, images, honeycombs, lenses, barn doors,
      profiles and mirrored hulls. `FogLight`'s power may be rough (a spot's within a factor of three, by
      `LightFluence_test`), but its bounds must not leave out a point the light reaches. What doesn't show in the pixel
      takes its samples as rarely (Russian roulette at half the visibility cutoff)
    - Where a light's strata go: a light of several parts (a neon sign's tubes, a ring, a long tube) has up to 8
      centers with their shares of the light (`LightParts`, clusters of points of its surface, once per light), and
      each stratum counts what all of them bring; by the middle alone the sign's own halo had twice the noise (3.1 to
      1.5 of 255 between two seeds). In a fog dense enough to shade itself (`FogWay::denseness`, by the volumes'
      `Fog::depthAcross`) they also count what the fog lets through on the way from the light
      (`Fog::smoothTransmittances`, without the wisps' noise): a dense fog's far side had 2.3 for 0.6. Not in thin
      fogs, where it costs and brings nothing
    - The environment in a room with portals: its directions are picked by the phase function, the environment and the
      portals, each point's share for the portals by how much of all directions they fill there
      (`EnvironmentPortals::seenShares`, `PortalView` for a point in the air), weighed by the mixture's density. A
      distant light's strata, the sun's, are cut at the shafts that come in through the portals (`PortalShafts`); those
      outside of them, which only a gap that isn't a portal could light, take few of its samples. A room in a haze with
      a window: 50 to 6 of 255 off a reference of many samples, undenoised, for 11 % more shadow rays
    - Glowing objects that are no lights (`SceneShader::setGlows`, `objectGlows`, `scene/object_glows.h`) have halos:
      form lights of their form and radiance that light the fog alone (surfaces find such objects by their diffuse
      rays), two for a disc, one that varies by its mean; none for planes and other endless forms. Where parts of a mesh
      or a CSG form glow (a dead tree's fungi), each glowing material has a light of its own, of the facets that name it
      (`formPart`, one-sided where they are part of a solid; `FormParts` shares them among plants of one form). The
      scene compiler sets them while there is fog. Their rows cost the most of
      the fog where there are many, so `FogLightLanes` first estimates 8 lights at a time what each brings at most, and
      a glow below a quarter of the visibility cutoff has no row (it comes in smoothly from there: no edge shows)
    - The fog's light on surfaces: a diffuse ray takes one sample, and rarely in thin fog (`DiffuseRaysShare` times the
      light that the fog could scatter, weighed by its reciprocal), of `DiffuseRaysLights` = 2 lights picked by that
      estimate (`LightPicks`, systematic sampling, unbiased; distant lights always). A surface beside a lit fog is
      brighter by it: the mean of Fog Shapes' 8-bit values 77 to 81. All lights and every ray took 37 and 68 % more CPU
      time (Halloween, Fog Shapes), for 6 and 14 % this way; fewer rays than the share 2 lost light to the records'
      limit of single bright rays
    - Fogs of many lights (`ManyLights` = 64 or more: a city's lamps): a row for each light took half of the Procedural
      scene's preview. A ray takes a row for each light that may show in its pixel (`FogLightLanes::brings` at least
      twice the glows' cutoff), and of the others, each too faint to be seen but together the glow over the city, some,
      by how much they bring (`ShownLights`: systematic sampling, dithered over the pixels by `PrimaryFog::pickShift`,
      as much brighter: unbiased). What is expected of these is a guess that doesn't depend on the picks
      (`FogLightLanes::expects`: the phase function's mean, what the fog lets through from where the ray passes the
      light), so that the light which the fog's filter divides by has no noise. A diffuse ray takes the lights it
      guesses to bring little in no more than about 4 rows in all (`LightPicks::LeastLights`; each in a tenth of the rays
      were 60). Before the glows' estimate their distances from the ray alone rule most of them out (`bringsAtMost`: no
      angles, the same images; in fogs of few lights too). The Procedural scene's preview takes half the CPU time (164
      to 202 s before, 86 to 100 s after, on a busy machine), with the same light (the means of the 8-bit values within
      0.03) and the same noise between two seeds (1.43, 1.46 and 1.17 of 255 for 1.40, 1.43 and 1.14). Fogs of fewer
      lights render as before, byte for byte (Halloween 1.1 % less CPU time, Fog Shapes the same, paired runs)
    - 0 samples, as in Whitted renders: an estimate without shadows and noise, the fastest setting. A ray does less
      than with one sample whatever the fog and its lights: no shadow ray, no point of a light but the distant ones'.
      The lights that shine from about their center in all directions (`FogLight::isEstimated`: points, spheres, whole
      boxes) take no row, `FogLightLanes::estimates` integrates 8 at a time over each segment, even in the angle: one
      point, two in the deepest segment, with the densities there and what the fog takes on the light's way. The others
      (spots, one-sided lights, those of several parts, profiles) bring what their rows say times what the fog takes on
      the way to their brightest stratum (`lightOfRows`), and those without a beam that are too faint to show a guess
      (`FogLightLanes::guesses`). Only the environment and the suns, whose light has no spectrum per brightness, are
      gathered at a point each, 8 in one call. So a beam has its cone, but not its gobo's, image's, honeycomb's or barn
      doors' pattern: `UnsampledFogLight` keeps, once per frame, the mean share and colour that these let through (up to
      70 microseconds per light, a mirrored pyramid 2 milliseconds) and gives a mirrored hull's light a cone.
      Against the integral the light of a lamp is within 6 % as a rule and 23 % at worst (a forward scattering mist),
      of 144 lamps within 9 % (`scatter_in_fog_test`, `FogLightLanes_test`, `LightFluence_test`). Two points in every
      segment were as slow as a sample in Fog Shapes, one in every segment made a lamp in a dense cloud 40 % too bright.
      With exact points for the lights that show, as before, 0 took up to 36 % longer than 1 (Halloween), and with all 8
      or 16 points for every light it was the slowest setting (the times: `.backlog/DONE/rendering-volumetric-fog.md`)
    - `FogContext` (in the `SpectralContext`): the albedos per wavelength, the lights and the glows; `FogCache` (in the
      `RaytracerCache`): the rows' memory and a shadow cache of the fog's own
    - Denoised frames keep the primary rays' fog light apart (`PrimaryFog`, `Raytrace::fog`; `FogImage`): the
      denoiser's guides know nothing of the air before a surface, and would keep a beam's noise at every edge of the
      texture behind it. The samples' places take turns over the pixels (Roberts' R2 sequence), an a-trous filter of
      two passes evens the light out, and it is added after the denoiser. What is filtered is the light per the light
      that each pixel is expected to have (`FogScattering::expected`: the rows' sums and the ambient part, without
      shadows and wisps, so without noise): the outlines of fogs and beams are the expected light's and stay sharp,
      and the noise goes at them too, where a filter that stopped at them kept it. The expected light goes by
      wavelengths of its own (`FogContext`'s reference), as the pixels' differ: a lamp's line is in few of their
      contexts. It must not have an edge that the light doesn't have: a hard edge of a beam's bounds showed as a dark
      line. The taps go by the depth that the fog reaches to, and none counts whose expected light is three times the
      pixel's or a third
    - While the tiles of such a frame show (`RenderProgress`), its pixels hold the fog's unfiltered light on top of the
      surfaces' (`FogImage::meanOf`, in `traceFirstRound` and `refinePixel`); `denoise` takes it out again before the
      denoiser. Without it the fog was dark and colourless until the frame was done
    - Against renders of 256 to 512 samples (the root mean square of 255): Fog Shapes' fogs 1.2 (4.4 with a filter that
      stopped at the outlines), fogs that overlap 1.1 (4.2); full renders of these 1.8 (2.5, with specks)
    - An unbounded fog without a falloff hides the background, a sky and its sun: they are infinitely far away. A
      shadow ray through glass loses the fog's part of its way in the air alone (`transmitShadowRay`)
    - Cost: Halloween with its haze, ground mist and steam 14 % more CPU time in previews (paired runs) and 17 % in a
      full render (the shadow rays' transmittance 8 % of a preview's samples, the scattering 7 %; 6 % more shadow rays),
      before the diffuse rays took the fog's light, dense fogs their own shadow into account and glowing objects had
      halos: these take 8 % more there and 23 % in Fog Shapes, whose fogs are dense. Scenes without fog 0.6 % more (0.6,
      0.6 and 0.8 % for Cornell box, Showcase and Lighting, standard errors 0.4 to 1.1): a pointer test per shadow ray
      and trace. Keep it out of line (`Fog::transmittance`, `Raytracer::passThroughFog` are `ARCH_NOINLINE`): inlined it
      took Lighting 2.5 to 3 %
13. Caustics (`causticPhotons`, 0 in the library: none; not in Whitted renders nor without a trace depth;
    `shading/caustics/`): the light of the lamps that glass and mirrors throw on diffuse surfaces, by photons (Jensen
    1996) traced before the irradiance records (`traceCaustics` into a `CausticMap`, which every `SpectralContext`
    points to). Only the paths light - glass or mirrors - diffuse surface; all else stays the shadow rays' and the
    diffuse rays'
    - Who has which light: `bendsLight(entry normal, exit normal, eta)` asks whether glass turns the light that crosses
      it by more than 0.02 (the sum of its two outer normals times |eta - 1|: a pane's cancel). The shadow rays, the
      photons and the rays that meet an emitter all ask it: light through a pane is the shadow rays' as before, light
      through a ball, a lens or a teapot, or off a mirror, the photons' (`Raytrace::causticPath`, `bent`: such a ray
      finds no emitter after a diffuse surface). A photon lands where it was bent or mirrored, or where the light isn't
      seen straight from the point. Not theirs, and as without photons: the environment, the fog, emissive objects that
      are no lights, a surface inside solid glass or water (straight, by the shadow rays), rough opaque reflections (the
      hit's glossy rays'), infinite planes as mirrors
    - Sending: `CausticPairs` lists each caster (a finite object with a transmittance or a smooth reflectance,
      `ObjectShader::causticStrength`) with each light. The photons go by the pairs' shares, first by a guess (the light
      on points of the caster's box, `LightFluence`, so every light type works, with its gobo, image, honeycomb, profile
      or mirrored hull), then, after a quarter of them, by the flux that these brought, a tenth still by the guess. A
      photon starts at a point of the caster's box (`CausticCaster`) from a point of the light, by
      `shading::scrambledSobolPoint` (an additive sequence in five dimensions left a pattern common to all seeds), and
      turns at the caster it was sent for: glass in front of it that doesn't bend it only takes its share. A photon
      carries the 8 wavelengths of one of the first round's contexts, per the light's emittance: whoever reads it
      multiplies by the light's spectrum at its own wavelengths, so a lamp's lines stay lines. The context is the
      sequence's sixth coordinate: by the photon's index in turn it went with the place, so that each context had an
      eighth of the caster of its own, and the photons that dispersion splits lay in bands of one hue
    - Following (`CausticPhotonTracer`): reflection or refraction by chance as their shares are, rough glass by its
      microfacets, dispersion by splitting the wavelengths into groups where they spread by more than a quarter of a
      degree (up to `dispersionRays`; they never join again, as the rays' groups), Beer-Lambert's absorption on every
      way inside, the fog's part outside, Veach's correction for smoothed normals (1997, 5.3), roulette below a tenth of
      the photon's flux. A photon knows the objects it is in (`Flight::media`, a `RayMedia` as the camera's rays
      have it, see 8): it enters glass within its glass by the two indices, is in the outer one again behind it,
      and each absorbs on its part of the way (a ball of clear glass in a block of dark glass from z = -1 to 1 with
      an absorption length of 0.5 leaves 0.045 of the light: 0.7 deep in the block before the ball and 0.7 or more
      behind it)
    - Reading (`CausticPhotonTree`, `lightAt`): each photon spreads its flux over a disc (the kernel 1 - r^2), so a
      point's light is a sum over the discs that hold it. A disc holds K = 0.1 N^(2/3) of the N photons that landed, at
      least 24 and at most 128, and grows to four times as many as long as they lie evenly: a focus stays sharp, even
      light gets smooth (with the Sobol points the noise under a ball lens between two seeds went from 12.6 to 6.9 %).
      Up to 46000 photons more of them lower the noise and the blur alike; beyond, where the bound holds, they sharpen
      the light alone, by the root of their number (without the bound 64 times the photons left a third of the blur at
      the edge of a lit part, now an eighth; a pass of 4 million photons under rippled water takes 3.1 s for 6.3 and
      shows the water's net of light, which was a blur). Eight probe rays
      per block of eight photons measure how much of a disc lies on the surface, which takes all of its light (beside an
      edge or on a small object the rest was lost: 0.93 of the light on the Cornell box's ceiling, 0.71 on its box's
      top; 0.99 and 0.97 now). Photons of one light close together for their discs become one, the light summed per
      light and wavelength in lanes. The blocks lie by space alone: with a node's 64 photons sorted by their lights a
      block was 16 radii wide and a lookup in the Materials scene met 113 blocks for 62
    - The lookups are most of what caustics cost, so what is one of many rays (a diffuse ray's hit, a glossy ray's, a
      point where light enters a scattering medium) reads a coarse tree of one photon in eight, and not each of them
      does: one of four diffuse rays' hits, as much brighter, and of the others the fewer the less each counts in the
      pixel (`visibilityIndex`), down to one of four. The same noise for half of the cost (Studio 22 to 9 % in single
      runs)
    - The map is the scene's and is kept like the irradiance records are (`keepIrradianceRecords`), whose light is
      partly its own. It doesn't depend on the number of threads. The sending and the map's construction, which takes
      longer than that with millions of photons, ask whether they are cancelled (`CausticPhotonTree::Cancelled`)
    - Accuracy: under the ball lens of `Raytracer_test` within 3 % of a reference by diffuse rays in the focus, in the
      shadow around it and beside it, but for the focus's rim, which the discs blur. Against emissive panels in the
      Cornell box: the light that a mirrored or a chrome sphere throws on the ceiling, the walls and the box's top
      within 8 %, a clear glass sphere's within 7 %, but 16 % too much on the upper wall
    - Cost: paired runs of previews: Cornell box 8.0 %, Studio 7.8 %, Forms 7.0 %, Scattering 10 %, Neon 4 %, Materials
      (38 spheres under two point lights, so little else to do) 36 % more CPU time; single runs: Interior 3 %, Space
      Station and Halloween within their noise; scenes without glass and mirrors nothing (Light Colors 1.007, Meshes
      0.988, byte-identical), nor does `causticPhotons` 0 (1.001, byte-identical). Full renders of the app take 4 times
      as many photons: 8 times took up to a tenth more CPU time than twice as many, for hardly less noise. The photons'
      own pass is 0.3 to 0.8 s of CPU time, the lookups the rest

14. Sensors (`RaytraceParameters::sensor`, a `spectral::SensorResponse`; none, the default, is the observer, whose
    images stay byte-identical): a device that sees other wavelengths takes the observer's place, and its signal shows
    in false colours. One range of wavelengths per render
    - `WavelengthRange` (its start and width, 8 lanes a step apart; the visible one by default) sets the contexts' hero
      wavelengths, strata and tents (`CumulativeSpectrum::meanAt(..., range)`), the irradiance records' shift and the
      photons' merging. `SignalContext` takes a spectrum at a context's wavelengths to up to three channels and these to
      the image's linear RGB: the CIE functions and the sRGB matrix, or a sensor's responses, each weighed so that a
      flat spectrum of 1 has the signal 1, and its channels' colours. What the luminance is to the observer (the clamp's
      weights, the visibility of a wavelength, adaptive sampling, a colour light's scale), `brightnessOf` and
      `visibilityAt` are to a sensor; the denoiser's albedo is the reflectance through the sensor
      (`RaytracerCache::albedoContext`)
    - `builtInSensor(Sensor)`: a silicon camera (350 to 1100 nm), that behind an infrared or an ultraviolet filter,
      colour infrared (the bands of Landsat's ETM+) and Kodak's EIR film, the image intensifiers' multialkali and
      gallium arsenide photocathodes, a thermal camera. `built_in_sensor.cpp` names each table's source. Every channel
      must reach over a step of the range, so that each context sees something of it
    - Beyond the visible a surface's reflectance or absorption colour goes on as its spectrum ends (the sigmoid's
      normalized wavelength stops at 0 and 1: extrapolated, nothing constrained it), unless its material names another
      colour spectrum for there (`ObjectShader::ChannelSpectrum::beyond`), which sets in over 680 to 750 nm
      (vegetation's red edge) and 420 to 380 nm (`nearInfraredShare`, `ultravioletShare`; 0 to the observer, whose
      contexts don't ask for it). Measured metals have their n and k from 300 to 1100 nm (`metalReflectancesBeyond`,
      `edgeBeyond`), a sky and its sun go on by ASTM G173's reference spectra (`sky/daylight_beyond.h`;
      `TabulatedSpectrum::toSensors`: ozone, oxygen's and water's bands, a dark infrared sky). Subsurface scattering and
      dispersion go on as they do
    - A light of a narrow band beyond the visible (850 nm) has no luminance to scale it to: it has the power of a flat
      spectrum of luminance 1, and adds exactly 0 to the observer's image (`Raytracer_test`)
    - The display is the caller's: `showSignal` through AgX, or for one channel its curve and then a `Palette`
      (`paletteColor`; AgX after a palette would pale it), `automaticGain` per frame, `showTemperatures` for heat.
      `SpectralImage` keeps a sensor's 8 bins, saved under their own wavelengths
    - The device around a sensor of one channel (`shading/device/`, `deviceImage(image, seen, resolution, look, seed)`,
      a post process on the greys before gain and palette, also the caller's; `DeviceLook`, each part off at 0): an
      image intensifier's halo (`HaloKernel`: the electrons that bounce off the channel plate, arccos(r) / (2 pi r) per
      area up to a radius that no brightness changes), its photons (`photonCounts`: Poisson's distribution, the noise
      the root of the count, so the dark parts flicker), its screen's blur and its round window; a thermal camera's
      lens blur, its detector's pixels (`RowFilter::average`, smooth steps between them by `interpolate`) and their
      noise (`normalNumbers`). All in lanes over a `SignalPlane` (a `Float8` per 8 pixels; columns are filtered as the
      rows of its transpose), the numbers by integer hashes of the seed and the pixel: 3 to 5 ms for 512 x 512 pixels
      with the view transform, nothing where no device is asked for
    - Heat (`Sensor::Thermal`, 8 to 14 micrometres; `WavelengthRange::isThermal`, `SpectralContext::heat`, a
      `HeatContext`; `shading/heat/`): what surfaces emit by their temperature, Planck's law times what they don't
      reflect (Kirchhoff, `emittedShare`, by the lobes' own albedos), and what they reflect of the others by glossy and
      diffuse rays. No light shows, no photons, environment light or clamp; a lamp is its glowing object at its
      temperature. `ObjectShader::shadeHeat` takes the material's `HeatProperties` in place of its colours: the
      emissivity along the normal, how much of the rest the specular lobe has, whether it is a metal, the metal part's
      emissivity, and a refraction index for what heat passes (germanium, polyethylene; glass and water are opaque). Its
      roughness counts less, by the wavelength (`heatRoughness`, Bennett and Porteus 1961: brushed metal mirrors heat).
      All sub-samples and pixels take one set of wavelengths (`createSpectralContexts`): heat has no colours to alias,
      and with sets of their own neighbouring pixels read a warm plate up to 1.4 degrees apart, a pattern in the image
    - The rays carry what is above or below the air's heat, and the primary ones' light alone gets that back
      (`HeatContext::excess`, `primaryLight`): in an enclosure of one temperature every surface shows it whatever it
      reflects, and by the transport's linearity only what is warmer or colder adds anything. So a scene at one
      temperature has no noise (with the whole heat, leaves and the rims of round things had 1 to 3 K of it), and what
      no ray looks for (the bounce's end, a cut-off path) is as warm as the air, not at 0 K. Radiances are below 0 then:
      nothing on their way may clamp them there or compare them with 0
    - By the direction (`HeatReflection`): what isn't a metal emits less to the sides, by its lobe's Schlick curve
      (water and glass mirror the sky at the horizon), a metal more, three times as much at 82 degrees (F82-tint through
      the reflectance of an index n = k that has its emissivity along the normal: Hagen and Rubens 1903); what a surface
      loses in all counts by the mean over the hemisphere. One emissivity for all wavelengths of the band: a camera sees
      their mean, and for fused silica, whose reflectance goes from 0 to 0.47 there, the two differ by 0.3 degrees where
      it mirrors a clear sky and by 1.2 where it mirrors something of 80 degrees, for water by less than 0.1
    - What isn't held at a temperature settles at one (`SurfaceBalance`, the steady state, per hit by Newton's steps):
      what it takes up of light and of its own power it loses to the air (convection: 3 W/(m^2 K) per m/s of wind, and
      the flow that it starts itself, by the cube root of the difference and by its tilt, Walton's fits as EnergyPlus'
      TARP has them: a warm floor loses more than a warm ceiling, `setBuoyancy`), by its heat radiation, and through its
      conductance to what lies behind it. `ObjectShader::surfaceHeatAt` gives a hit's `SurfaceHeat` from the
      `ObjectTemperature` (the object's, or `ObjectShader::Material::temperature` of the hit's material): held at
      `kelvin`, with a `conductance` that behind the surface, a lamp's `power`, a pattern
    - The light it absorbs (`Raytracer::absorbedLight`), through a second context (`HeatContext::getLight`) of a flat
      sensor from 350 to 1100 nm (`radiometer`), times what the material's colours don't reflect, is what it has taken
      up until now: a surface follows its light late, and heat spreads along it and through it (`HeatConduction`: the
      conductivity, the heat capacity, the thickness; Carslaw and Jaeger 1959). Its temperature is an expectation over
      the moments before, so each sample is a time (`delays`, the inverse of the step response of a solid or of a
      sheet), a point beside the hit (a normal distribution of the variance 2 diffusivity t per axis, moved along the
      object's surface; where there is none, the hit) and a side (`farShare` of them the sheet's other one,
      `heatSheetAt`; a form thinner than its substance's thickness counts as that thick: a wall modelled as a sheet),
      with a shadow ray per area light and a diffuse ray, whose hits bring the light by way of other surfaces. A shadow
      on stone has a soft edge and stays behind, on cloth it is sharp, a leaf's unlit side is warm. With half as many
      samples as `warmingLightRays`, fewer (4 at least) where the scene's light warms a white surface by less than 2
      kelvins, as in most rooms
    - Under a physical sky the light then is that of the hour (`SkyCourse` in `HeatSurroundings::skyCourse`: the suns, a
      `DaylightSun` each, and their skies' sum over the last 24 hours as `Daylight`s, the sky linear in the direction,
      so without the noise of its glow; every sun above the horizon then takes a shadow ray), as the air's temperature
      is (`dailySwing`, a wave that is highest at 15 o'clock; what follows it by `HeatConduction::response`). Lamps have
      been on for ever. Its watts:
      `HeatSurroundings::illuminance`, the lux under which a white surface shows as white, times `wattsPerLux`; beyond
      1100 nm `LightInfo::infrared` times as much (a sun 1.25, a filament about 2.7). Of the hits of diffuse rays one of
      four takes the light, four times as strong. What a gel, a honeycomb or a spot's hull keeps of a lamp's light
      warms the lamp (scenemodel's `fixtureShare`, in `ObjectTemperature::power`)
    - What it absorbs of warmer surroundings' heat radiation warms it too: it sends `radiatedShare` of that back (two
      thirds in still air, the rest goes to the air), a diffusion on top of what it reflects, so the diffuse rays that
      find the reflection find this (`warmthOf`). Linear in the difference: exact near the surface's temperature, little
      off up to 600 K. A held surface sends nothing back
    - Heat goes on from the hits of diffuse rays (`traceHeatBounce`): one ray more by chance, the hit's diffuse albedo
      with what it sends back (through a sheet by its translucency), up to `heatBounces` rays in a row
      (`Raytrace::heatBounce` counts them; 0 in the library: one bounce, the app's 1), so a path ends where it is taken
      up and surfaces of low emissivity pass on what they mirror diffusely. A wall among walls that take up nothing
      reads the one held wall's 330 K with 24 of them (297 to 321 K with none)
    - Warm air rises (`HeatPlumes`, `HeatSurroundings::plumes`: a `HeatPlume` per warm thing, by scenemodel's
      `SceneCompiler::setPlumes`): above each source a plume by Heskestad's fits, the excess on its axis
      9.1 (T / (g cp^2 rho^2))^(1/3) Q^(2/3) z^(-5/3) and the speed 3.4 (g / (cp rho T))^(1/3) Q^(1/3) z^(-1/3) above a
      virtual origin, a normal distribution to the sides (half at 0.12 z), at most the source's excess; 8 plumes per
      block in lanes, a branch for the hits outside all of them: those farther from the axis than half the height above
      the origin times sqrt(1 + excess / air), as a warm plume is wider (a flame's ended at a twentieth of its axis's
      excess, a step, by the cold one's reach), below an origin above its source as wide as just above it. A hit in one (`warmByAir`, with an any-hit ray to the
      plume's source: a shelf shields what is above it) has warmer air that moves: more convection, and the excess as
      power in its balance. Only in still air, and not for surfaces held at a temperature. The camera doesn't see the
      air itself
    - Thin air and none: the wind's convection falls by the 0.8th power of the air's density, warm air's own by the cube
      root of its square (`HeatSurroundings`, scenemodel's `airPressure`). Before a sky without air space has 2.7255 K
      all around (Fixsen 2009), no vapour lies between, and a surface loses heat by radiation alone. The suns' course
      over the day is theirs without a sky (`SkyCourse` without a turbidity)
    - Moons and planets shine by their own heat (`CelestialBody::heat`, `HeatSurroundings::heavens`), behind the sky's
      air. Rock takes in what its Bond albedo leaves (0.7 times its luminance: 0.11 for the Moon) and is as warm as the
      sun's angle makes it; by night the ground gives back what it took up (a thermal inertia of 55 J/(m2 K s^1/2),
      Hayne et al. 2017, over the turn's length), so that no more leaves than arrives. The Moon has 390 K under the sun
      and about 100 at night. Gas and rings are evenly warm. The suns shine as black bodies
    - Bumps are smaller than how far heat gets: the samples of time and place walk along the smooth surface
      (`BRDFParameters::unbentNormal`), each with the bumps filtered over how far it walked. So a stone's pebbles are
      one temperature (1.1 K apart, painted on a thin skin 8.2 K), boulders keep a warm and a cold side; the denoiser
      takes the smooth normal there. With the bumped normals pebbles under a low sun were noise
    - Lamps: `HeatProperties::wattsPerLumen` (what glows) and `ObjectTemperature::power` (a light's glowing object) are
      what the light's power leaves in the body. The sun's disc shows at 5772 K through what the sky's air lets pass
      (`HeatContext::passedBySky`), to rays that smooth surfaces sent alone: a glossy ray in ten thousand would find it,
      400 times as bright as all else
    - The air on the way takes heat, by its water vapour (`HeatContext::passedByAir`, the formula of FLIR's cameras;
      `waterVapour`: 6 % over 100 m on a mild day) and by `unitsPerMeter`: what is far away looks as warm as the air
    - Fog is as warm as the air: it only takes from what the rays carry (`SceneShader::getHeatFog`, a copy of the fog
      with each volume's distance per its `FogVolume::heatShare`, the droplets' extinction at 10 micrometres per that of
      light)
    - `HeatSurroundings`: the air's temperature, its course over the day and its water vapour, the wind's convection,
      the light's power, how many units a metre has, and an open sky's temperature at the zenith, warmer towards the
      horizon by the air mass. `TemperatureScale` (`SensorResponse::getTemperatures`) turns a signal into the apparent
      temperature, a blackbody's that looks alike, and back; `automaticSpan` finds the temperatures that show most of an
      image
    - Tests: a sensor of y-bar gives the luminance, a blackbody reads its temperature within 0.01 K in every pixel, an
      enclosure of one temperature within 0.01 K for seven kinds of surfaces, a wall in a known light the temperature of
      its watts, a free surface among walls of 330 K without air theirs (`Raytracer_test`). Cost: the observer's check
      scenes as before; a thermal preview takes 0.65 to 1.1 of the observer's time (1.5 in the Night Yard, nearly black
      to the eye), 34 to 67 % more CPU time than with a steady state by the light at the hit alone (0.4 to 0.75): the
      samples of time and place with their shadow and diffuse rays. The heat's own computations are about a tenth.
      One further bounce of heat adds 22 % (Thermal Kitchen), 31 % (Cornell box) and 37 % (Halloween) to a thermal
      preview's CPU time and 10 to 16 % to its noise before the denoiser, all of them 25, 87 and 110 % and no more
      noise; the plumes aren't measurable

15. The camera's lens (`RaytraceParameters::lens`, a `ThinLens`; none, the default, is the pinhole, whose images and
    times stay as they are: `PixelRays::throughLens` is one branch per pixel): depth of field by rays through the
    opening, and the light that the opening's edge bends as a filter over the finished image
    - `ThinLens`: the f-number, the focus distance, the sensor's width and the blades, in the scene's units. The sensor
      lies where it takes the view's width (`PixelRays::sensorDistance`), so the focal length follows the focus (1 / f
      = 1 / sensor + 1 / focus) and the image shows the same part of the scene wherever the focus lies
    - Rays (Cook 1986, 5.2; `PixelRays::rayThroughLens`): the point of the plane in focus on the pinhole's ray, and a ray to
      it from a point of the opening, moved on to the near plane, so that clipping and depths stay the pinhole's. The
      opening's points are `shading::ApertureShape::point` of the pixel's R2 sequence with a seed of its own: without
      jumps, so the points stay well spread over a polygon too. Each pixel takes the sub-samples' lens points in an
      order of its own (`lensOrderOf`: a step coprime to their number and a start), so that a place in the pixel
      doesn't always go with the same part of the lens
    - What stays the pinhole's, by a probe ray through each pixel's middle (`pinholeHit`, nearest hit only, a primary
      ray more per pixel): the pass index map and the depth map, so outlines, picking and the focus by a click; the
      irradiance records, which lie where the pinhole looks and are found by the primary rays' hits as by any others.
      Fog and clouds go along the primary rays: they blur as what lies behind them does
    - Ray cones (`lensConeOf`): a primary ray's width is the pixel's plus the opening's per the root of the sub-samples,
      narrowing to the pixel's at the focus, so textures out of focus are filtered and not noise
    - A blurred pixel's primary rays (`dofPrimaryRays`, 1 in the library, the app's 32), in previews and full
      renders by one rule; the sub-samples are the anti-aliasing alone. A pixel takes a primary ray per two pixels of
      the blur's diameter at its pinhole hit (`blurDiameter`: the opening's radius times the columns per the tangent
      of half the field, times |1 / focus - 1 / depth|), up to `dofPrimaryRays`, and as many as the most blurred
      thing its own rays see ask for (a sharp pixel beside a blurred edge), each through another point of the lens.
      The rays share the pixel (`Raytrace::visibilityIndex`: each its share of the sub-samples' budget), so their
      hits' shadow, glossy and diffuse rays are a pixel's, not 8 pixels'. 0 is the pinhole's image, byte for byte,
      the fastest. Previews (one sub-sample: all rays at the pixel's middle, with its one spectral context) with 32:
      the Studio with its dragon in focus at f/2.8 1.0 s for the pinhole's 0.81 (24 s of CPU time for 19), the Lens
      scene 2.1 s, the Portrait scene 8.2 s for 4.8, whose blur of 46 pixels takes 23 rays. Small bright things far
      out of focus stay grainy discs: a ray finds them by their share of the blur's disc
    - What was tried: a whole pixel's budget per ray (the Studio 1.47 s with 8 rays, the Portrait scene 29 s, its
      first round 25 s for the pinhole's 3.7); a stop at two rays where all of a pixel's rays see the pinhole's
      surface (the Lens scene 1.25 s for 2.1, but farther from the full renders: the root mean square of the 8-bit
      values 6.6, 17.6 and 5.0 with it for 6.2, 15.7 and 4.1 without, Studio, Lens and Portrait; the Portrait scene
      slower with it, 9.4 s, as the first two rays took half a pixel's budget each)
    - The denoiser's guides where the lens blurs (`smoothBlurredGuides`, `Raytracer::lensBlurs`: per pixel the widest
      blur its rays saw): a blurred pixel's guides are the few surfaces its primary rays met, as noisy as the image, so
      the denoiser took each pixel for a surface of its own and left the blur's noise. Before the denoiser, a pixel
      blurred by 2 pixels or more takes the guides' sums of the pixels within half its blur's radius (at most 8
      pixels) that are at least half as blurred: what many primary rays would have given it. Previews against full
      renders (the root mean square of the 8-bit values): the Studio through a lens 6.9 to 6.4 (6.6 with the shared
      budget), the Lens scene 22.0 to 17.7; the denoising pass takes 42 to 51 ms for 42 to 46. A denoised full
      render's guides are smoothed alike (the Portrait scene's screenshot: its blurred room comes out clean; the
      discs of its small lamps stay grainy, as their luminance keeps them apart)
    - With more sub-samples than one, a pixel takes a primary ray for each at least, and those of its blur in whole
      rounds over them (3 x 3 sub-samples and 32: 9, 18 or 27; a round's rays see the sub-samples again, at their
      wavelengths, through other points of the lens, and count after the adaptive rounds' in the pixel's sequences).
      The adaptive rounds take a primary ray per sub-sample (`refinePixel`).
      Full renders of 3 x 3 sub-samples on 6 cores with 32: the Lens scene 114 s for 103 (4.9 million primary rays),
      the Portrait scene, denoised, 486 s for 404. The discs of small lamps far out of focus stay grainy with it.
      With a primary ray per sub-sample alone (`dofPrimaryRays` 1, as full renders were), the Studio with its
      dragon in focus at f/2.8, 3 x 3 sub-samples: 15.1 s for the pinhole's 13.4 (18 % more CPU time, 23 % more
      primary rays: the adaptive rounds at the blurred edges), 3.6 of 255 between two seeds for 2.4. With the lens off
      the check scenes take what they took (paired runs: 0.996, 0.994 and 1.001 of the CPU time, each within its
      error of 0.01 to 0.02), byte for byte. A blur of 60 pixels
      measures the thin lens formula's diameter within 0.6 % for a round opening and for 4, 6 and 8 blades, in the
      opening's shape (`Raytracer_test`, by the blurred edge of a glowing panel)
    - Diffraction (`ThinLens::diffracts`, `Raytracer::diffract`, `shading/lens/`): after the denoiser, before anything
      is shown, `diffractImage` spreads the light of what is far brighter than the rest of the image by the opening's
      far field, per bin of the image's spectra (`SpectralImage`; without them the image's X, Y and Z by their mean
      wavelengths for white light: the same for white, a red band of 630 to 730 nm 13 % short; a sensor's image
      without spectra stays). `DiffractionKernel` is the squared Fourier transform of the opening averaged over its
      fringes, which are finer than a pixel: each edge sends a ray to both sides across itself that falls off by the
      squared distance (six blades: six rays, as the rays of parallel edges fall on each other; seven: fourteen), a
      round opening a glow by the cube (Airy's envelope). The share beyond r pixels is the perimeter per pi times the
      area times the phase there, P / (pi A k r) with k = 2 pi times the opening's radius times the pixel's width per
      the wavelength and the sensor's distance (`ThinLens::pixelPhase`; 143 for f/2.8 before a 35 mm frame of 512
      pixels at 550 nm: 0.45 % of a point's light leaves its pixel): no knob, it is as strong as the opening, the
      sensor and `unitsPerMeter` make it. From 2 to 100 pixels within 1 % of Airy's pattern (its exact encircled
      light, in frames of whole pixels); Freniere's bent rays (1999: a normal deviation of arctan(1 / (2 d k)) by the
      distance d from the edge) fall off alike and hold sqrt(pi / 2) times as much, a quarter more, as they have no
      phases (`DiffractionKernel_test`)
    - Only the light above a cap is spread (`diffractImage`: what a pixel has beyond 1/64 of the image's level per the
      share that leaves a pixel; the level is the squared mean of the luminances' roots), the filter reaches as far as
      that light can still show (1/256 of the level, at most across the image), and an image without bright parts
      isn't touched. What it takes from a pixel it gives to others: the image keeps its light but for what leaves at
      its edges (within 0.1 %, `diffract_image_test`). The sources' light is added row by row by the threads, each
      source through the shortest of up to four filters (each reaching a quarter as far as the one before) that
      reaches as far as its own light shows among pixels as bright: 14 to 28 ms for a preview of 512 x 512 (0.1 to
      0.5 s of CPU time; the Lens scene, the Studio through a lens at f/2.8, f/8 and f/22, where nearly every pixel
      is a source), 45 to 92 ms with one filter for all, the images within 1 of 255 of those (2 at f/22). A
      `Pass diffraction` line with `--pass-load`, and a `Diffraction:` line with the sources and the farthest reach. Left out: the terms beside the rays (by the fourth power of
      the distance), ghosts and flare
    - Not for a sensor's device (`deviceImage`), which has a blur of its own

## Subsystems

### Scene (`scene/`)

- `Scene` -- owns SceneObjects, builds scene-level KD-tree via `buildSceneGraph()` and brings it to moved objects via
  `updateSceneGraph(moved)`
- `SceneObject` -- Form + ObjectShader + transform + ID string + pass index (an object index pass's id, set by its
  owner: `SceneCompiler` numbers the model's objects and lights' glowing objects, `scenemodel/pass_index.h`)
  Before a ray is brought into the object's space for the form's test, it is tested in world space: against the
  object's box (`missesBounding`: a leaf of the scene's tree bounds two objects together, and the shadow cache's
  occluder is tried without the tree), a plane's object by the sides of the plane its two ends lie on, and a ray
  that starts on its plane leaves at once (`leavesOwnPlane`). With margins (`BoundingMargin`, `ReachMargin`), so
  that no hit is lost to rounding: the images stay byte-identical
- `Camera` -- perspective projection, view/model matrices, frustum plane computation. Its header documents the
  conventions: the frustum's "top left" is image row 0, the bottom of the view; `translate(v)` moves the camera by
  -v; `rotate` takes yaw, pitch and roll. Its frustum's corners are seen from its position (`getVFNearFromCamera`), as
  are `PixelRays`' planes and the UI's picking rays: in the scene's coordinates a pixel's step got lost in their digits
  some hundred metres from the origin, and shadows and edges came out as blocks
- `Resources` -- loads meshes (`getMesh`: a name that ends in `.obj` is the OBJ file `meshes/<name>` with its
  materials, one in `.gltf` or `.glb` the glTF file with its own, any other name `meshes/<name>.off`; the objects that
  name a mesh share it) and textures (`getTexture`, `getLinearTexture`: `<file>.glb#<index>` is an image of a glTF
  file, `GltfImageName`; a name with the extension `.pfm`,
  `.hdr` or `.exr` is a scene-linear image of that format, its infinite channels clamped to its largest finite value,
  NaN and negative ones to 0, `clampTexels`; one with `.png`, `.jpg` or `.jpeg` an image the system decodes
  (`Bitmap::loadPNG`, `loadJPEG`: by the file's content, a JPEG under a PNG's name doesn't load), any other name a
  `.ppm`, both decoded from sRGB or as they are), gobos and IES
  profiles. It owns them and hands out plain pointers; what no scene uses any more goes one scene later:
  `beginScene()` tells that another scene is opened or reloaded (the UI's `SceneSession`), and the first build after
  it (`startBuild()` ... `finishBuild()`, around all a scene fetches: `SceneCompiler::rebuild`) releases what
  neither it nor the scene before fetched (each entry keeps the scene that fetched it last; the three built-in
  meshes stay). A landscape (`getLandscape`) is kept by its parameters as a mesh by its name; one that differs from a
  kept one in its clearings, depth or coarseness alone takes over its ground; a tree (`getTree`) by its parameters
  too. `growTrees` grows those that are missing before: from 6 on one per thread, not each on all threads (the
  Interior's 50 trees load 0.65 s sooner). `releaseGenerated` drops those that nothing holds any more, which an edit in
  place leaves behind. A reload, edits and
  switching between two scenes load nothing again; without `beginScene` nothing is released. A file that didn't load (an
  empty mesh, no texture, gobo or profile) is kept as that for its scene, so it fails and is logged once, and is tried
  again by the next scene's build (`retriesLoads()` asks the compiler for that build also where the structure stayed: a
  reload after the file was fixed). `counts()` tells how many it holds. The catalog's 26 scenes opened in turn: 105 MB
  of private bytes at the end instead of 578, the most 429 instead of 587 (the Interior scene's own); Meshes, the
  Cornell box, Meshes again loads once (0.67 s, then 0.00 s)

### Geometry (`geometry/`)

- `Form` (base) -> `Sphere`, `Box`, `Plane`, `Mesh` and the analytic forms below. A form's parameters and its
  closed-form test are a type of the primitives library, as the box's `AxisAlignedBoundingBox` and the sphere's
  `BoundingSphere`: `<Form>Geometry` (the form's member `geometry`) with the free functions `nearestIntersection`,
  `crossings` (the spans of the ray's line, for `findSpans`), `normalAt` and `bounding`, and the helpers they share
  (`ConvexCrossing`, `closestApproach`, `DepressedQuartic`, `torusCrossings`, `tube_crossing.h`). The form itself
  fills the hit record (normals, texture coordinates, `node`) and the span list; a slab solid's texture planes per face
  (its faces' corners and normals are the geometry's) and the lathe's segments with their smoothed normals stay with
  the forms, and the plane's test is `SplittingPlane`'s. Each in a
  canonical pose (around the origin, the axis along y, from -1 to 1) with
  parameters only for what a scale can't give it, and with its cost measured by the benchmarks (in cycles per test; the
  sphere's 17.8)
    - `Disc` (6.9): radius 1 in y = 0, both sides: the face the ray comes from, a back face where front faces are culled
    - Convex solids: the ray's way inside is one interval, and `ConvexCrossing` (`seenCrossing`) picks the crossing the
      ray sees: the entry, or the exit from inside, by culling, reach and the ray's own origin.
      `CappedCone` (46): radii at y = -1 and 1, a cylinder where they are the same. `TruncatedPyramid` (27): rectangles
      of half sizes at y = -1 and 1, a convex polyhedron of 6 planes (`convexPolyhedronIntersection`: up to 8 planes in
      `Float8` lanes, Haines 1991). `RoundCone` (54): the hull of two spheres on the axis, a capsule where they are the
      same. `RoundBox` (83): the squared distance from its core is a quadratic between the planes of the core's faces.
      `RoundedCylinder` (88): the sharp cylinder's, at the rims (parts of a torus) moved on into the solid by a few
      steps. The size of both includes the rounding.
      `SlabSolid` (25) is the base of `HexagonalPrism`, `TriangularPrism`, `Wedge` and `Octahedron`: up to four pairs of
      parallel planes, one pair per `Float4` lane, its faces' corners giving the texture coordinates per face.
      `QuarticSphere` (185): x^4 + y^4 + z^4 = 1, convex along a ray, so from its lowest point Halley's steps to either
      side find the crossings
    - Solids a ray may cross twice, all by `DepressedQuartic`, which finds the quartic's entries and exits without
      solving it in closed form (which is ill-conditioned in single precision): its extrema along the ray bracket the
      crossings, bracketed Halley steps narrow them, and a last Newton step on the surface itself brings them to within
      a few 1e-6. `Goursat` (242): Goursat's quartic surface by its hollowness, from a rounded box over a frame with
      holes to eight parts, touching the box from -1 to 1 whatever that is (`goursatFacets` gives facets between points
      of it). Rings, by `torusCrossings`: `Torus` (217): a tube's radius, the outer radius 1; `CappedTorus` (248): an
      arc of it with spheres as its ends; `Link` (310): two half tori and two cylinders between them. `tube_crossing.h`
      leaves a ray's own crossing out and picks the nearest seen one, `tube_coordinates.h` maps textures along and
      around the tube
    - `Lathe` (60 + 37 per block of 8 pieces; a 20-point vase 2 blocks): a profile of up to 64 points (radius, height)
      turned around the y axis, closed level to the axis where its ends aren't on it, even-odd where it crosses itself;
      each segment a cone's side, a cylinder's or a ring. The solid is cut into horizontal bands at the points' heights
      and where the profile crosses itself, each band's pieces lying between two of the segments that cross it (from the
      axis outwards; the inner one may be the axis). A ray's line is inside a piece between the band's planes, inside
      the outer segment's cone (the nappe of positive radii) and outside the inner one's: 8 pieces at a time in `Float8`
      lanes, two quadratics each; the spans merge, touching ones too (within 32 eps, where the cones of a point's two
      segments round differently). Neighbouring bands share their planes' and segments' crossings, so a ray through a
      point's ring doesn't slip between them. Its own spans give its nearest hit; a ray that starts on it starts at its
      bound nearest to its origin (within 1e-4 of its extent). Smoothed normals bend across points where the profile
      turns by less than its smoothing angle (along the axis where it meets the axis); v runs along the profile by its
      length. `latheFacets` gives facets between points of it
    - The distances count from where the ray is nearest to the origin (`closestApproach`, which also takes directions of
      any length): far origins keep their digits. Namespace-scope constants must not use `Pi<>()`: it is initialized in
      another file, maybe later
    - `formFacets(form, detail)` (`form_facets.h`) gives facets that stand for any finite solid's surface,
      counterclockwise seen from outside: the flat-sided forms' own faces, a mesh's facets, the curved forms' between
      points of their surface, `detail` steps around a full turn (profiles turned around the axis, tubes along their
      center lines, a cube's grid moved onto the round box and the quartic sphere), their rims and flat faces kept,
      Goursat's and the lathe's own, a CSG form's `csgFacets`: for the form lights, and for whatever else needs a
      form as a mesh
    - `differentialsAt` gives the texture coordinates' gradients and the surface's mean curvature at a hit, for the
      texture filtering (`SurfaceDifferentials`; the curvature positive where the surface is convex seen from the
      normal's side); a form that maps textures needs it, else its textures aren't filtered. The tests compare it with
      the hits of rays beside each hit (`SurfaceDifferentials_test.cpp`)
    - Texture coordinates: u around the axis, v up the side (`cylinder_coordinates.h`, the caps mapped from above), or
      per face (`box_face_coordinates.h`), or along and around the tube
    - Spotlights' openings and housings are discs, capped cones and truncated pyramids
    - The forms cover the shapes of https://iquilezles.org/articles/intersectors/ (a box frame, which isn't among them,
      is the mesh `data/meshes/box_frame.off`, its vertices per face, as the loader smooths the normals of shared ones).
      A flat-sided form takes a fifth to a third of the time of a mesh of its faces
    - The tests check each form against its signed distance function (`form_ray_checks.h`), a solid's first span (see
      CSG) against its nearest hits. Their references are the tests' own, in double precision; primitives' tests check
      the geometries against the API's `signedDistance` (its `CLAUDE.md`)
- Landscapes (`geometry/forms/landscape/`): `generateLandscape` makes a `HeightGrid` of a `LandscapeParameters` (seed,
  sides, height, the largest hills' distance, roughness, ridges, warp, a shore, erosion, the steepest slope, the grid's
  cells), `Mesh::buildLandscapeMesh` a closed mesh of it, with sides and a bottom: a form as any mesh, for CSG
  operands, lights and fogs too. The sea is at y = 0. All of it 8 points at a time, the same bits with MSVC and
  clang-cl and with any number of threads (a checksum in the tests)
    - The grid's points lie off its lines at random (`HeightGrid::MaxShift`): rivers that run from point to point would
      follow the lines
    - `raiseRelief`: fractal noise in warped coordinates. Octaves smaller than the cells are left out, so that a coarser
      grid has the same hills
    - `RiverErosion`: the relief rises in 12 steps while rivers wear it down, the stream power law of Cordonnier et al.
      (2016), each step solved from the river mouths up (Braun and Willett 2013), so any length of time is one step.
      By threads: the grid in blocks of 32 rows, whose branches of rivers a step takes at once, each block's points one
      after the other in memory, from the mouths up; the same bits with any number of threads.
      Its strength times its time is one number without a unit: a landscape wears down alike at any size. Lakes run over
      at their lowest pass (a queue over the lakes from the sides inwards) and silt up. The ground is nowhere steeper
      downstream than the slope that holds
    - `levelClearings`: within each `LevelClearing` (an outline, a margin) the ground is brought to its height, given
      or the mean of what it covers, every cell it touches whole, so that nothing stands above it; around it, it blends
      into the ground. Where clearings overlap, the lowest counts
    - `digPits` (`LandscapeParameters::pits`, `GroundPit`s): where uprooted trees stood, the ground sinks by half an
      ellipsoid and rises by a mound of what crumbled off their roots (`PitProfile`, after Norman et al. 1995). Pits are
      as small as a cell, so the cells they reach are divided into up to 16 times 16 (`DugGround`), closed against those
      around them. Facets that show bare earth name `Mesh::TreeEarthMaterial`. The kept ground is that without pits, so
      another tree that falls doesn't generate it anew; `settlePlants` puts the plants there on the new ground
    - `LandscapeParameters::coarseness`: a mesh of every n-th grid point (`HeightGrid::coarser`), the same hills and
      rivers sooner, for the frames of a drag. A coarser grid's own rivers would run elsewhere
    - Not a form of its own with a maximum mipmap over its heights (Tevs et al. 2008): four times the facets cost 9 %
      (512 for 256 cells) and 16 % (1024 for 512) more CPU time, so the tree isn't what limits it; it would save memory
      alone, and pits, which are finer than the cells, couldn't be heights
    - Time (i9-14900KF, all threads), with the mesh and its KD-tree: 0.14 s for 256 x 256 cells (134144 facets, 23 MB),
      0.38 s for 512 x 512 (93 MB), 1.5 s for 1024 x 1024 (364 MB); the heights alone 200 ms for 1024 x 1024
- Trees, bushes, ferns, grass (`geometry/forms/tree/`): `growTree` grows a `TreeSkeleton` of `TreeParameters` by the
  levels of branches of Weber and Penn 1995 (`TreeBranches`: how many, how long, their angles, turn, bend and wobble;
  `CrownShape`; `TreeLeaves` on the last level; forks; several trunks), `treeFacets` its surface, `Mesh::buildTreeMesh`
  the mesh: tubes along the stems, which begin on the middle line of what carries them (no gap), a trunk's below the
  ground, and leaves as sheets of a few facets (`facetsPerLeaf`), which name the material `Mesh::TreeLeavesMaterial`;
  the bark is the object's, with texture coordinates around and along each stem (`TubeNoiseShader`). No solid: no CSG
  operand and no fog. 8 stems at a time (`TreeStems`, `LaneVectors`,
  `Joint`, `Sprouts`), the same bits with MSVC and clang-cl and any number of threads (checksums in the tests)
    - Every part draws from a seed of its own, by the seed of what carries it and its number there (`laneRandom`,
      `common/lane_random.h`: one number per use), so an edit changes what it says and draws the rest no other numbers;
      fallen leaves move none of those that stay
    - At most `TreeParameters::MaxFacets` (2^24): beyond, each level grows fewer (`Tree::limited`)
    - What shade, age and storms made of one (`TreeParameters::damage`, a `TreeDamage`; none: the tree's bytes are those
      without this step): `damageTree` keeps a piece of each stem (`StemPart`) and moves what fell (`FallMotions`) before
      the facets are made. The stages go by the share of the wood's density that is lost (Peytavie et al. 2024): leaves
      wither and fall (to 0.1), twigs go (0.3), branches break to stubs (0.5) that fall off, the trunk breaks (0.7) and
      a stump rots down. In the shade (`shaded`) the lower branches are as far gone as they lie low, of a crown that a
      drought dries out (`dried`) the upper ones as they lie high, its leaves half living, half withered. A trunk that
      snapped hangs from its stump or lies beside it, one that was uprooted lies with a plate of roots and earth
      (`addRootPlate`), its crown on its branches. A piece keeps the rings of its stem (`TreeStems::parts`), so that
      what grows on it stays within it; `TreeSkeleton::carriers` tells what stands on what. Broken ends are splinters
      and a cap. The wood there, the earth, withered leaves and fungi have materials of their own
      (`Mesh::TreeWoodMaterial`, `TreeEarthMaterial`, `TreeDeadLeavesMaterial`, `TreeFungiMaterial`), each only where
      the tree has it
    - Bracket fungi (`growBrackets`, `TreeDamage::fungi` per metre of trunk): half-round shelves of 24 facets on dead
      trunks, level however the trunk leans, as their pores let the spores fall; in groups above each other, around a
      trunk that stands, on the flanks of one that lies. They come between a lost density of 0.05 and 0.3 and grow
      until 0.5. Their sizes and numbers are assumptions
    - Needles as facets, not as cards with a mask: a conifer's twigs as two crossed cards that cover as much take rays
      as long (coherent 5.1 for 4.4 ms, incoherent 12.2 for 12.5 ms per 360000 rays) and need the mask's lookup
- Plants on a landscape: `placePlants` (`geometry/forms/landscape/`) gives the `PlantPlace`s of kinds (`PlantSpread`:
  density, spacing, sizes, limits by height and slope, crown radius, variants), at most `MaxPlants` = 2^20. Each square
  of the landscape has up to 4 candidates by the kind's seed, so a larger landscape, other limits or a kind added at the
  end leave the others where they are. A plant keeps its spacing to all before it (`PlantGrid`, 8 feet at a time) and
  its crown out of the clearings (`outlineDistances`) and off the openings of the cuts (`standsOverCut`: its middle and
  16 directions, half and all of its crown's radius). Kinds of one seed have places of their own. `findFall` looks for
  the way a tree falls that is nearest to the wind's: on the ground (`groundAt`), beside what stands there, not into a
  clearing nor over the edge (a tree of its own may lie over it: `overEdge`); `PlantPlace::pitch` lays it along the
  slope. `PlantGrid::addLine` keeps what falls later off a trunk that lies already
- CSG (`geometry/forms/csg/`): `CSGNode` is the union, intersection or difference (`CSGOperation`) of two
  `CSGOperand`s, each a solid form (owned or borrowed) with its own `TransformInfo` (`transformMatrix`,
  `geometry/transform_matrix.h`, which `ObjectGeometry` places objects with too), by ray classification (Roth 1982).
  Solids (`Form::isSolid`: the analytic forms but the disc, CSG nodes, closed meshes) list the spans of the ray's line
  inside them (`findSpans` into a `SpanList`: up to 16 `Span`s on the stack, each bound a `SpanBound` with its distance,
  the surface (a face or plane index), the path of operand bits down to the form and whether it is flipped; a full list
  keeps how far it is known, `knownUntil`). Convex forms add their one span by `addConvexSpan`, the forms a ray crosses
  twice their lanes of crossings by `addTubeSpans` (an entry and an exit at one distance are none: two spans that
  touch are one, a graze is nothing), the plane the half-space behind it (a span from or to infinity); a
  span that began before the ray starts from negative infinity, the ray's own surface left out by self-occlusion
  (`originIds.y` is the hit's leaf form, `FacetIntersection::node`). `mergeSpans` combines two lists by the operation
  (a subtracted operand's entries are exits and flipped), only spans that end ahead; the node's hit is the first bound
  that its culling lets it see (an entry from 0 on where front faces count, an exit beyond 0 where back faces do), and
  where a list was full it asks again from just before `knownUntil` (`beforeCrossing`, by a few of `sameCrossing`: from
  the crossing itself, the rounding decided whether it was seen again). Of two operands' lists the one that ends first
  bounds what is known, also where it is empty up to there. An operand whose bounds the ray misses within its reach is
  skipped. `spanIntersection` gives a bound's hit record: the leaf form's (`node`, texture coordinates), its normals
  brought out of the operands' spaces and flipped where the bound is. Bounds: a union both operands', an intersection
  their overlap (a half-space doesn't bound), a difference the first's. At most `CSGNode::MaxDepth` (16) nodes deep. An
  operand (a node's or a layer's) may name a material (`setMaterial`, an index from 1): `spanIntersection` gives it to
  the hit record (`FacetIntersection::material`, the innermost operand's that names one; 0, which `SceneObject` sets
  before its form looks, is the object's own), and `ObjectShader` samples that material's channels
  (`setOperandMaterials`): a death star's crater in the cut sphere's material. `findMaterialSpans` gives the spans
  of the part of one material, for scattering media: a form without operands all or none, a union both operands'
  parts, a difference the first's without the second, an intersection either's part within the other operand, a
  layer its positives' parts without its cutouts. Costs: the operands' spans
  (`Form::getSpanCosts`: the nearest test's, but a mesh's `Mesh::SpanCostsRatio` = 1.8 times, the middle of 2.2 to 2.4
  for coherent rays and 1.3 to 1.6 for incoherent ones in `mesh_benchmarks.cpp`) plus `CSGNode::OperandCosts` (30:
  placing the ray, marking the bounds), each weighed by the share of the node's rays that reach its bounds (their
  surface areas, as a tree's SAH weighs its nodes: the node skips the others), plus `CSGNode::MergeCosts` (130), fitted
  to balanced trees of 10 to 10^4 nodes (`csg_benchmarks.cpp`): the estimate is 0.55 to 1.6 times what the rays take
  (with 40 for the merge and nothing per operand it was a third to a quarter at every size; the sum of all operands'
  costs had estimated 576000 cycles for 10^4 unions of spheres that take 2500 to 5000). Crossings of the two operands
  within `sameCrossing` (`merge_spans.h`: 64 eps of the distance + 1) count as one, so surfaces that coincide (a
  hole's end in the face it is cut from, boxes side by side) leave no specks of spans between them; the layer's sweep
  takes its events the same way. A form's nearest test and its spans share their crossings; the flat-sided forms'
  shared part takes the rest of the test as a lambda (`polyhedronSpan`, `slabSpan`), as returning its lanes made the
  truncated pyramid twice as slow.
  A closed mesh (`Mesh::isClosed`: each edge between two vertex positions run along by as many facets one way as the
  other) is a solid: `Mesh::findSpans` collects every crossing of the line within its box through the KD-tree (all
  the leaves along it, the facet blocks without reach or culling; up to `Mesh::MaxCrossings` = 64, nearest first,
  then `knownUntil`), an entry where the facet faces the ray. A block's barycentric coordinates are off by their
  rounding, about eps times the lengths of the origin and the way to the point times the plane's norm (1e-3 for a cube
  10^4 away): lanes inside by more count, those within it decide by the watertight test (Woop et al. 2013, scalar: about
  1 in 100 lanes), so that a ray through an edge crosses once. Crossings at one distance count as one by their net way
  (none for a graze) where they lie on an edge (`Crossing::onEdge`: the watertight test's edge function exactly 0, the
  two facets of one surface), each for itself otherwise (two shells whose faces coincide are entered twice: counted
  as one, the ray was outside between them). A facet that lies in several leaves (a tree whose planes split the
  facets) counts once, also where the list is full and leaves it out (a table of 256 facets); the ray starts inside where it leaves the mesh ahead more often than it enters it (the winding
  number, not clamped: meshes that pass through themselves count as one solid, a fold that turns the surface inside out
  as none). Costs (`mesh_benchmarks.cpp`): 2.2 to 2.4 times a nearest hit for coherent rays, 1.3 to 1.6 times for
  incoherent ones. CSG forms borrow meshes (the resources hold them, other objects and operands share them): a hit on
  a borrowed operand names the CSG form as its node, and a ray that starts on the CSG form hands its borrowed operands
  `originIds.y` = their form, which the mesh takes as a start somewhere on it (the crossing nearest to the start within
  1e-4 of the box's extent is its own).
  `CSGLayer` (Mostajabodaveh et al. 2017) is the union of many positive solids without the union of many cutouts, for
  thousands of operands: `CSGLayerOperand`s, each a finite solid of its own placed by nothing, by its translation and
  uniform scale (one `Float4`) or by the two matrices where it turns, stretches or mirrors. They lie in a KD-tree
  (`ObjectSAHKDTreeBalancer`, leaves of up to 4), which the ray traverses nearest first. The operands of a leaf give
  their spans, whose bounds are events in one sorted buffer (`MaxEvents` = 64), taken with two counters (inside a
  positive, inside a cutout: their Algorithm 1) up to the frontier, the nearest entry of the subtrees still deferred, so
  that the overlapping leaves give their events in order (those within `2 * sameCrossing` before it wait too: what
  crosses there in the deferred subtree may touch them); the first change of the inside that the culling sees is the
  hit, and the traversal stops there: a ray costs the operands along it up to its hit, not all of them. After a leaf the
  nearest subtree deferred comes next, not the latest (taken as a stack, a large positive deferred beside the cutouts
  held the frontier back until the ray had passed them all: 50000 cycles per ray into a box without 10^5 spheres, now
  2500). Events at one distance (within `sameCrossing`) count together (touching and coincident surfaces are no
  surface), an operand the ray
  starts in counts as entered (its span from negative infinity: such events are taken at once, whatever the frontier,
  which is no number beside them, and together), a full buffer drops its farthest events and looks again
  from just before them (`beforeCrossing(knownUntil)`). The operand within a layer is an index in the low bits of
  `SpanBound::operands` (`bit_width(n - 1)` of them), its form's bits above it: nodes and layers nest within each other
  as far as `SpanBound::OperandBits` (32) go (`Form::getOperandBits`). Its bounds are its positives'. Costs:
  `CSGLayer::TraversalCosts` plus its tree's SAH cost per ray through the root box, an operand's its form's plus
  `CSGLayerOperand::SweepCosts`. `csg_benchmarks.cpp`, from 10 to 10^5 operands: a plate with spheres on it or cut out
  of it 400 to 800 cycles per ray, a box without a 3D grid of overlapping spheres 600 to 2500 (balanced trees of CSG
  nodes, up to 10^4 operands: 700 to 4000 and 1000 to 48000); 170 to 230 bytes per operand (300 to 370 with matrices,
  450 to 500 in CSG nodes), built in 65 ms at 10^5. A ray may hit the layer elsewhere than the CSG nodes
  where two operands' crossings lie about `sameCrossing` apart (one of 4096 rays at 1025 cutouts: the plate's top
  2.7e-5 before a sphere, one surface to the nodes and two to the layer).
  `CutMesh` is a closed mesh without a `CSGLayer` of solids cut out of it: a landscape with cellars and tunnels. Its
  spans, operands and bounds are those of the `CSGNode` it is (the difference of the two), but its nearest hit doesn't
  take all of the mesh's spans: a ray that misses the cuts' bounds takes the mesh's nearest hit alone, one that meets
  them looks for the next one beyond the cut where that lies in a cut, and takes the cut's wall where the cut ends
  within the mesh. A cut whose top is flush with the ground opens it (`sameCrossing`). The mesh's facets keep their
  materials, the cuts name theirs beyond them. A hill of 299520 facets with a pit, a cellar and a tunnel takes 19 %
  more CPU time than without them, 1 % where trees stand on it.
  `csgFacets` (`csg_facets.h`) gives the facets of a finite node's or a layer's (up to 64 operands) surface: each
  operand's `formFacets`, placed, the parts kept that lie on the combined surface, by an inside test of their points
  against the other operands (the spans of a line through the point), a subtracted operand's turned around, a plane's
  those of a square across the node. A facet near another operand's box is tried at its corners and a grid of points
  (two steps apart, pi / detail of the form's extent each, and not farther than 0.4 of the operand's smallest extent,
  so that no hole slips through); where they differ, its edges' crossings are narrowed by bisection and the facet is
  cut along the line between them if the surface's crossing is straight there (within 0.05 steps, probed along the
  line), else halved at its longest edge and tried again: creases keep their place (a lens's rim, a hole's), flat
  cuts take few facets. A point of an operand's surface is the form's where the form lies just before it and not
  just beyond it (`isSurface`: 1e-4 of the form's extent along the facet's normal, the own operand taken as it
  should be there, a subtracted one the other way round), so surfaces that coincide count by what lies on their two
  sides and not by rounding: a face two boxes share is none, a cylinder standing on a box leaves its foot out of
  both, a hole as deep as its plate has no ends; of two operands with the surface facing the same way the first has
  it. An intersection's bounds stay the overlap of its operands' boxes (a lens of two spheres 1.6 apart is 1.2
  across, bounded 2 high): tighter ones from the facets wouldn't be conservative (facets lie inside curved surfaces,
  a part between a facet's points may be missed), and a bound that cuts into the form shows, a loose one only costs
  ray tests. The scene model's bottom anchor, where it showed, goes by the facets.
- `Mesh` loads `.off` files, builds per-mesh KD-tree, stores vertices/facets/normals/texcoords. `parseOFF`
  (`parse_off.h`) reads the file's text, vertices and triangles, by `std::from_chars` (a stream per line took 9.5 times
  as long); a file that doesn't read (truncated, a facet naming a vertex that isn't there, a vertex that is no finite
  number) gives a mesh without facets and its reason in the log. `loadFromObjFile` loads a Wavefront OBJ file
  (`parseOBJ`, `parse_obj.h`, into an `ObjModel` of `ObjFacet`s: `v`, `vt`, `vn`, `f` with polygons as fans and
  negative indices, `usemtl`, `mtllib`, `s`; other statements are skipped) with what it tells per facet: the texture
  coordinates of its `vt` (the mesh's own spherical ones where a facet has none; v up, as `HDRImage` has its rows),
  the normals of its `vn` (computed where a facet has none: flat without a smoothing group, smoothed within one as an
  OFF file's are, where a vertex's normal lies within 45 degrees of the facet's, so a position is one vertex per
  group; a facet whose `vn` point to the other side than its corners' order is turned around) and the number of its
  material (`facetMaterials`: 0 without `usemtl`, else 1 + the index in
  `getMaterials()`, in the order of their first use), which the mesh's hits carry (`FacetIntersection::material`, as
  a CSG form's operands do; a mesh without materials leaves it alone, one check per ray; the spans of a closed mesh
  as a CSG operand carry none). `removeDegenerateFacets` tells which facets it kept, so what the file tells per facet
  stays with its facet. The materials are `MeshMaterial`s as the libraries beside the file describe them (`parseMTL`,
  `parse_mtl.h`: `newmtl`, `Kd`, `Ks`, `Ke`, `Ns`, `Ni`, `d` / `Tr`, `illum`, `map_Kd`, `map_Ke`, the PBR
  extension's `Pr`, `Pm`, `map_Pr`, `map_Pm`, the opacity `map_d` and the normal map `map_Bump`, `map_bump`, `bump` or
  `norm`, an image's name after its options, of which `-imfchan` (the `ImageChannel` of `map_Pr`, `map_Pm` and
  `map_d`) and `-bm` (the normal map's strength) are read; a statement that doesn't read, a number that isn't finite or
  an option it leaves out is a warning in the log, and the material keeps the rest; a material no library describes has
  the defaults); what they mean as a surface is the scene model's (`scenemodel::materialOfMesh`), but for the two that
  are the mesh's shape, whatever material an object gives the facets and whatever its texture transform is:
  a material's cutouts (`setCutout`, a `CutoutMask`: a byte of opacity per texel, a point of a facet cut out where
  the opacity between its texels is below a half, glTF's alpha cutoff: leaves and needles as cards; the leaf loops
  ask it of each hit nearer than the nearest so far, `coverageAt`, nearest and any hits alike, so a cut-out part
  casts no shadow and shows what lies behind it; a mesh without cutouts takes one branch per leaf; a closed mesh's
  spans keep their crossings there and mark them, `SpanBound::cutOut`: the solid ends there, but a CSG form shows no
  surface, and the ray goes on to the next bound; of two surfaces that coincide the one that is there shows, of two
  cut-out ones the first stands. A form light's facets are what the cutouts leave of them) and its normal map
  (`setNormalMap`, a `NormalMap`: tangent-space normals as glTF and Blender have them, four bytes per texel;
  `bendNormal` bends a nearest hit's smooth normal by it (not an any hit's, a shadow ray's occluder: with the bend at
  every hit the Interior scene took 3.9 % more CPU time than without the maps, now 1.5 %, paired runs),
  `NormalMap::bend`, with the tangents of the facet's corners interpolated over it (`FacetTangents`) as bakers take
  them: MikkTSpace's (`computeTangents`: the directions in which u grows on the facets around a corner that share its
  position, normal, texture coordinates and side, averaged by their angles there), or a glTF file's own; the bitangent
  is the cross product times the side; so the bend doesn't jump at the edges of a smooth surface whose texture
  coordinates turn. They are kept for meshes with a normal map (or a file's own) alone. The normal stays where the
  texture coordinates tell no direction or the bent one would point to the facet's other side; a mesh without a map
  takes one branch per hit). Both sample between four texels as `HDRImage::sampleBilinear` does (`BilinearTexels`,
  repeated) and have mip levels (`TexelLevel`, after the image's texels, a third more memory) for the rays with an
  extent (Texture filtering above). `Resources::getMesh` loads them for an OBJ file (`loadCodedImage` with its
  alpha: PNG or JPEG files of `textures/`; an opacity of `-imfchan` all is the image's alpha where that isn't 1
  everywhere, else its luminance; one that cuts nothing out sets no mask). The parsers share
  `nextLine`, `takeNumber`, `takeWord` and `restOfLine`. A glTF file's images (`loadGltfImage`) come from one read of
  the file, kept until the build ends (`releaseGltfImageFile`, by the file's name, size and time): read and parsed per
  image, a model of 20 images was parsed 21 times. `loadFromGltfFile` loads a glTF 2.0 file (`loadGltf`,
  `meshes/gltf/`, into a `GltfModel`: an `ObjModel` with tangents and materials, so both kinds of file take one way from
  there, `setUpModel`): JSON (Boost.JSON) or a binary `.glb`, told by its content, buffers inside, beside it or in data
  URIs; the scene's meshes placed by their nodes' transforms, triangles, strips and fans, positions, normals, tangents
  and the texture coordinates of the set the material's images take (v turned around: glTF's runs down), sparse and
  normalized accessors, `KHR_texture_transform` where a material's images share one, `KHR_mesh_quantization`,
  `KHR_materials_emissive_strength`, `KHR_materials_ior` and `KHR_materials_transmission` (clear glass). Its materials
  are `MeshMaterial`s too (`gltf`: factors that multiply the images, the perceptual roughness), an opacity below the
  file's `alphaCutoff` is a cutout, blending one at a half. What it leaves out, it says in the log: skins, morph targets
  and animations (the mesh as it is stored), vertex colours, points and lines, other extensions. A file that needs an
  extension it doesn't know, or that doesn't read (every offset, count and index is checked), gives a mesh without
  facets and its reason in the log. The Sensors scenes' fir (157402 facets, 18 MB) loads in 0.3 s. The facets are
  the vertices and their indices alone (`facetCorners`; `getFacets()` builds the corners when asked, for the form lights
  and the scene model's areas). The facets' geometry nodes are one array (`facetNodes`): a `MeshGeometryNode` is 16
  bytes, the pointer to the mesh's `MeshFacetSource` (its vertices, indices and nodes), its index its place in the
  array, its corners the vertices'; a leaf entry's facet is its node's place too (`facetOfEntry`). The list of pointers
  to the nodes (`nodes`) is built for a tree's build and kept only by a mesh that tests facet by facet. Its leaf loops
  read the plane normals in `leafGeometry` order, component-wise in blocks of 8 (primitives' `FacetLanes`,
  `FacetNormalsBlock`), and test a block at once with `intersectionsHavel` (`nearestIntersectionHavel`'s steps
  lane-wise). Its dot products are explicit FMA chains, so results can differ from the single-facet test in the last
  bits. What a hit reads of its facet is one `FacetSurface`, a cache line (two in double precision): the first corner's
  smooth normal with its texture coordinate u in w and the other two corners' differences from it (the barycentric
  interpolation's own subtractions, done once), the three v the same way and the length of the facet's plane normal; the
  flat normal is the first plane of the hit's lane in the block, which the leaf's loop has just read, per that length
  (the value `normalize3` gives), the node `&facetNodes[facet]`. The planes per facet (`planeNormals`) and what the
  surfaces are computed from (the vertices' normals, the flat, smooth and weighted normals) are released after the
  set-up (`setSurfaces`, which every builder ends with): a mesh with a tree and a traverser has its planes in the blocks
  alone and computes a facet's anew where it needs them (`facetPlanes`: a bound of its spans, another tree's blocks in
  `setTreeBalancer`); one that tests facet by facet keeps them, and a deformed one keeps all but the smooth normals,
  which `computeNormals` then writes into the surfaces (released after every frame, the dragon's frames took 3.5 times
  as long). 175 bytes per facet with the object SAH (the dragon: 64 the surface, 48 the blocks, 23 the tree, 16 the
  indices, 16 the nodes, 8 the vertices; 347 before, when a hit read four arrays, the corners were kept beside the
  vertices and the nodes were 24 bytes with a list of them: its incoherent rays take 5 to 7 % fewer cycles, a
  deformation's frame a tenth less), 349 where planes split the facets (3.5 leaves per facet; 531 before):
  `Mesh::getMemory()`, the benchmarks' `--only=memory`. The surfaces stay per facet: per vertex they would be three
  lines per hit again, and the normals and texture coordinates are per corner (the 45 degrees, the spherical
  coordinates' seam, an OBJ file's own). `deform(positions)` moves the vertices and brings the bounds, the normals and
  the KD-tree along: it refits the tree (`KDTreeRoot::refit()`; all in all about 5 % of a large mesh's build) where each
  facet lies in one leaf (`ObjectSAHKDTreeBalancer`), and builds it anew where its SAH cost per the root box's area
  exceeds `RebuildCostRatio` (1.25) times that of the last build, after `MaxRefits` (32) refits, or where planes split
  the facets. The cost alone isn't enough: a tree built while the mesh was bent can get cheaper as it unbends and still
  be far worse than a new one. Then comes `Scene::updateSceneGraph` with the objects of the mesh, which takes their
  bounds anew; both in the work queue, not while rays are traced. A facet that loses its area gets zero planes, which no
  ray hits. `buildCubeMesh`, `buildPlaneMesh` and `buildTriangleMesh` take a traverser and a balancer like
  `loadFromOffFile`; without them the mesh has no KD-tree and tests every facet (also after `setTreeBalancer`).
  `buildLoftMesh` is the convex hull of two convex outlines at y = -1 and 1 (each edge with the other outline's point
  farthest out along its normal, the edges merged by their normals' angles; caps as flat fans), kept in its coordinates:
  a spot's housing between a disc and a rectangle, or with a tilted top or barn doors' slabs
- `FacetIntersection` -- model-space intersection data (position, geometric normal, tex coords, the leaf form and the
  material a CSG operand names, the ray's footprint in the texture and its width on the surface where the material takes
  them)
- `SceneIntersection` -- world-space data (smoothed normal, reflection direction, parent object ref)

### KD-Tree (`geometry/partitioning/`)

Balancers (all extend `KDTreeBalancer`):

- `ObjectSAHKDTreeBalancer` -- splits the geometry at its boxes' centers by exhaustive SAH, a bounding volume hierarchy
  in the KD-tree's layout: each geometry node whole in one leaf, the children's boxes may overlap (the default: the
  meshes', `Resources`, the scene's, `raytracerui`'s `main.cpp` and `TreeBalancerChoice`, and the spots' loft
  housings', `SceneCompiler`). Where planes split a mesh, its facets lie in about 3 leaves each; so these trees have a
  third of the nodes, build in a third of the time, can be refitted, and rays take up to 27 % fewer cycles in them. A
  scene of 8000 objects (`scene_benchmarks.cpp`) builds in a third of the time and its rays visit 5 to 16 % fewer
  nodes; the Cornell box, whose walls planes split into many leaves, renders in 15 s CPU instead of 24 (more node
  visits, but each object tested once), Lighting and Showcase as before
- `PlaneKDTreeBalancer` -- base of those that split space by a plane; what straddles it goes to both sides:
    - `BruteForceSAHKDTreeBalancer` -- exhaustive SAH
    - `FixedIterationsSAHKDTreeBalancer` -- bounded SAH iterations
    - `MedianKDTreeBalancer`, `ArithmeticMeanKDTreeBalancer` -- simple split strategies
    - `MaxAxisKDTreeBalancer`, `RotatingAxisKDTreeBalancer` -- axis selection strategies

Balancers build a temporary pointer tree (`KDTreeNode`, `KDTreeNodeChildren`) and flatten it into `KDTreeRoot`:
inner nodes depth-first in parallel arrays (`childBoundings`, one cache line per node, and `childLinks`), leaves as
offset/count ranges into `leafGeometry`. A `KDTreeLink` is an inner-node index or a leaf index with `LeafFlag` set.
`GeometryNodesTraverser` gets each leaf's geometry as a `GeometryNodeSpan`. The build also collapses the tree into
`wideNodes` (`KDTreeRoot::buildWideNodes()`): each `KDTreeWideNode` holds an inner node's descendants three levels
down (2 to 8 lanes of `KDTreeWideLanes` = `Float8`, boxes component-wise, depth-first with child A first), so one SIMD
test (`overlappedLanes`) covers three levels; it shares the binary tree's leaves.

From 1024 geometry nodes on, the threads build a tree together: level by level (OpenMP 2.0 has no tasks), small subtrees
at once by one thread. The SAH balancers sort indices by integer keys (`IndexedValue`, `sortByValue`: a stable radix
sort from 512 values on) and sweep the geometry's boxes, computed once per node. The tree doesn't depend on the number
of threads. A mesh's leaves hold up to 16 facets unsplit (`KDTreeBalancer::buildParameters`: tested in blocks), the
scene's 2 objects (`DynamicKDTree::MaxLeafSize`: tested one by one, each in its own space); above that the SAH decides.

`DynamicKDTree` keeps the scene's pointer tree between frames. The traversers test the nodes' boxes, not split planes,
so it updates like a bounding volume hierarchy: `update(moved)` takes the moved geometry out of its leaves (found by the
boxes the tree knows), shrinks the boxes above, puts it back whole where the tree's SAH cost grows the least (branch and
bound, Bittner et al. 2013) and flattens the tree anew. The balancer builds the tree anew where its cost grew beyond
`RebuildCostRatio` (1.25) of the last build's or an insertion could exceed `KDTreeRoot::MaxDepth`, and where more than
`RebuildMovedShare` (a quarter) of the geometry moved at once: of 8000 objects an update takes 1 to 2 M cycles plus
about 0.5 M per percent moved (12 to 13 M at a quarter, 45 to 60 M for all), the object SAH's build 15 to 20 M, and the
rays visit no more nodes in the built tree (refitting, `KDTreeRoot::refit()`, isn't needed for that: a build is
cheap enough, and its tree doesn't degrade). Rays hit the same as in a new tree.

What a ray hits doesn't depend on the order in which the objects are tested, nor on its reach (but where two objects
are hit at exactly the same distance, the first one tested has the hit: the pixels along the edges where the Cornell
box's walls meet change with the balancer). `SceneObject` starts a
ray from its own surface at the hit's object-space vertex, unmoved, and its form leaves out where the ray starts
(`originIds`, a mesh by the origin's facet); other objects leave out nothing, also if they share the form. Keep it so:
an offset along the ray would depend on the reach that other hits left.

Traversers (template on intersection type):

- `NaiveKDTreeTraverser<T>` -- depth-first with an explicit stack (nearest queries: the child the ray enters first,
  the other deferred; any-hit: child A first), skips a subtree when the ray misses both child boxes, early exit for
  any-hit queries
- `WideKDTreeTraverser<T>` -- the same queries over `wideNodes`, under half the node visits; meshes and the scene
  (`raytracerui`'s `main.cpp`) use it (nearest: the hit child entered first, the others deferred with their entry
  distance and dropped on pop when beyond a hit; any-hit: lane order, which visits the leaves in the naive traverser's
  order)
- `VoxelizationKDTreeTraverser<T>` -- debug view: intersects the leaf bounding instead of their geometry

### Shading (`shading/`)

- `SceneShader` -- scene-level: background shader, ambient light (a radiance from all directions, which a diffuse
  surface reflects times its diffusion; a hit that traces diffuse rays takes what they gather instead; its RGB
  upsampled, or one of the scene's colour spectra times a scale, `setAmbientLight`: D65 through a measured colour, a
  lamp's, a band's or a measured emission's spectrum), light collection, shadow
  computation. Shadow rays pass transmissive objects (what their specular lobe and diffusion leave, and the absorption
  along the straight chord; nothing with photons where the glass bends the light, `bendsLight`: that light is
  theirs, `addCaustics`). What lies in glass or water (`ObjectGeometry::isFilled`: a solid, or the space under an
  endless plane) has its light straight through the one surface and the water above it: any light is bent there, and
  photons would show a pool's whole ground in their noise. Something opaque inside such an object, or behind a surface
  it has no exit from (a disc as a pane), blocks the light (`findOpaqueInside`, along the chord), what lets light pass
  in there is passed as if it weren't there. The shadow cache's occluder blocks a ray only where its own hit is opaque
  (an object with a frame and a pane). A surface seen from inside its object gets no light from outside
  (`sampleLighting`: a shadow ray starts where it leaves the object, so it wouldn't find it). Area lights get up to
  `areaLightRays` shadow rays:
    - a sphere light (`LightInfo::radius`) to its visible cap (`SphereLightCap`: points of the disk the cap projects
      to, lifted onto it, and their density per solid angle), lighting by its exact form factor, also where the horizon
      cuts it (Snyder 1996), times the lit fraction of the rays, each weighed by its cosine per density (ratio
      estimator); without samples one ray to the cap's center, or to the middle of the part above the horizon
      (`halfAngleSum`: half the sum of the center's elevation and the angular radius, from their sines); rough
      surfaces get its highlight from the same rays with the sphere's radiance (the intensity over its cross-section),
      or without samples from its center with the lobe widened by its size (Karis 2013)
    - a box light (`LightInfo::halfExtents`, `orientation`, `emittingFaces`; a zero extent gives a rectangle) to the
      area of its emitting faces that the hit sees, clipped at its horizon (`BoxLightFaces`: the box's corners in
      lanes, then each face's polygon in a block of its own, a corner per lane: its triangles and the form factor's
      edges are its corners one and two lanes on and one back, gathered, the edges' angles by the library's vector
      `atan2`; the triangles and edges in the faces' own coordinates, so that they stay precise for faces far away for
      their size, and a face less than a hundredth of its distance across by its far field, its area at its centroid,
      where Lambert's terms would cancel into rounding). Their radiance lights
      by the exact form factor (Lambert's polygon formula) times the lit fraction of the rays, each weighed by its
      irradiance (ratio estimator, Heitz et al. 2018); rough surfaces get the highlight from the same rays (light
      sampling), or from a representative point per face without samples (Karis 2013)
    - a box, disc or tube light with a surface (`LightInfo::surface`, a `LightSurface`: an image per glowing face
      of a box, `LightInfo::faceIndex`, upright as seen from outside, u to the right; a disc's in its square, a
      tube's around its side, its caps plain; and a honeycomb on a box's faces, a disc and a tube,
      `honeycombSlope`, the cut-off angle's cotangent, each face's along its normal, a tube's side along its
      normal there, by the slopes along and around the axis; the images turned by `setRotation`, counterclockwise
      seen from outside about each face's middle, black where a turned image doesn't cover its face, a tube's about
      its axis): each shadow ray carries the image's factor at the
      point it ends at and the honeycomb's towards the hit (`factorsAt`, 8 points at a time: the peak channel
      weighs the sample, a coloured image's colour goes through the context's reflectance spectra per the peak,
      `goboShare`, as a spot's gobo), in the estimators above: the form factor times the samples' mean factor. The
      image times its scale (`scales`: 1 per its mean over the face, a disc's over its circle, for an image that
      distributes the light, a screen; 1 for one that filters it, a slide, whose values count up to 1, `most`).
      Black texels take no ray; no early stop in previews (the factors differ by the point); without samples the
      factor at the nearest point or the outline's centroid. The glowing object shows the image by the direction
      (`Raytracer::trace`, `surfaceEmittance`, not inlined), and `lightPointDensity` gives the glossy rays the
      radiance of the point they hit (`SceneShader::surfaceShare`). The cutoffs take `radianceBound()`. An image
      of contrast (`spreadByImages`: the mean of its squared values over the glowing area at least
      `MinContrast` = 4 times the squared mean: black but for small bright parts; the scene model calls it once
      per light) takes half of the shadow rays' points by its brightness: a table per part (a box's faces, a
      disc, a tube's side and caps) of the image's texels pooled to at most `MaxCells` = 256 per side, each
      cell's weight the image's mean over 4 points per texel (so the fringes that bilinear filtering gives a
      bright texel have weight too) times the cell's area, rows and columns by their sums (`intervalOf`,
      `common/interval_of.h`, which the environment's sampler shares); the other half by the form factor as
      before, and every sample weighed by the mixture's density per solid angle (`samplePoints`,
      `densitiesAt`; `lightPointDensity` and `shapePointDensity` give the glossy rays the same). A panel with a
      bright spot of a 256th of its area: a deviation of 0.14 of the mean between seeds with 16 rays for 1.00
      (`SceneShader_test`). Images below that contrast sample as before, byte for byte (with the table the
      Light Textures scene's natural images took 27 % more CPU time for 5.6 % of noise against 5.2 %). Lights
      without a surface test one pointer (the check scenes, Light Shapes and Spots byte-identical); the table's
      part of `samplePatchLight` and of the densities are functions of their own, not inlined (`tablePatchPoints`,
      `tableDensity`, `tableDirectionDensity`)
    - a form light with a surface: one image on its form by the form's own texture coordinates (a sphere's
      around its axis, an OBJ mesh's, a CSG form's operands'), repeated, the rotation a shift along u
      (`FormLightGeometry::surfaceAt`: a ray test per sample, from just before the point where the shadow
      ray ends; plain where it misses the form). Convex forms take the factor in `samplePatchLight` as disc
      lights do, the others in `sampleSurfaceLight` (the ratio estimator's lit share weighed by the factors, a
      tree's samples times them; no early stop in previews; without samples the factor where the ray to the
      middle meets the form, or through a ring's hole at the fixed point that lights the most). No honeycomb.
      An image of contrast over the facets (`weighFacetsByImage`, `weigh_facets_by_image.h`, which the scene
      model calls once per light: the image's mean per facet, at 64 points of a facet emitter's facets, 8 of a
      tree's and 64 where those differ; the facets' means squared at least `MinContrast` times their mean's
      square) picks the facets by its brightness too: a facet counts 1/2 (1 + its mean per all facets' mean)
      times its light, half by the image and half as before, so that no lit facet goes without samples
      (`FacetEmitter::weigh`: the picks by the weighted form factors, the ratio estimator's lit share over the
      samples' weights, times the weighted form factors' sum, `View::weightedSolidAngle`;
      `FacetTreeEmitter::weigh`: the leaves' weights and the nodes' areas times it). The weights are per facet:
      an image finer than the facets gains little. A cylinder mesh with two bright stripes of an eighth of its
      turn, 16 shadow rays (`SceneShader_test`): the squared error 0.42 of the form factors' with 400 facets,
      0.04 with the tree of 800. Other images, and lights without one, sample as before, byte for byte
    - a light with a surface may glow brighter at its middle than at its edge (`LightSurface::falloff`, on box, disc,
      tube and form lights): its radiance towards a direction at the angle theta to its normal is
      L (n + 2) / 2 cos^n(theta), 0 an even glow, with the same power for every n (`falloffAt`), so that a mesh as a
      light shows its relief. One more factor in `factorsAt`, by the form's smoothed normal (`surfaceAt`), in the
      glowing object and in the densities for the glossy rays; `radianceBound()` is its (n + 2) / 2. What it costs is
      the ray test per sample, so `factorsAt` is told which lanes are asked for (`takenLanes`: the hits of diffuse rays
      sample one or two of a block's 8, and all 8 were tested: 118 s of CPU time for 107 with 24 such lights), and the
      first shadow rays decide as for an even light (`onlyFallsOff`: no image, no honeycomb: a hidden light is hidden;
      of one seen whole the first block's points tell the falloff's mean, a box light takes all its rays there; 107 s
      to 96). A ray without a direction, a lane without a sample, meets nothing: as no number it went through all of
      a mesh's facets, 20 times a preview's time. The noise between two seeds of the Mesh Lights and Form Lights
      scenes in previews: 2.3 and 2.4 % even, 2.5 and 2.6 % with n = 1, 2.8 and 3.0 % with n = 2; their CPU time a
      third and a sixth more with n = 1 on every light
    - a directional light (`LightInfo::direction`, a distant light like the sun: its emittance is its irradiance,
      without falloff, times its `shade`'s share at the point where it has one, clouds' shadows) into its cone
      (`setAngularRadius`, which keeps the sine and cosine the hits take; uniform in solid angle), lighting from its
      direction; its highlight is the lobe widened by the cone (Karis 2013), and it has no emitter. One that shows its
      disc (`LightInfo::showsDisc`: a sky's sun, or a scene's own) shows it in the background to the rays that aren't
      glossy (`Raytracer::trace`, `SpectralContext::discs`: its emittance spread evenly over its cone,
      `angularSolidAngle`; a direction lies in it by its chord to the middle, as the angle's cosine has no digits for
      half a degree and made the disc up to 1 % too large or small; a sky's sun, `LightInfo::limbDarkened`, is darker
      and redder towards its rim, see Sky), and mirrors leave the highlight to that disc; glossy and diffuse rays skip it, the light's
      highlight and shadow rays are its light there. In a mirror or behind glass it has a guide of its own for the
      denoiser (`discLight`, `PixelFeatures`), which spread its one or few pixels over the surface as a white blot
    - a spot light (`LightInfo::spot`, `SpotLightGeometry`: a Lambertian emitter, a disc or a rectangle, in a closed
      black hull whose only opening is the shutter, a disc or a rectangle `length` in front of it, coaxial and parallel
      unless tilted (`shutterTilt`, the shutter's own frame); the light's position is the shutter's center; optionally a
      honeycomb in the shutter, `honeycombSlope`, averaged over its cells, a thin lens filling it (`lensPower`: the
      emitter's outline projects sharp at its focus), barn doors in front of it (a rectangular opening, the flaps from
      the shutter's bounding rectangle), a colour gel (any light's, `LightInfo::gel`: the `SpectralContext`'s light
      spectrum times its reflectance spectrum, or a measured gel's transmittance, `gelSpectrum`,
      `SpectralContext::emittanceOf`) and a gobo (`gobo`, a `SpotGobo` of `Resources::getGobo`: a transmission per
      channel in the gate over the emitter or in the shutter's plane, `goboPlane`, the samples carrying it like the
      honeycomb's, `goboAlong` in lanes: its peak channel weighs the sample, a coloured gobo's colour
      (`GoboTransmission`: each channel's transmission) goes through the context's reflectance spectra as the gel does,
      per its peak's (`goboShare`), a grey one, `isColored`,
      skips that) and a mirror lining the hull (`hullReflectance`, a measured reflector's spectrum in `hullSpectrum`,
      `SpectralContext::hullReflectanceOf`; `SpotHull`: its walls in the spot's frame as a cone between discs or the
      planes of the outlines' loft, 8 rays at a time traced through up to `MaxTracedBounces` = 16 mirror bounces, which
      a narrow cone takes to let all the light out: 32 add 0.16 levels to the Spot Reflectors scene for 28 % more CPU;
      between rectangles behind an untilted shutter without a lens, `mirrorImages`, the paths of up to `MaxImageBounces`
      = 3 as exact mirror images instead: the patch's `images`, the emitter and the walls mirrored by the walls before
      seen from the hit, searched bounce by bounce)) to the part of the opening through which the hit sees the emitter
      (`SpotLightPatch`, a polygon in the shutter's plane (`LightPolygon`: the corners in blocks of 8 and their count,
      which the helpers that build and clip a polygon take): the emitter seen from the hit, or through the lens from its
      image, projects onto the shutter's plane scaled and shifted, so the part is a 2D intersection, rectangles exactly,
      discs as polygons of 32 edges and their area, two discs' lens from its arcs; a tilted shutter, with or without a
      lens, takes the emitter's polygon projected from the hit (or from its image), clipped by the shutter's edges, or
      the shutter's polygon projected onto the emitter where the hit lies about in focus; the barn doors' opening clips
      as seen from the hit; clipped at the horizon: its corners, crossings, arcs and triangles 8 at a time in `Float8`
      lanes, around the center of the smaller of the emitter's image and the shutter, so that they stay precise; its
      edges' products around its centroid, a part less than a hundredth of its distance across by its far field, as the
      box lights' faces: a tiny emitter otherwise lit up to ten times too bright, in rounding noise). It lights by the
      part's exact form factor times the lit fraction of the rays (ratio estimator, with the honeycomb's transmission
      along each), which end at the part's points in the shutter: inside the hull the light's way is known. The mirror
      images add their form factors times the reflectance to their bounces (the samples spread over all parts); the
      bounces beyond the images, all of a curved hull's, add as many rays again, uniform over the opening and traced
      back (`SpotHullWays`), those that meet the emitter after a bounce a plain Monte Carlo estimate
      (`tracedIrradianceBound` tells where they are too dim to trace); without samples (Whitted) the same 64 points of
      the opening for every hit (`HullQuadraturePoints`), shadowed as one: no noise, 0.15 to 1.2 s for the Spot
      Reflectors scene. Rough surfaces get the highlight from the same rays, weighed against the glossy rays (multiple
      importance sampling), or from a representative point without samples. The beam's soft edge comes from the sizes
      alone. A point emitter (no area) lights a hard-edged cone, its intensity along the axis times the cosine to it
      (`pointEmitterFactor`), in the point lights' lanes; behind a tilted shutter, a lens (through the point of the lens
      its light passes, a parallel beam where the emitter lies in the lens's focus) or barn doors one by one
      (`pointEmitterIncidence`). The spot's emitter object is its opening (a disc, or a flat box's top face) or its
      housing (a capped cone, a truncated pyramid or a loft mesh from the emitter's outline to the shutter's, with a
      tilted top and the barn doors' flaps as slabs), glowing from its top cap (`TopCapShader`, a tilted cap by its
      normal): its radiance depends on the direction, the emitter's where the ray traced on into the hull (bent by the
      lens) meets it, black elsewhere, from behind and where barn doors hide it, times the honeycomb's transmission
      (`SpotLightGeometry::openingView`: the factor, the gobo's color and the bounces, which `openingShare` turns into a
      spectrum, applied in `Raytracer::trace` with the ray's origin; `lightPointDensity` takes the same on the part of
      the opening the shadow rays spread over). A spot lights nothing of its own luminaire (the opening's back faces the
      emitter): `sampleLighting` skips it there, the lanes' own spot by its lane
    - a disc or tube light (`LightInfo::shape`, `ShapeLightGeometry`: a Lambertian disc glowing from its front or both
      sides, or a closed cylinder glowing from its side and caps) by its outline seen from the hit (`SpotLightPatch`: a
      uniformly glowing convex shape lights as its silhouette does: the disc's polygon in its plane, the tube's
      silhouette, the convex hull of its caps' polygons projected onto the plane through its axis facing the hit, or the
      cap facing a hit beyond it whose distance from the axis is within the reach of the cap polygon's corners (1.0032
      radii: the polygon has the disc's area; nearer the axis, corners would lie behind the hit and project to the
      wrong side); the hull without sorting the corners, `tubeHull`: each cap's corners project in their order around
      it, corner by corner at the same height across the axis, so the hull is one cap's arc from its lowest to its
      highest corner and the other's back, scanned for left turns), lit as a spot's part (`samplePatchLight`: the
      exact form factor times the lit fraction, the highlight from the same rays weighed against the glossy rays,
      `shapePointDensity`); the shadow rays end at the disc or where they enter the tube (`tubeEntries`). Its emitter
      object is a `Disc` or a `CappedCone`
    - a form light (`LightInfo::form`, `FormLightGeometry`: any form but the plane, scaled and rotated by a matrix, its
      surface Lambertian, a disc's front), by its kind of form:
        - convex (`ConvexEmitter`: sphere, disc, capped cone, round cone, rounded cylinder, round box, all the hull of
          balls around circles and a box's corners, and the quartic sphere): by its outline, as disc and tube lights.
          `SpotLightPatch::formOutline` searches the points that lie farthest out in 32 directions as the point sees
          them (Dinkelbach's iteration, 8 at a time); mostly within 1 % of the exact light, within 1 % of a full sky at
          1 cm from a form of 30 cm. 5000 to 10000 cycles per hit
        - a torus, capped torus or link (`TubeEmitter`, `SurfaceLightView`, `sampleSurfaceLight`): shadow rays to points
          of the tube's surface that face the hit, even in the angle the tube is seen under and along it by the squared
          distance to its center line, where it is near half of them by that to its surface. The irradiance without
          shadows is the mean of fixed points all along; the rays end at the points, so that the ring hides its own
          parts. Within 0.5 % from a tube's thickness on, 1 to 3 % of a full sky at the surface. 7000 to 20000 cycles
        - flat-sided (`FacetEmitter`, also `SurfaceLightView`): a box, a truncated pyramid, a slab solid, a mesh of up
          to `MaxFacets` = 576 facets, whose exact form factors (8 facets at a time) pick the rays' facets
        - a mesh with cutouts lights by what is left of its facets (`Mesh::getCoveredFacets`, which `formFacets` takes
          too): `addCoveredParts` quarters a facet that is cut out in part, again and again, keeps the parts that the
          mask covers whole and leaves out those it doesn't cover (`CutoutMask::coverageWithin`), down to a share of the
          mesh's area, where a part's middle decides; so its area, its power and the points of its shadow rays are the
          leaves' alone. A mesh that is cut out whole is no light
        - a mesh of more facets (`FacetTreeEmitter`, Conty Estevez and Kulla 2018, "Importance Sampling of Many
          Lights with Adaptive Tree Splitting"): a tree 8 wide over the facets, each node
          its box, its power (the area) and the cone of its facets' normals; a sample descends by the children's
          weights as the hit sees them (the power times the cosines' bounds per the squared distance, the box a
          sphere; computed once per hit and node, kept in the view), picked by one variable of its own
          (`sequencePoints1D`) and stretched again at every level, then takes a point of the leaf's facet: evenly
          on the facet, or on a near one in its solid angle (Arvo's spherical triangles), with the density of the
          whole descent. The descent starts from a cut through the tree (`View::cutWeights`: the root's children,
          and in place of up to `MaxSplits` = 7 of them that are near for their size, their radius at least half
          their distance, the ones that may bring the most first, their children: the paper's splitting, with
          the hit's samples spread over the cut instead of more samples): near a mesh the samples bring 6 to 18 %
          more evenly (the deviation of a sample per the mean 0.44 to 0.36 and 1.01 to 0.95 near a cylinder's
          mesh), the Mesh Lights scene's noise and time stay (7.2 % between two seeds, paired 1.000). An
          estimate by importance sampling, not the ratio estimator (the irradiance without
          shadows isn't known): the fixed points' mean is its bound for the cutoffs. A dragon of 100400 facets
          within 1 % of a reference by diffuse rays; about 250 ns per sample for the descent; a preview of the
          Mesh Lights scene 0.75 s for 0.15 s glowing only, its noise 13 % for 33 % (lights a quarter the size:
          20 % for 144 %)
        - an open mesh (`Mesh::isClosed` false: a sheet, a bowl) has each facet twice, once turned around
          (`FacetEmitter::of`): it lights from both sides, as it glows, and its area counts both
        - Goursat's surface, also a `FacetEmitter`: 288 facets between points of it (576 where it is open), their light
          scaled by the surface's area per theirs (`areaScale`), the rays through their points ending at the surface
          itself (`SurfaceLightView::onSurface`). Mostly within 3 %, 7 % at worst, 4000 to 9000 cycles
        - a lathe, the same way: its segments turned in as many steps as fit 576 facets (3 to 24), their light scaled by
          the area of 96 steps per theirs, the rays ending at the surface; the depth twice the chords' sagitta
        - a finite CSG node or layer, the same way: the parts of its operands' facets on its surface (`csgFacets`), of
          as many steps around a full turn as fit 576 facets (48 to 4), scaled by the area of 96 steps per theirs, the
          depth twice what the spans along the facets' normals tell; flat operands leave flat facets (no depth, no
          scale: a flat-sided form). Where the areas differ by more than 10 % (the facets too coarse for its holes: a
          plate with 3 x 3 holes), the facets of 48 steps light by the tree (`FacetTreeEmitter`); no light for an
          infinite one. A tube along a path (the scene model's, a layer of capsules) is one light this way. The Forms
          scene's lens, death star, box with a hole and cut sphere within 2 % of a traced reference, 14000 to 20000
          cycles per
          hit with 16 samples (Goursat's surface 22000 to 47000 measured the same way, a notched box of 24 facets 1000)

      `emittingArea` is the area of a convex solid that sends as much light: integrated once when the light is built
      (0.2 to 1 ms), without what a ring shines at itself. The emitter object has the light's own form; where the glossy
      rays meet it, `shapePointDensity` gives the density of the outline's or the surface's point. The irradiance costs
      more than the few shadow rays at the hits of diffuse rays: with more than `AlwaysSampledLights` = 4 lights, a ray
      into a disc, tube or form light's middle tells there whether it is probably hidden, and then only a quarter of the
      hits sample it, four times as bright (`shapeLightWeight`: the same mean, 3 to 5 % more noise; half the render time
      in the Form Lights scene, whose lights (20 then) hide from each other)
    - a photometric light (`LightInfo::photometric`, `PhotometricLightGeometry`): a point light whose intensity follows
      a measured profile (`PhotometricProfile`: an IES LM-63 file read by `Resources::getProfile`, which logs why one
      doesn't read (`parse`'s error: numbers that aren't finite, angles out of order or beyond a turn, another type),
      its candela table per its peak, its symmetry from its angles, bilinear in them, 8 directions at a time;
      `PhotometryType`: type C's vertical planes turn about the axis, its nadir, type B's about the line across the
      beam, type A's about the upright line, right and up as the beam goes), dimmed by the file's tilt data (included or
      in a file of its own in `data/ies`; `tiltFactor`, once per light by its axis's angle from straight down, whatever
      the lamp's geometry); one by one through `pointLightIncidence` (not in the point lights' lanes). With a size
      (`LightInfo::shape` too: a `ShapeLightKind::Rectangle` or `Ellipse` across the profile's axis, `radius` each way
      along `tangentU`, the profile's plane C = 0, and `halfLength` along `tangentV`) it is an area light: each point of
      the opening sends the profile's light, so the radiance towards a direction is the intensity there per the
      opening's area as seen from there: the light's emittance (the peak's intensity per the area of one side) times
      `PhotometricLightGeometry::radianceFactors` (the profile's share times the tilt's factor over the cosine to the
      axis, which counts as at least `PhotometricProfile::MinOpeningCosine` = 0.1: edge-on the area seen goes to 0;
      what that leaves out of the profile's intensity beyond 84 degrees from the axis, `restFactor`, the opening's
      middle sends as a point light, `sampleLighting` through `addOpeningRest`, only where the profile sends
      light there, `PhotometricProfile::lightsEdgeOn`, and the hit lies that close to the opening's plane,
      `mayHaveRest`, a squared cosine per hit: the far field is the file's at every angle). Far away it lights as
      the point light,
      close to it softer and dimmer. It lights as a disc light does (`samplePatchLight`: the outline's exact form
      factor times the samples' mean factor towards the hit, as a spot's samples carry its honeycomb's transmission;
      without samples the factor of the direction from the outline's centroid), its highlight from the same rays
      weighed against the glossy rays (`shapePointDensity` gives them the radiance towards the hit). The cutoffs take
      the most the factor gets (`PhotometricProfile::openingRadianceBound`: at points of the table a quarter of a
      degree apart, once per file). Where the profile sends light against the axis (`lightsBehind`), the opening glows
      from both sides (`ShapeLightGeometry::twoSided`). Its emitter object (a `Disc`, a flat `Box`) glows by the
      direction too (`Raytracer::trace`, by a function that isn't inlined, `openingEmittance`: inlined into what every
      hit runs, the Lighting scene, which has no such light, took 1 to 2 % more CPU time): black from where the
      profile sends nothing, or with a `glow` at least that share of the emittance (`shownFactor`: a luminaire's
      diffuser, seen by the camera and in reflections; the shadow rays' light stays the profile's). The
      Luminaires scene's three flat openings cost what disc lights of their areas do,
      4 % more for the profile along each sample. The file's luminous opening
      (`PhotometricProfile::opening`, `PhotometricOpening::of`, `PhotometricOutline`: LM-63's width across the plane
      C = 0, length along it and height, in feet or metres, the signs telling the shape) is read by the file's
      version: since LM-63-2002 round shapes have two negative extents (and a third for the shapes with a height), the
      versions before one, and three sets of signs mean other shapes then (1995's sphere is 2002's circle standing
      along the axis, its ellipsoids are 2002's lying cylinders). It gives the outline across the axis and, with a
      height, the solid (`PhotometricSolidKind`: a rectangle's box, an ellipse's cylinder along the axis, a sphere
      or spheroid, a cylinder lying along the length or the width). An opening with a height
      (`PhotometricLightGeometry::solid`, a `PhotometricSolid`; the light has a `LightInfo::form` too, the solid as
      a convex form light: a round box of a hundredth's rounding, a capped cone, a sphere, scaled) sends from
      every point a direction sees the profile's intensity per the area the solid shows there
      (`projectedAreas`: the flat faces' areas times the cosines to them plus the root of a quadratic for the
      round part), per the area along the axis, which the emittance is the peak intensity per: far away the
      profile's light, whatever side faces the point; its sides glow by the direction. It lights by its outline as
      the convex form lights do (5000 to 10000 cycles per hit: the Luminaires scene with a bollard and a globe
      takes 27 s CPU for 12: the shadow rays; the outline's search is at most 6 % of it, 29.4 s for 27.7 s with
      one step in place of up to 12, so a box's, a sphere's or a cylinder's own outline wouldn't pay), with the
      factor along each sample; the cutoffs take the peak per the least area

  With `RaytraceBaseParameters::areaLightFirstRays` (0 in the library, 9 in the app's previews, 0 in its full
  renders), an area light whose first so many shadow rays at a hit all reach it or all don't takes no more there
  (`ShadowAgreement`): seen and hidden lights light as with all rays (the ratio estimator is exact for them),
  penumbrae keep all rays. Sphere, box, disc, tube and form lights, and spots without gobo, honeycomb and mirrored
  hull, and only where the hit takes no highlight from the light: a gobo's, a honeycomb's and the mirror images'
  transmissions and bounces differ by the point, as the highlight's BRDF does (taken from 4 rays, the Showcase's
  undenoised noise was 1.4 % higher, the Cornell box's 5 %). Not the environment, whose samples differ by its
  brightness, nor a light with an image or a honeycomb. A photometric light's opening, whose points light the hit
  by their directions, stops early where the first block's 8 points send about the same towards the hit (the
  least within a quarter of the most, `EvenRadianceSpread`): seen whole, the light is those 8 points' mean
  radiance times the form factor (the Luminaires scene: 31 % fewer shadow rays, 5 % less CPU time, the light
  +0.2 %, the noise between two seeds 4.54 % for 4.50 %).
  Previews 4 to 11 % less CPU time (Neon 8 %, Light Shapes and Form Lights 10 to 11 %), 0 to 14 % more
  noise before denoising (Light Shapes, whose large lights cast wide penumbrae that the first rays miss).

  Point and sphere lights fall off as the inverse square of the distance (their emittance is an intensity). The light's
  emissive object (`setLightEmitter`, which takes the light; only where it emits, `ObjectShader::emitsAt`: a box light's
  emitter emits from the light's emitting faces, `BoxFacesShader`, a spot's from its opening) shows in mirrors; the
  glossy rays of rough surfaces see it weighed against the shadow rays (multiple importance sampling), and skip it
  without shadow rays. Only these
  `LightInfo`s light the scene by light sampling: the emittance of any other object (meshes, emissive textures, boxes
  without a box light) makes it glow where it is seen, and it lights other surfaces only through their diffuse rays
  (`diffuseSamples`) and reflections
- `ObjectShader` -- per-object: 12 `MaterialShader` slots (diffusion, reflectance, specular, roughness,
  transmittance, refractionEta, emittance, subsurface, the mean free paths of subsurface scattering, and
  translucency, a thin surface's share of diffuse light to its other side, a film's thickness in nanometres,
  metalness, the share of the surface that is a metal of the diffusion's colour, and the normal; the last five may be
  null: none; `ObjectShader::Material`, with the subsurface method, the walk's anisotropy and the dispersion) + texture
  transform,
  its scattering group, and the materials that operands of its CSG form name (`setOperandMaterials`): every channel is
  sampled from the hit's material
  (`FacetIntersection::material`). `mayTransmit()`: whether any of its materials' transmittance may let light through
  (anything but a constant without absorption lengths), kept as the materials are set: a shadow ray's opaque occluder
  blocks it without a sample of the transmittance. A ray inside glass or water culls front faces, to find the way out;
  that goes for what light passes alone: `SceneObject` lets it see opaque things from outside (`cullingFor`), a pool's
  floor, a cork in a bottle's neck. Whoever asks whether a hit leaves a medium asks its object too
  (`frontfaceCulled(ray) && mayTransmit()`)
- `spectral::Dispersion` (`spectral/Dispersion.h`, `spectral/glass.h`) -- how a dielectric's index varies with the
  wavelength: none, Cauchy's law from an Abbe number (`abbe`) or a named glass's Sellmeier equation (`of`; `indexOf`
  and `abbeNumberOf` its n_d and V_d); `indicesAt(nd, wavelengths)` 8 wavelengths at once
- `SpectralContext` -- per hero wavelength: wavelengths, upsampling, `SignalContext`, ambient and per-light spectra;
  built once per subsample (and pixel context, with fewer than 8 subsamples) and frame
  (`SceneShader::createSpectralContext()`)
- Lamps (`LightInfo::banded`, `EmitterKind::Banded`): a spectrum by its integral (`spectral::CumulativeSpectrum`,
  every 0.5 nm from 300 to 1103.5 nm, and its integral again, less the quadratic of its mean over the visible range,
  so that its differences keep their digits: the mean over a tent is three lookups, 8 wavelengths at a time; scaled to
  luminance 1 by its mean in 1 nm steps against y-bar, so a brightness gives that luminance whatever the spectrum).
  `lampSpectrum` (`spectral::Lamp`, built once per lamp): the lines of low pressure sodium, mercury and neon (NIST's
  atomic spectra database, air wavelengths from 360 to 830 nm with their intensities; neon's 3p-3s lines alone, a
  sign's orange-red: all its lines give a pink) and the CIE's fluorescent (F1 to F12, FL3.1 to FL3.15), high pressure
  (HP1 to HP5) and LED illuminants (LED-B1 to B5, BH1, RGB1, V1, V2) of CIE 015:2018 (its data tables, CC BY-SA 4.0:
  linear between their 5 nm steps, 0 beyond 380 to 780 nm); `CumulativeSpectrum::narrowBand` a Gaussian of a peak and
  a full width at half maximum (an LED's; width 0 a line, a laser's); `CumulativeSpectrum::measured` a table as it is (a
  reflectance or transmittance: linear between its values, held beyond them, not scaled to a luminance).
  `sampleEmitter` takes the context's bandwidth. The glowing objects of lights that aren't RGB, or have a measured
  gel, show the light's own spectrum (`Raytracer::trace`:
  `SpectralContext::emittanceOf`, a sphere light's per its cross-section), not their RGB colour upsampled. In
  previews the irradiance records keep their pixel contexts apart (`IrradianceCache::separatesContexts`). An emissive
  material, the ambient light and a colour background of a lamp, a band or a measured emission take its spectrum as a
  colour spectrum added as light (`SceneShader::addColorSpectrum`'s `light`, with its luminance,
  `getColorLightLuminances`): such spectra count in the contexts' clamp weights and line concentration as banded lights
  do, so the firefly clamp, the irradiance records and the denoiser treat their lines alike
- `Shader<C, I, O>` -- template base for all shaders (Containment, Intersection -> Output)
- `beerLambertTransmittance()` (`beer_lambert_transmittance.h`) -- the absorption along a path through a
  transmissive material, for transmitted rays (`traceTransmission`) and shadow rays (`transmitShadowRay`)
- Concrete shaders: `ConstShader`, `HDRImageShader`, `HDRImageChannelShader` (one channel of an image as a grey
  value: a roughness packed in an image's green), `EnvironmentShader`, `SkyShader`, `IntersectionNormalShader`,
  `ColorSpectrumBackgroundShader` (one of the scene's colour spectra times a scale from every direction: a background
  picked as a measured spectrum, a lamp, a narrow band or a measured emission, times its brightness),
  `ColorEnvironmentShader` (a colour's shader, or stars', as an environment light), `SpaceShader` (a sky without air),
  `MultiplyByConstShader`, `ConcatenatingShader`, `NoiseGeneratorMap<Octaves>`, `BoxFacesShader` (one value on a box's
  faces of a mask, another elsewhere), `TopCapShader` (one value where the model-space normal
  points along +y, a form's top cap, another elsewhere), `LayeredShader`, `SolidNoiseShader`,
  `BumpShader`
- `LayeredShader` (`shading/shaders/`) -- a channel in layers: a ground and above it channels that each cover it where
  their `LayerPlace` says: between two heights (the scene's y), between two slopes (the hit's smoothed normal with its
  bumps: snow lies on the ledges of a wall), and there a share of the surface in patches of an `OctaveNoise` (5 octaves)
  or, without a size, evenly mixed. Every limit blends over a range, inside of which the patches get smaller. The
  patches cover exactly their share: the noise's values spread as a bell curve, whose integral (Bowling et al. 2009)
  turns the share into the value where they end. Evaluated from the top layer down, until one covers all. The limits
  take 9 ns per hit, patches another 90
- The normal channel (`ObjectShader::Material::normal`, null: the surface's own): any `MaterialShader` whose sample is
  the unit normal in the scene that light meets at a hit in place of the smoothed one. `ObjectShader::bendNormal` is the
  one place that samples it, `SceneIntersection::bend` the one that takes it: it turns the reflection along, and a
  normal that would mirror the ray below the smooth surface mirrors it along the surface. A hit is bent once, where it
  becomes a surface that is shaded or sends light on, before its other channels (a layer goes by the bent slope) and
  never in an intersection test, whose candidates would all pay and don't know the ray's width: `traceSurface` (on top
  of a mesh's normal map, which stays the mesh's: `Mesh::bendNormal`), the caustics' photons, shadow rays through
  transmissive objects where they enter and leave (as the photons, or their light counts twice), and the points where
  light enters a scattering medium. A `NormalShader` may also tell how steep the bumps are that the ray's width hides
  (`hiddenSlopes`, their mean square slope): `ObjectShader::roughnessAt` adds it to the square of the roughness, GGX's
  alpha, so what is a wave up close is a rough surface from afar (Bruneton et al. 2010). 0 but for waves
- `BumpShader` (`shading/shaders/`) -- a normal channel by the height that another channel gives (Blinn 1978): any
  `MaterialShader`, its red times a scale in lengths of the scene; the normal tilts by its slope along the surface. The
  outline stays smooth and the surface doesn't shade itself. A `GradientShader` knows its slope (`gradient`, per length
  of the scene): `SolidNoiseShader` by the noise's derivative, the image shaders by the texels to both sides or as far
  as the footprint reaches (`imageGradient`, with the texture coordinates' gradients of
  `ObjectGeometry::differentialsAround`). Of the others (noise over texture coordinates, products, layers) it takes four
  samples around the hit, half the ray's width away. The cast that tells them apart runs once, in its constructor
- `SolidNoiseShader` (`shading/shaders/`) -- an `OctaveNoise` of the object's space times its scale as a grey: lengths
  of the scene, no texture coordinates, no seam, turned with the object. In any channel; cut off at 0 and 1 as a value (two
  deviations), not as a slope
- `TubeNoiseShader` -- the same noise wound around a tube by its texture coordinates (a circle in the noise's space, the
  way along it): a tree's grooves follow each branch, where the object's axes would lay them across it. As many features
  go around every tube, so thin branches have fine bark. As costly as `SolidNoiseShader`
- `WaterWavesShader` (`shading/shaders/`) -- the waves that a wind raises on water (`shading/water/`) as heights in the
  scene, at its places, so that all water with the same waves is one; for a `BumpShader` of the scale 1. On what faces
  up alone
    - `WaveSpectrum` -- how high the waves of each length are and how much they keep to the wind, by the wind 10 m above
      the water and the way it has blown over it: Elfouhaily et al. 1997, from the longest waves to the ripples that the
      water's tension carries. The tests hold it against measurements: 2.5 m of significant height and 90 m of length
      for 10 m/s on the open sea, Cox and Munk's mean square slopes (1954) within a quarter, JONSWAP's heights and
      paces (1973) 10 km off a coast. It knows no least wind: below 1 m/s, where real water is often a mirror, it still
      has faint waves
    - `WaterWaves` -- a sum of sines that a seed draws from it, 16 per octave (240 for 5 m/s), 8 at a time, each
      with its direction, phase and pace, so nothing repeats. Those shorter than the ray is wide fade, whole octaves
      are skipped, and `hiddenSlopes` has what they had of the slope. Each moves the water in circles, as far to and fro
      as up and down (`motionOf`, `WaterMotion`: the shift, the slopes and how much the water crowds), so that the
      crests are sharp and the troughs wide (Nouguier et al. 2009). One sum of all takes 1300 to 1600 cycles
    - `WavyForm` (`geometry/forms/`) -- the waves as a surface: a form whose top is level in the scene (`LevelTop`: a
      box, a disc, a cylinder, a plane) with that top raised and lowered, as solid as before. `WaveWalk` finds where a
      ray crosses it: steps by the height over the water and the steepest slope of the waves that the ray's width shows,
      the long waves first. Rays without a width (shadow, diffuse and glossy ones) see the large waves alone where they
      come in flat, and still water where they are steep: with all waves a view of the sea took 20 times the time. A
      crest that a ray grazes has its normal turned to face the ray, or it is a dark dot. Waves on anything else (a
      tilted top, a mesh, a CSG form) stay in the normals
    - `WaterFoam`, in the diffusion and specular channels by `FoamShader` -- whitecaps where the waves crowd the water
      (Dupuy and Bruneton 2012), now or in the last seconds (it decays within 3.5 s), as much of the sea as Callaghan et
      al. 2008 counted by the wind (none below 3.7 m/s), with the holes of a ridged noise, white by 0.55. The waves'
      crowding is calibrated at 2048 places as the foam is made. It is a height field: no wave curls over and plunges
    - `CausticNets` (`SpectralContext::causticNets`) -- the net of light on what lies in the water: how much of a lamp's
      light the waves gather at a point per what still water sends there, 1 on average. The raytracer sets them up
      before a frame's rays (`setUpCausticNets`), one `CausticNet` per water and lamp, and keeps those that are still
      right for the next frame. Its tiles hold the light at a depth, by the slopes of a patch of water (`WavePatches`)
      bent and laid down there (Yuksel and Keyser 2009); all threads fill and read the same ones (`SharedTiles`, no
      lock, a tile follows from its key alone). A tile's cells are as wide as what blurs the light there: the ray's
      width or the lamp's size. The waves too short for its cells spread the light as a bell curve. Without that the net
      had 1.6 times its contrast in a pool, with coarser cells in place of the curve half of it: against the light
      counted beam by beam (`CausticNet_test`) the correlation is 0.96 to 0.99 now. Shadow rays that leave the water
      multiply by it and take its surface as still (`transmitShadowRay`), which also saves them the waves' sum. The log
      counts the tiles and patches kept (`Nets of light:`): a preview from above a pool takes 100 and up to 700 (80 MB),
      one from within it 1700 and 2700; from 4096 patches or 16384 tiles on the next frame starts anew. A
      lake to the horizon in a window of 2194 x 1163 pixels takes 50000 patches (98 KB each, 4.9 GB), 18 s a preview.
      `SharedTiles` keeps its tiles in chunks of 4 MB that go as a whole: freed one by one, those patches kept the next
      frame waiting 20 to 25 s before its first pass (29 to 38 s in a test, 0.5 s in chunks), unnamed and not to be
      cancelled; a frame that has nets to take over or let go names that (`RenderProgress::Pass::WaterNets`). A shadow ray asks for the net only where the water lets any of its light through (above the machine
      epsilon, so images stay what they were): water that is dark before its bed builds none. The
      sky's light has no net, nor has a lamp in the water or right over it. Seen from above through ripples, the net of
      small waves in deep water blurs away, in the raytracer as in a pool
- `ViewMedium` -- what the camera is in: the innermost filled object that lets light through (water, a block of glass).
  Its primary rays then cull front faces as rays inside glass do, and their light passes the way from the hit
  (`Frame::seen`); the object is the first of their media (`ViewMedium::enter`, `RayMedia`), so they enter what
  lies in the water with the camera. Not for the thermal camera
- `OctaveNoise` -- up to 8 octaves in the lanes of one `gradientNoise` (`common/noise/`: Perlin's gradient noise at 8
  points with its analytic gradient, slopes from integer hashes, no table), each turned and shifted another way, smooth
  or ridged (`NoiseShape`: 1 - |noise|), scaled so that two deviations reach from -1/2 to 1/2. 1 to 8 octaves take the
  same 70 ns at random points (a 64^3 table of gradients, 4 MB: 32 ns for one octave, 50 for 4, 77 for 8, 17 to 52 at
  points beside each other; it repeats, and shows its cells from close up), 1.4 ns where the width leaves none. In a
  scene where every surface is bumpy (sand, bark, gold, glass, wax, water) the noise and the bumps are 7 % of a full
  render; the bumps' own light costs more: the irradiance cache takes 1.5 times the records there (8084 for 5430 in a
  preview), and the render 1.5 times the CPU time
- `EnvironmentLight` -- the base of the backgrounds that light the scene as a light (`SceneShader::environment()`):
  the radiance towards a direction, an orientation that turns the background's frame into the world's, a brightness
  and an `EnvironmentSampler` in the background's frame (shared by shaders that differ in these two alone); an image
  (`EnvironmentShader`), a sky (`SkyShader`) or a colour (`ColorEnvironmentShader`: one even sampler for all of them,
  so about half of a hit's samples go below its horizon; without it only the diffuse and glossy rays find a colour,
  and the hits of diffuse rays take none of its light). `meanRGB()` is the radiance averaged over all directions, a
  sky's with its sun's (by 4096 and 1024 samples of the sampler): what an ambient light that follows it takes. A diffuse
  or glossy ray that finds the background shares its light with the shadow rays of the hit it left
  (`environmentWeight`), and so do the rays that carry it on through transmissive surfaces, its refractions, since the
  shadow rays pass those straight: `Raytrace::lightShare`, a `LightShare` of that hit (the strategies' counts, the ray's
  direction and density there), whose `backgroundWeight()` `Raytracer::trace` takes where a ray misses everything (and
  its `emitterWeight` at an area light's emitter, see 8); a reflection drops it, and such rays leave a directional
  light's disc to its shadow rays too. Counted whole, as it was, a sky through a clear pane lit the floor under it
  17 % too bright (4 % with the sun up); the Outdoors and Clear Sky scenes, with their glass, are 0.1 % darker
- Portals (`EnvironmentPortal`, `EnvironmentPortals`, `SceneShader::setEnvironmentPortals`, at most `MaxPortals` =
  32): rectangles in a room's openings that show nothing and block nothing, one-sided (each counts for the points
  its normal points to, the room's; a hit behind any portal's plane counts none: the portals' fronts bound the
  room, and what lies outside it but in front of one wall's plane, the Interior scene's forest, sent half its
  samples through a window it sees from outside: 16 % of noise there to 15 %, the whole image 38 % to 34 %, the
  sky's light alone, undenoised, six seeds; rooms that aren't in front of all their portals, two buildings, take
  their samples by the environment alone). A hit in front of them sends a share of the environment's samples that aren't
  its peaks' through them (`EnvironmentPortals::sampleShare`, half; `sampleEnvironmentLight`: the number rounded up
  or down by a hash of the hit's seed, on a sample sequence of their own, each part's indices in a row over the
  pixel's sub-samples), the others by the environment's brightness as before. `PortalView` is the portals as the
  hit sees them, in Bitterli, Novak and Jarosz's rectified coordinates (2015, "Portal-Masked Environment Map
  Sampling": in a portal's frame at the hit, a direction (x, y, 1) / d has alpha = atan x and beta = atan y, and the
  portal is a rectangle in them from any point): the rectangle around each portal's part above the hit's horizon, 8
  portals at a time. With an environment the portals have the authors' tables (`EnvironmentPortals::hasTables`,
  built where the portals or the background are set, `SceneShader::buildEnvironmentPortals`: per portal frame,
  portals of the same axes sharing one, the environment's brightness without its peaks,
  `EnvironmentLight::restDensity`, times the solid angle per alpha and beta, in `TableCells` = 256 cells each way
  over the half-space behind the portal, each the mean of 2 x 2 points, as a summed-area table, summed in double;
  1.3 ms for the Interior's two): a hit picks a portal by the brightness in its rectangle (four bilinear lookups,
  the sum over the cells' parts), alpha by the brightness of the rectangle's columns (a bisection over the
  table's columns, then linear in the column) and beta by the brightness along that column, 8 samples at a time,
  the lookups gathers; the density per solid angle is the cell's brightness per the rectangles' sum times d^3 /
  ((1 + x^2) (1 + y^2)), summed over the portals a direction passes (a branch skips the table for directions
  that pass none: most of the environment's own samples). A portal that shows no brightness counts nothing. In
  single precision a rectangle's sum is good to about 1e-7 of its table's whole: one that holds less than 1e-5
  of it is a few percent off. Without tables (portals built without a brightness, the tests') a portal is picked
  by its rectangle's area and a direction evenly in it, which is close to even in solid angle (the density per
  solid angle the sum of d^3 / ((1 + x^2) (1 + y^2)) over the portals a direction passes, per the areas' sum).
  A bright part of the sky behind a window (30 times the rest, 11 degrees across; `Raytracer_test`): 3.8 % of
  noise between sample patterns without the portal, 1.3 % with it; two portals under a sky with a bright patch
  (`PortalView_test`): a sample's deviation an eleventh of even directions', the same irradiance within 0.2 %.
  Every sample of both parts is weighed by the density of their mixture (the share times the
  portals' plus the rest times the environment's: `EnvironmentSampler::restDensity`, `PortalView::density`), and
  the weights against the diffuse and glossy rays take it too (`LightShare::backgroundWeight`): the light stays what
  it is with a portal missing, misplaced or in the open, only the noise changes; scenes without portals render
  byte-identical. A wall behind a window that is a sixteenth of all directions (`Raytracer_test`, the deviation of a
  pixel between 32 seeds per its mean): 74 % to 7.8 % with 16 shadow rays, 5.4 % to 0.9 % with 4 x 4 sub-samples of
  them (1.8 % with both parts as halves of one sequence). In the open a portal costs noise: a floor under a white
  sky 0.6 % to 4.5 %, half its samples for a part of the sky. The share stays half: with three quarters, the
  Interior scene's forest, in front of its portals, had 23.4 % of noise for 19.8 %, and its room little less.
  That scene with its two portals (the sky's light alone, undenoised previews, two seeds): the floor and the walls
  by the glass 190 to 300 % of noise to 80 to 130 %, the forest 17.8 % to 19.8 %; in the whole scene's denoised
  preview the floor by the glass 21 % to 16.5 %, the image 16 % as before (the forest's, the lamps' and the fire's
  noise). What lies outside bounds the gain: a ray through the glass ends at a fir or the ground as often as not.
  3 % more shadow rays, which pass the glass into the forest: 20 % more node visits, 13 % more CPU time in previews
  and 14 % in full renders (paired runs). The tables gain nothing in that room over even directions (the sky's
  light alone, six seeds: the floor 76 % for 70 %, the boards 89 % for 93 %, the table 84 % for 87 %; the whole
  scene denoised the same): firs hide the sky behind the glass. They cost 2.8 % of its preview's CPU time (six
  alternating rounds) and 4 % of its full render's. Scenes without portals as before: the check scenes, Shading, Outdoors,
  Clear Sky and the Interior without its portals 0.98 to 1.03 of the CPU time before
- `EnvironmentShader` maps the ray direction into its image by an `EnvironmentProjection`
  (`environment_coordinates.h`; the image center faces the start camera's view direction -z; latitude-longitude maps
  sample with `TextureWrap::ClampV`, the disc projections with `Clamp`), filtered over the ray's spread
  (`environmentFootprint`: the projection's derivatives, bounded at the poles of a map and the rim of a disc, where a
  direction becomes a line or a circle). It lights the scene as a light too: its
  `EnvironmentSampler` (cells of equal solid angles, whatever the projection: each hemisphere in rings around the
  vertical, the k-th from the pole between the heights 1 - (k / n)^2 and 1 - ((k + 1) / n)^2 and cut into 8 k + 4
  cells of equal azimuth, 4 at the pole; n a quarter of the texels a full turn takes where the projection is finest,
  64 to 512, so about as many cells as texels; each weighed by its mean luminance over at least 2 x 4 directions, one
  per texel; built in parallel, 12 ms at the finest for a luminance in closed form; a ring picked by the weights with
  a sample's one coordinate, a cell of it with the other, a direction evenly in the cell, so a hit's samples spread
  evenly over the heights and the azimuths) gives
  `SceneShader::sampleEnvironmentLight` up to `areaLightRays` shadow rays (to infinity, the shadow cache's slot
  after the lights'), its diffuse light weighed against the hit's diffuse rays (`diffuseSamples` where it gathers,
  `diffuseRaysOf`) and its highlight against the glossy rays by the power heuristic (`environmentWeight`: the
  strategies' counts the most samples, alike for the rays that find the background, which `Raytracer` weighs back).
  The shader turns the image by an orientation (the scene model's Euler angles: world directions into the image's
  frame by its transpose, the sampler's directions back) and scales its radiance by a brightness; a shader built from
  another one with only these changed shares its sampler (no new grid). `irradiance(normal)` integrates the sampler's
  cells times the cosine without shadows (the explorer's readout of how bright the environment lights a white surface
  facing up). Scenes with an environment: Shading (an 8-bit image, besides lights; the same image, 8.5 to 11.8 s CPU)
  and Outdoors (`sunny_sky.hdr`, a generated sky whose sun, 0.53 degrees across, lights the scene alone). A sun in an
  image is kept apart (the sampler's peaks: the cells brighter than 256 times the mean cell and the cells beside them
  brighter than 4 times it, which hold the sun's edges, up to 64, where they hold a sixteenth of the light or more;
  these cells' weights and lights are their means over 16 x 16 directions, since a cell's few directions miss the
  corner of the sun that reaches into it):
  by one distribution over all cells, how many of a hit's 16 shadow rays reach the sun depends on the sample
  sequence, and its light with it, and a sample in a cell finds the sun's texels or not. The peaks take their share
  of the hit's samples (`samplePeakDirections`, at least one; the hit at least two), the other cells the rest
  (`sampleRestDirections`, each by the density of all cells per the rest's share), and the peaks light by their
  irradiance (`peakIrradiance`: each cell's mean luminance by the cosine at the middle of its light) times the share
  of their samples' light that arrives, each sample weighed by its light per density at its cell's cosine (a ratio
  estimator, as the area lights'; a sample's luminance is its spectrum's Y in its context): an open surface takes the
  sun's light without noise, as a directional light's. The highlight alike. The density of a direction stays that of
  all cells, so the rays that find the background weigh it as before (`Raytracer` unchanged), and environments
  without peaks (a sky, the Shading scene's image) take the same samples as by one distribution. The Outdoors scene's
  noise between four seeds (8-bit values, undenoised previews): the whole image 6.35 to 1.63, the sunlit ground 7.07
  to 0.48 (a directional light of the sun's size 0.46), the chalk sphere 5.37 to 0.42; denoised 0.94 to 0.42 and 0.69
  to 0.32; full renders 1.76 to 0.47 and 2.00 to 0.29; the sunlit ground of a render of 49 samples per pixel within
  0.1 % of one by the one distribution. It takes 9 % more shadow rays (the second sample at the hits of diffuse
  rays), 6 % more CPU time in previews and 9 % in full renders. By the samples' own cosines in place of their cells',
  the few dim samples above the horizon stood for all of the irradiance at the sun's terminator. With the edge
  cells' weights from their own few directions, a sample of the rest that found a corner of the sun in a cell took it
  far too bright: 12 to 30 specks per undenoised preview (pixels above 3 times white, up to 90 times), now none in 12
  seeds. A grid of the azimuth and the height with as many cells in every row (as it was) has wedges at the poles, 5
  degrees long at 128 rows, whose directions lie 2.5 degrees and more from the pole: a small sun straight above got
  no weight and no light. On the squares of an equal-area map of each hemisphere (Clarberg 2008), which has no such
  wedges either, a row of cells crosses all heights, and the Clear Sky scene's ground had 0.67 of noise for the
  rings' 0.48. The projections of `data/textures`:
    - `FisheyeDome` (default): `distorted_environment`
    - `AllSkyFisheye` (equidistant, the horizon at a radius the shader takes): `env_eso_bright_night_at_paranal`
      (all-sky photo, horizon at 0.43; the walkway around the camera fills the ring beyond)
    - `MirrorBall`: `env_spherical_cameraman`, `env_spherical_forest` (photos of a chrome ball), and the radial
      `env_spherical_supernova`, `env_spherical_gradient`, `env_spherical_phong_gradient`
    - `AngularMap`: `env_spherical_stpeters`, `env_spherical_uffizium` (Debevec's light probes)
    - `LatitudeLongitude`: `env_latitude_checker`, `sunny_sky.hdr` (Radiance RGBE, scene-linear, in the repository)
- `SkyShader` -- a clear sky with its sun (`sky::HosekWilkieSky`: Hosek and Wilkie's spectral sky model, 2012, and their
  solar radiance, 2013, version 1.4a; their coefficients compiled in, `hosek_wilkie_data.cpp`, generated from their
  `ArHosekSkyModelData_Spectral.h` under their BSD license). Spectral by itself: per direction the model's 11 bands (320
  to 720 nm) in two `Float8` blocks (one `acos` per direction, its parameters cooked once per sky in double as the
  reference), at the context's wavelengths linear between the bands and held beyond 720 nm (the reference falls to 0 at
  760; to a sensor by `sunBeyond` and `skyBeyond`, see 14). The sun's elevation (0 to 90 degrees), the turbidity (1 to
  10) and the ground's albedo per band (its linear sRGB
  as a sigmoid reflectance, or a measured reflectance's means over the bands' tents, 80 nm wide:
  `SkyShader::groundAlbedo`) make the model; below the horizon the ground, Lambertian, lit by the sky and the sun
  without shadows. The sun's azimuth is the orientation about the vertical (0 towards -z, 90 degrees towards +x), so a
  sky turned or brightened shares the model and the sampler (the coarsest grid: the sky without the sun is smooth). The
  sun is a directional light (`sun()`: the reference's angular radius, 0.255 degrees, an `EmitterKind::Tabulated`
  spectrum per band, `spectral::TabulatedSpectrum`: the solar radiance times its limb darkening's mean over the disc
  times the disc's solid angle) that shows its disc; the scene model adds it after the lights and places the sun by the
  planet (`scenemodel::sunPosition`). The brightness is an exposure of the model's absolute radiances (W / (m^2 sr nm)):
  1 shows a white surface facing up white under `WhiteIlluminance` (100000 lux, a clear noon with the sun overhead; the
  luminance as the image averages its contexts' Y, per 683 lm / W and the integral of y-bar), so the light falls with
  the sun (about 0.57 at 35 degrees, 0.08 at 5, turbidity 3; `daylight`: the sky's irradiance by the model's integral,
  256 x 256 cells, and the sun's). The model ends at the horizon: below it (elevations down to -90 degrees) the sun
  is off (no disc, intensity 0: `pointLightIncidence` skips a dark light without shadow rays) and the sky is the
  sunset's times a `sky::Twilight` (see below), its
  model shared. Tests against the reference code ported to Python (radiances within 0.2 %, near the sun 0.5 %, the sun's
  and the sky's irradiance against numeric integrals, the illuminance within 3 %). Built in 1 to 4 ms. Scene: Clear Sky
  (the Outdoors objects under a spring morning's sky: 0.18 s for the preview, as Outdoors; at night half the shadow
  rays). It may have stars, moons and planets behind its air (`setNight`), dimmed by it (`sky::airTransmittance`), and
  several lights (`sky::SkyLight`: a sun's or a moon's place, size, light per the Sun's and the share that nothing
  hides, `uncovered`): the sky is the sum of a model each, the bands scaled by the light per the Sun's (Wilkie and Hosek
  2013), the sampler built on the sum; a light below a thousandth of the brightest one's gets no model, and such a moon
  no directional light. `directionalLights()` are the suns with their discs and the moons, whose discs the heavens show
  (`LightInfo::drawnByBackground`: a mirror leaves its highlight to them, as with `showsDisc`; `discShown` scales a
  partly hidden sun's disc). One sun as the model has it takes the path it always took: images stay the same bytes
    - The suns' discs are limb darkened (`LightInfo::limbDarkened`, `SpectralContext::discRadiance`,
      `HosekWilkieSky::limbDarkening`): the mean radiance times the model's polynomial in the cosine at the sun's
      surface, mu = sqrt(1 - sin^2(angle from the middle) / sin^2(angular radius)), per wavelength (linear between the
      bands, the infrared that of 720 nm), over its mean over the disc's solid angle, so a disc keeps its light at any
      size (a sun seen from near by): the middle 1.37 times the mean at 400 nm and 1.19 at 680, the rim 12 and 36 % of
      the middle. With and without air, and for every sun: a star of another temperature has another curve (a cooler
      one's is steeper), which isn't modelled. Close-ups of the suns of Outdoors, Alien Sky and the Space Station: the
      disc's sum within 0.07 % of the even disc's, the profile the polynomial's; a scene's own directional light with
      a disc and a thermal camera's sun stay even. The shadow rays still take the cone evenly: weighed by the darkening
      (over the weights' sum, as an unshadowed hit has noise otherwise) the penumbras' pixels of Outdoors, 4 % of the
      image, differ by 1.5 % on average, 107 pixels by more than 5 %: not built in. An eclipse is where it counts: a
      crescent of 6 % of the disc's area has two thirds of that share of the light, so the scene model's shown share
      is the light's (`scenemodel`'s `shownShare`)
    - `sky::Twilight` -- how much of the sunset's sky is left per direction and band at a sun's depth below the horizon.
      The zenith has the brightness measured on Paranal (Patat et al. 2006, from 5 to 15 degrees, less the night's own
      light) and before that falls as single scattering does: 316 cd/m^2 at 0 degrees, 2.8 at 5, 0.0095 at 10, 1.5e-4 at
      15. Over the sky it is spread by single scattering in a round atmosphere of molecules, haze and ozone (Bruneton
      2017's constants), half of it in the Earth's shadow, and by light that scatters again: a blue zenith (the ozone's)
      over an orange arch. 7 to 11 ms to build; its pattern stays beyond 14 degrees, all of it from 30 on
    - `sky::airglow` -- the air's own light at night, 87 km up: 22 magnitudes per square arcsecond at the zenith in the
      dark sky's colours, longer ways through the layer low above the horizon (van Rhijn), the factor
      `setNight(heavens, airglow)` takes. A table of the layer's light per wavelength and one air transmittance per ray:
      0.3 of 3 s of a night's preview. The stars and it light the scene and the ground beyond it (`groundAtNight`), and
      the sampler knows them
    - From a height (`BackgroundQuery::from`, metres; `sky::AirPath`, a straight way over the curved ground) the sky is
      darker by the air that lies below, and the ground lies behind the air before it. That air has single scattering
      of the lights and the mean of sky and ground near the viewer, the horizon's sky 50 km on (`airLight`)
    - Surfaces fade in the same air (`SceneShader::veilOfAir`, `AirVeil`: the light of the air and the clouds between
      a ray's start and its hit, and what they leave of the surface's; `Raytracer::passThroughAir`), so that far hills
      are blue and pale, and an endless ground meets the horizon. Asked where it can show (`airShows`: from
      `clearDistance` on). Whether a ray starts outdoors nothing tells: the first 20 m around its start don't count, and
      on ways below 2 km a ray upwards from the air must find the sky. For diffuse rays too, not inside objects. The
      same air and clouds dim a lamp's light on its way to a far surface or to the fog (`SceneShader::throughAir`,
      `airDims`, `passedByAir`), of every light but suns, moons and the sky, whose light has the air in it already.
      Outdoors and Alien Sky take 1 to 2 % more CPU time for what fades, Outdoors 1.3 % for the lamps' test
- `CloudedSkyShader` -- a `SkyShader` with clouds in its air, itself a background and a light: a clear sky keeps its
  shader, its code and its bytes. Built from a clear sky, `sky::CloudLayer`s, the scene's units per metre and the
  shader before it, whose clouds, map and shades it takes over where the layers and what lights them stay the same
    - `sky::CloudLayer` -- the clouds of a kind in a layer by a field of noise: gatherings, clouds, billows and frills
      (`WispNoise` and `sky::BillowNoise`, a periodic table of inverted cell noise, after Schneider and Vos 2015; both
      of a seed in `sky::CloudNoises`, 11 ms to build), and clouds where it lies above a threshold. `survey` finds the
      threshold that gives the cover asked for (4096 columns over several periods, in the clouds' own space, so that the
      wind doesn't change them; within 0.015) and the mean transmittance, in 0.3 to 2 ms. A thin kind (`isThin`: cirrus,
      altocumulus) is a sheet with an optical depth, a thick one (stratocumulus, cumulus, cumulonimbus: towers whose top
      third spreads downwind into an anvil) an extinction per metre. The
      wind carries the field along (`drift`)
    - `sky::Precipitation` -- what falls from a layer where its field is dense (`CloudLayerParameters::rain`, mm per
      hour at the base): rain, snow from bases above 2500 m, ice crystals from cirrus. Its extinction by Marshall and
      Palmer's drops, 0.365e-3 R^0.63 per metre; the air takes it up on its way ((1 - z / L)^2.2 of it is left z below
      the base, L = 3500 m R^0.45 by Kessler's evaporation): some hundredths of a mm hang as virga. It falls out of the
      clouds' wind into slower air, so it hangs behind them on a curve, cirrus' crystals as hooks. L for snow and
      crystals and how the wind falls with the height are assumptions. Part of the layer: the same march, light and
      shades. A layer without any returns before any work
    - `sky::Clouds` -- what a ray sees of them (`view`: the clouds' light, the share of the clear sky's that is left,
      the transmittance), from the ground, from above or from inside, free of noise by itself, as the background isn't
      denoised: the planet is a ball, a thin layer
      is met at a point, a thick one marched through 8 points at a time, by long steps where `mayHold` finds nothing and
      short ones inside, which grow with the distance and the ray's width. Fewer steps left marbled patches. The light
      at a point: that turned once by a phase function of two lobes, that turned a few times by a wider one, and that
      which has lost its direction by a two-stream slab fitted to a Monte Carlo of these phase functions (`diffused`),
      each by the depths along the light, up and down; then the sky's and the ground's by the depths above and below.
      Lights shine from outside the air (`sky::AirDepth`: molecules and haze, each thinning with the height), so that
      high clouds glow after the sun has set below. What falls is a
      passage of its own under the base (`Part::Falling`): with steps across the base, and light depths that jump over
      it, arcs showed in the rain. Over many places no kind sends more light down than arrives (tests);
      one place between clouds may have more than under a clear sky, as outdoors. 0.5 us of CPU time per ray for thin
      kinds, 10 to 35 for thick ones
    - `sky::CloudMap` -- the clouded sky in 128 x 128 directions of its upper half (hemi-octahedral), 4 rays each. All
      rays that gather light for a surface (`BackgroundQuery::gathersLight`) and the sampler read it, the camera's and
      mirrors' rays march: what is weighed against each other sees the same sky. A lookup costs less than the clear
      sky's models: Alien Sky with its clouds takes no longer than without. 25 to 40 ms to build with a thick layer, 2
      with a thin one, a shade 10 to 17 or 1. The brightest 8 suns and moons light the clouds. Only for rays that start
      below them: from higher up each marches (`fromAbove`)
    - Between a ray's origin and what it hits the clouds count where one of the two is as high as they are
      (`SceneShader::mayMeetClouds`, in the `AirVeil`): hills in clouds, the ground from above them. The fog is put
      among them where it has taken half of what it takes of the way (`FogWay::middle`): a mist on the ground lies
      behind the clouds that one looks down through, a fog around the camera before them
    - `LightShade` -- the share of a directional light that arrives, over a plane across it: 512 x 512 texels of 16 m,
      mirrored beyond their edges, in the scene's units. `LightInfo::shade` has it for a sun or a moon behind clouds,
      and whatever takes that light multiplies it: the surfaces (`SceneShader::pointLightIncidence`), the fog (beams
      between clouds' shadows) and the caustics' photons (`LightFluence::sample`). What lies above the clouds' base asks
      the clouds themselves (`below`). Any directional light could have one
    - The ground below the horizon has the light that the clouds leave it; `behindTheAir` (stars, moons, planets) is
      dimmed by the transmittance, a sun's disc by `passesDiscs`
    - For a thermal camera (`CloudWarmth`, `HeatContext::backgroundExcess`) clouds shine before the sky as black bodies
      of the air's temperature at their height (6.5 K less per kilometre), behind the water vapour below them. They hide
      by half the depth they have for light (`Clouds::cover`: Garnier et al. 2015, Shaw and Nugent 2013). Its own rays
      march, those that gather take a map of 128 x 128. A surface remembers their shadows (`CloudCourse`, `Daylight`): a
      while ago they lay where the wind has carried them on from, over a longer time (as many clouds pass) they take
      what they take on average
- `SpaceShader` -- the sky without air: its heavens all around, no ground. Not a light: only the diffuse and glossy rays
  that find it take its light, no hit sends it shadow rays (within a `ColorEnvironmentShader` it is one); its suns and
  moons are directional lights (`sky::lightWithoutAir`: the Sun 5772 K, 125 klx). `Shader::passesDiscs` lets a
  background hide a sun's disc behind a moon, by their distances (`LightInfo::discDistance`,
  `CelestialBody::getDistance`): a planet beyond the sun hides none of it, and of several discs in one direction the
  nearest shows alone (`SpectralContext::discRadiance`)
    - `sky::Heavens` -- the stars, and moons and planets before them, the nearest first: 8 bounding cones per test. Rays
      that gather light for a surface take the stars' glow alone (the moons light by their directional lights)
    - `sky::CelestialBody` -- a ball that a ray meets (or misses) at a point, whose surface comes from `WispNoise` at
      sizes down to the ray's footprint, so no image is needed. Rock by Lommel and Seeliger's law, a full disc evenly
      bright, times Hapke's retrodirective term and Schoenberg's phase function (as Jensen et al. 2001): the full Moon
      gives 2.5e-6 of the Sun's light; dark plains, craters of 8 sizes as slopes. Gas by Lambert, bands over the height
      above its equator, whirled by noise. Rings: a layer that scatters once (Chandrasekhar), lit and seen from either
      side, thin and dense by noise, their shadow on the ball and the ball's on them. The shares of a footprint smooth
      every edge; a body smaller than it shows as large as it, with its light. The dark side takes away what is behind
      it, the air in front stays: by day it is as blue as the sky. `perSunlight()` sums its disc for the directional
      light
    - `sky::StarField` -- the stars of a seed, neither an image nor a list. 24 magnitudes (-2 to 21), each with a grid
      of
      cells of one solid angle (rings about the galaxy's poles); a cell's hash says whether it holds a star, where, how
      bright and how hot (64 blackbodies, as many of each as in the Yale Bright Star Catalogue). How many there are by
      magnitude and galactic latitude follows that catalogue to magnitude 6.5 and Megill and Roach's integrated
      starlight
      (1961) beyond (a fit, within 11 %): 0.35 mlx on a surface facing up. `galaxy` blends from as many everywhere (0)
      to
      that band (1), at the same light
    - A star is spread over the ray's angle (`BackgroundQuery::spread`; the kernel (1 - r^2 / R^2)^2, R that angle, at
      least an arc minute): its light is the same at every resolution (within 3 %) and doesn't flicker between pixels
      (4 to 7 % by where it lies between them). The magnitudes whose stars are too many to be told apart at that angle
      show as the glow they add up to, with clouds of stars and dust in it (`WispNoise`, their mean along a latitude 1)
    - Rays that gather light for a surface (`BackgroundQuery::gathersLight`: glossy, diffuse and shadow rays) take the
      glow of all of them, without single stars and clouds: they would find a star once in a million, and then all of it
    - `sky::PlacedStars` -- a field turned and brightened (skies that differ in these alone share it). Its light is per
      the sky's (`SkyShader::WhiteIlluminance`): beside a day's sky stars are as faint as outdoors, and show from a
      brightness of 1e5 to 1e6 on. 5.5 ms to generate, 0.7 us of CPU time per ray, as the physical sky takes
    - Behind smooth glass and in mirrors the denoiser would take a star for a noisy pixel (every pixel there has the
      pane's guides): `Shader::showsPoints` has their light, as a display encodes it, stand in for the albedo
      (`PixelFeatures`). An image of an environment behind glass still has the pane's guides alone

### BRDF (`shading/brdf/`)

- The lobes (`Lobe`: evaluate, sample, density; `LambertLobe`, `GGXReflectionLobe`, `GGXRefractionLobe`,
  `HenyeyGreensteinLobe`), which the trace steps sample their rays from (`traceGlossyReflection`,
  `traceDiffuseReflection`, `traceRoughTransmission`, `gatherIrradiance`, the walks' entries), their terms and samplers
  (`ggxD()` ... `sampleGGX()`, `fresnelReflectance()`, `SpecularAlbedo`, `BurleyProfile`, `RandomWalkMedium`,
  `sampleLambert()`), `tangentFrame()`, `powerHeuristic()` and the sample sequences are the `shading` library's. The
  lights' highlights in `SceneShader::sampleLighting` go through the lobe as well (`Lobe::value`, `density`,
  `fresnelCosines`, 8 lights or samples at a time; an overload takes the lobe, the other builds the hit's GGX
  reflection, or Lambert's where the specular lobe doesn't reflect: no highlight), the wavelengths' part (the
  Fresnel reflectance, the multiple scattering's compensation) stays with `SpecularFresnel` (namespace `shading`,
  visible in `raytracer` and `raytracer::brdf`): see `sources/shading/CLAUDE.md`
- `SpecularFresnel` -- the Fresnel reflectance of a hit's specular lobe, one law for its highlights, mirror and glossy
  reflections and the emitters its glossy rays find: Schlick's of the specular channel (opaque surfaces, conductors; an
  F0 of 0 is no lobe), a measured metal's less an edge term (F82-tint, Kutz et al. 2021, OpenPBR's metals:
  `opaque(weight, f0, f82)`, Schlick's curve less b cos (1 - cos)^6, b such that it meets the metal's exact reflectance
  at the cosine 1/7, about 82 degrees; within 0.05 of the exact equations at every angle and wavelength, where Schlick's
  curve alone is up to 0.19 above them near grazing angles, aluminium and iron; its albedo by `SpecularAlbedo`'s E_6;
  `angularTerms` give both terms of a sample) or the indices' (transmissive surfaces, dielectric interfaces), times the
  reflectance channel as the lobe's weight (clamped to `[0, 1]`, as OpenPBR's `specular_weight`, and so is F0: a
  measured table above 1 would reflect more light than arrives); a dielectric interface transmits what the lobe leaves.
  `reflects()` is a flag set where the lobe is built. A dispersive one (`dispersiveInterface`) takes each
  wavelength's indices for a facet's reflectance (`reflectance`; `reflectanceOf` of a sample's terms, which keep its cosine; `reflectanceAt` at
  a cosine per wavelength, each refracting through a microfacet of its own), the d line's for the rest (the albedo
  tables). `multipleScattering()` compensates what the
  single-scattering lobe loses between its microfacets (Turquin 2019, a factor at the view direction: 1 + F0 (1 - E_1)
  / E_1, or 1 / (E_R + E_T) for both lobes of a dielectric interface; a white furnace keeps all the light),
  `directionalAlbedo()` and `averageAlbedo()` include it.
  A dielectric interface may lie under a thin film (`filmed(ThinFilm)`, dispersive or not; `ObjectShader::filmAt`: the
  thickness channel at the hit and the film's index, asked for at transmissive hits only, the shadow rays' too): the
  reflectances are `shading::filmReflectance`'s then, per wavelength as a dispersive interface's, in highlights,
  reflections and refractions alike; a film doesn't bend the rays. The albedo tables know none: the albedos are the
  bare interface's plus what the film reflects more of a smooth surface at that cosine, or over the hemisphere (exact
  for smooth ones; a white furnace of rough filmed glass keeps its light within about 1 % up to a roughness of 0.5 and loses
  3 to 6 % at 0.7). A film on every glass takes 7 % more CPU time in a scene of nothing else
- `applyBRDF()` (`apply_brdf.h`) -- the radiance of a hit from its `BRDFParameters`; the diffuse part is Lambert's
  BRDF, the diffusion / pi times the direct irradiance (a white surface under light from all directions reflects
  that light's radiance); the reflected and transmitted light come weighed by the specular lobe's Fresnel. Under a
  specular lobe, the diffuse base is coupled to it (Kelemen and Szirmay-Kalos 2001): it gets what the lobe leaves
  of each light at the light's direction (`SceneShader::sampleLighting`; the ambient light and the diffuse rays'
  irradiance what it leaves of light from all directions) and reflects what it leaves at the view direction per what
  it leaves of light from all directions (`BRDFParameters::diffuseCoupling`): together at most the light. A
  transmissive surface's diffusion takes its share of what the lobe transmits, the transmission the rest
- The roughness channel is the GGX alpha itself (highlights and glossy reflections), not its square root

### Color (`shading/color/`)

- `primaries.h` -- sRGB/Rec.2020 <-> XYZ matrices, Bradford chromatic adaptation
- `view_transform.h` -- `agx()` (a colour's, and a row's times an exposure: two colours below white in every
  channel are the transform alone, without its hue terms, and share one vector, 10 ns per pixel for 48, bit for bit;
  Sobotka AgX, output already display-encoded; colors brighter than display white keep
  a tint: over two stops from white on they go 0.4 of the way to their own proportions at the brightness a grey of
  their brightest channel gets, and from 8 times white's luminance on, over four stops, back to AgX's white, so a
  colored light's surface is a pale tint of its color unless it is very bright, as Blender's AgX shows its lamps: the
  scenes' lights are 5 to 100 times white, where AgX alone is nearly white; greys and colors up to white are AgX's
  own), `acesFilmic()` (Narkowicz 2015), `srgbEncode()`/`srgbDecode()`
- `Palette.h`, `palette_color.h` -- the false colours of a sensor of one channel (white hot, black hot, the phosphors
  P43 and P45, iron, rainbow); `show_signal.h`, `show_temperatures.h` -- a row of a sensor's image as the display shows
  it; `automatic_gain.h`, `automatic_span.h` -- what brings an image to the display's range (Rendering pipeline, 14)

### Common (`common/`)

- `RGBS` -- RGB color wrapper over Float4 with arithmetic operators
- `SeededRandom` -- numbers from integer hashes, the same with every compiler, for what a seed generates (the Procedural
  scene's city): each part takes a sequence of its own. (The stars hash 8 cells at a time: `shading::deriveSeeds`)
- `LaneBlocks<Size>` -- up to Size values in an array of `Float8` blocks, read and written 8 at a time (`block(first)`)
  and one by one (`[i]`): what an `alignas(YMM_ALIGNMENT) Float name[Size]` loaded in blocks would be
  (`SpotLightPatch`'s corners); `data()` for a `gather` by the values' indices (a polygon's corners a number of
  places on, around its count: `aroundLanes`). Zeros by default; `LaneBlocks(Uninitialized{})` only where every lane
  is written before it is read (zeroing all of the patch's work arrays took 2 to 4 % of the Light Shapes scene's
  render; debug builds fill such blocks with NaN)
- `HDRImage` -- Float4-per-pixel image with bilinear sampling (texel `i`'s center at `(i + 0.5) / resolution`, row 0 at
  v = 0). `TextureWrap::Repeat` tiles (default), `ClampV` keeps the rows of images that span a sphere once apart at the
  poles, `Clamp` keeps both axes at the edges; `HDRImageShader` takes the mode. `buildMipLevels()` adds its mip levels (a
  third more memory; `Resources` builds them for every texture), each half the size of the one before, rounded down
  (an odd size's three texels by the share each covers, so that every level keeps the image's mean), and
  `sampleFiltered` takes the mean over a footprint, two conjugate diameters of an ellipse in texture coordinates: its
  axes by the eigenvalues of J J^T, trilinear lookups as wide as the shorter axis side by side along the longer one,
  at most `MaxAnisotropy` = 16 (a longer footprint takes wider ones): `FootprintLookups`, which the normal maps take
  too. A footprint within a texel, or an image without
  levels, is `sampleBilinear`, bit for bit
- `HDRImage::saveAsPFM()`, `loadPFM()` -- Portable Float Map file I/O (PF/Pf, either byte order on load)
- `HDRImage::saveAsHDR()`, `loadHDR()` -- Radiance RGBE files (`save_radiance_hdr.h`, `load_radiance_hdr.h`, no
  library): 8-bit mantissas sharing an exponent, Radiance's rounding (truncated on writing, the middle of the step on
  reading: within 2^-8 of the pixel's largest channel), run-length encoded scanlines for widths 8 to 32767; reading
  also flat and old-style encoded scanlines and any orientation of the resolution line. The file's top row first
- `HDRImage::saveAsEXR()`, `loadEXR()` -- OpenEXR files through tinyexr (`save_exr.h`, `load_exr.h`, the only files
  that include it): R, G and B as half or 32-bit floats (`EXRPixelType`), ZIP compressed, the top row first; reading
  scanlines or tiles, a file of one channel into all three
- `SpectralImage::saveAsEXR()` -- a render's spectral bins as OpenEXR in the layout of Fichet, Pacanowski and Wilkie
  2021 ("An OpenEXR Layout for Spectral Images", JCGT 10(3); `saveSpectralEXR`): channels `S0.405nm` to `S0.755nm`
  (each bin named by its middle: the layout's default filter, a gate between the neighbours' middles, is the bin), the
  attributes `spectralLayoutVersion` "1.0" and `emissiveUnits` "W.m^-2.sr^-1", the render's sRGB-linear image as R, G
  and B, 32-bit floats. The bins per the integral of y-bar over 380 to 780 nm (106.86 nm): the layout's conversion
  (the integrals of the spectrum and the CIE functions, XYZ to sRGB) gives a flat spectrum the renderer's luminance.
  `SpectralImage::colours()` converts the bins the same way (`spectral::makeBinnedXYZContext`), sRGB-linear as the
  render's image: the UI's spectral display mode
- `Bitmap` -- LDR image (8-bit per channel), laid out as a Windows DIB: b,g,r per pixel, the bottom row first.
  `saveAsBMP`/`loadBMP` (uncompressed 24-bit), `saveAsPNG`/`loadPNG`, `loadJPEG`, `loadPPM`; `HDRImage(Bitmap)` and
  `Bitmap(Image)` convert between the channel orders
- `savePNG()` (`save_png.h`), `loadPNG()` (`load_png.h`), `loadJPEG()` (`load_jpeg.h`) -- PNG file output, PNG and
  JPEG input (WIC: `loadCodedImage`, `load_coded_image.h`, which takes a file only of the format asked for)
- `PerlinNoiseGenerator`, `SimplexNoiseGenerator` -- procedural noise (Simplex follows Ken Perlin's reference, but
  with a seeded hash table; `deviation()` is the measured standard deviation of `noise3`: 0.18 Perlin, 0.11
  Simplex). `noise3` takes a cell's corners in SIMD lanes (Perlin's 8 in two groups of 4, the simplex's 4 and the 8
  bits of each corner's hash). `NoiseGeneratorMap` sums octaves of `noise3`, octave i at frequency `2^i` weighing
  `Gain`^i (0.6, so the
  finer octaves show), and maps the sum per the generator's deviation and the octaves' summed deviation (the root of
  their squared weights) around the middle gray: two deviations reach 0 and 1 (`Contrast` 0.25), alike for every
  generator and octave count
- `RefractionIndices` -- physical IOR constants (Vacuum, Air, Water, Glass, Diamond, etc.)
- `StatisticsCookie` -- ray counts, KD-tree visits, cycle timings
