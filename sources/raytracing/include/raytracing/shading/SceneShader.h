#pragma once

#include "../geometry/SceneGeometry.h"

#include "BackgroundQuery.h"
#include "BoxLightFaces.h"
#include "EnvironmentPortals.h"
#include "LightInfo.h"
#include "LightShading.h"
#include "PerLightShadowCache.h"
#include "SceneShaderContainment.h"
#include "Shader.h"
#include "SpectralContext.h"
#include "SphereLightCap.h"
#include "SpotLightGeometry.h"
#include "SpotLightPatch.h"
#include "SurfaceLightView.h"
#include "brdf/SpecularFresnel.h"
#include "heat/HeatSurroundings.h"
#include "sky/AirVeil.h"

#include <limits>
#include <memory>
#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    struct UnsampledFogLights;
    struct Daylight;
    class EnvironmentLight;
    class CloudedSkyShader;
    class SkyShader;
    class Fog;
    struct FogVolume;

    class SceneShader : public SceneGeometry, public Shader<SceneShaderContainment, SceneIntersection, LightShading>
    {
    public:
        using BackgroundShader = Shader<SceneShader, BackgroundQuery, spectral::Spectrum>;
        using LightsCollection = std::vector<std::unique_ptr<LightInfo>>;

        SceneShader() noexcept;

        explicit SceneShader(std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverser) noexcept;

        ~SceneShader() override;

        [[nodiscard]] const BackgroundShader* getBackgroundShader() const noexcept;
        void setBackgroundShader(std::unique_ptr<const BackgroundShader> value);

        // Whether its background or any of its objects samples an image: only then do the rays take cones along to
        // filter it over (RaytraceBaseParameters::textureFiltering). Asked once per render
        [[nodiscard]] virtual bool samplesImages() const noexcept;

        // The ambient light: its RGB, which every SpectralContext upsamples as a light (SpectralContext::fromRGB), or
        // with a spectrum one of the scene's colour spectra (addColorSpectrum) times a scale, which the contexts take at
        // their wavelengths instead (a colour picked as a measured spectrum; the RGB its colour, for what takes RGB)
        RGBS getAmbientLight() const noexcept;
        void setAmbientLight(const RGBS& value) noexcept;
        void setAmbientLight(const RGBS& value, UInt_32 spectrum, Float scale) noexcept;

        [[nodiscard]] const LightsCollection& getLights() const noexcept;
        [[nodiscard]] LightsCollection& getLights() noexcept;

        // The light's index in getLights(), its spectrum's in a SpectralContext's lightEmittance; getLights().size()
        // for a light that isn't the scene's
        [[nodiscard]] ASizeT lightIndexOf(const LightInfo& light) const noexcept;

        // The measured spectra of the scene's colours (material channels picked as spectra, ObjectShader's
        // ChannelSpectrum), which every SpectralContext takes at its wavelengths (SpectralContext::colorSpectra)
        using ColorSpectra = std::vector<std::shared_ptr<const spectral::CumulativeSpectrum>>;

        [[nodiscard]] const ColorSpectra& getColorSpectra() const noexcept;

        // Adds a spectrum, or finds it where it was added before (the same pointer): its index. One added as light (an
        // emittance's, the ambient light's, a background's: D65 through a measured colour, a lamp's, a narrow band's or
        // a measured emission's spectrum) counts per its luminance as the banded lights do in the contexts
        // (SpectralContext::clampWeights, lineConcentration)
        [[nodiscard]] UInt_32
        addColorSpectrum(std::shared_ptr<const spectral::CumulativeSpectrum> spectrum, bool light = false);

        // Replaces the spectrum of an index that no material takes any more (SceneCompiler reuses it for a new table)
        void setColorSpectrum(
            UInt_32 index, std::shared_ptr<const spectral::CumulativeSpectrum> spectrum, bool light = false
        ) noexcept;

        // Per colour spectrum, the luminance of one added as light (CumulativeSpectrum::xyz; -1 where it isn't visible,
        // an infrared band's), 0 for the others
        [[nodiscard]] const std::vector<Float>& getColorLightLuminances() const noexcept;

        // For a scene built anew: the materials that had indices are gone
        void clearColorSpectra() noexcept;

        // Precomputes the spectral data of a hero wavelength, including this scene's ambient light, light spectra and
        // colour spectra, the banded ones over the tents of the bandwidth (SpectralContext::bandwidth).
        // unsampledFog: the lights for a fog without samples (scatterInFog, 0 samples), null for one with samples
        [[nodiscard]] SpectralContext
        createSpectralContext(
            Float heroLambda, Float bandwidth = spectral::DELTA_LAMBDA,
            const spectral::SensorResponse* sensor = nullptr,
            const UnsampledFogLights* unsampledFog = nullptr
        ) const;

        // The background's radiance in the direction, an image's filtered over the angle spread; as a ray that gathers
        // light finds it, or one that looks at it (BackgroundQuery); from: where the ray starts in the scene
        spectral::Spectrum sampleBackground(
            const Float4& rayDirection, const SpectralContext& spectralContext, Float spread, bool gathersLight,
            const Float4& from = Zero<Float4>()
        ) const noexcept;

        // The query of such a ray
        [[nodiscard]] BackgroundQuery backgroundQuery(
            const Float4& rayDirection, const SpectralContext& spectralContext, Float spread, bool gathersLight,
            const Float4& from
        ) const noexcept;

        // Whether a sky's clouds may lie between two points: one of them is as high as they are
        [[nodiscard]] bool mayMeetClouds(const Float4& from, const Float4& to) const noexcept;

        // Whether the air of the background's sky, its haze or its clouds, shows before what a ray finds at a distance:
        // to a thermal camera the clouds alone (what the air takes of heat: HeatContext::passedByAir)
        [[nodiscard]] bool
        airShows(const Ray& ray, Float distance, const SpectralContext& spectralContext) const noexcept;

        // What it does to the light from there, seen by the angle spread. The air around the ray's start that is within
        // a room's size doesn't count, as a room's has no light of the sky (withoutRoom: from there on it does)
        [[nodiscard]] AirVeil veilOfAir(
            const Ray& ray, Float distance, const SpectralContext& spectralContext, Float spread
        ) const noexcept;
        [[nodiscard]] Float withoutRoom(const Ray& ray, Float distance) const noexcept;

        // Whether the air of the background's sky, its haze or its clouds, takes some of a lamp's light on its way over
        // a distance to a point, in the direction of the lamp: not that of the sky's suns, which their light has passed
        // already
        [[nodiscard]] bool airDims(
            const Float4& point, const Float4& direction, Float distance, const SpectralContext& spectralContext
        ) const noexcept;

        // What it leaves of it, per wavelength, without the air within a room's size as in veilOfAir. Not inlined: most
        // scenes' lamps are too near for it
        [[nodiscard]] spectral::SpectralVector passedByAir(
            const Float4& point, const Float4& direction, Float distance, const SpectralContext& spectralContext
        ) const noexcept;

        // The environment (an image or a sky) the background shows, which lights the scene as a light too; none for a
        // colour
        [[nodiscard]] const EnvironmentLight* environment() const noexcept;

        // The environment's portals: rectangles in the openings of a room, through which the environment's shadow rays
        // from the hits in front of them go more often (EnvironmentPortal; the first EnvironmentPortals::MaxPortals).
        // They change the light's noise, not its light. With an environment they follow its brightness (their tables,
        // EnvironmentPortals, built here and where the background is set: about a millisecond per frame of portals).
        void setEnvironmentPortals(std::span<const EnvironmentPortal> portals);
        [[nodiscard]] const EnvironmentPortals& getEnvironmentPortals() const noexcept;

        // The scene's fog (FogVolume: the first Fog::MaxVolumes visible ones): it takes light from the rays that aren't
        // inside an object, the shadow rays among them, and scatters the lights' and the environment's light towards
        // them (scatterInFog, Raytracer::trace). Null without any
        void setFog(std::span<const FogVolume> volumes);
        [[nodiscard]] const Fog* getFog() const noexcept;

        // The fog as heat meets it (FogVolume::heatShare): as warm as the air, it takes what the rays carry above or
        // below the air's heat. Null where it lets all of it pass
        [[nodiscard]] const Fog* getHeatFog() const noexcept;

        // The air's and the sky's temperature, for a thermal camera
        [[nodiscard]] const HeatSurroundings& getHeatSurroundings() const noexcept;
        void setHeatSurroundings(const HeatSurroundings& value) noexcept;

        // The glowing objects that are no lights, as form lights (objectGlows): the fog scatters their light, so that
        // they have halos. Nothing else takes them: they light the surfaces through the diffuse rays that find them
        using GlowList = std::vector<std::shared_ptr<const LightInfo>>;
        void setGlows(GlowList value) noexcept;
        [[nodiscard]] const GlowList& getGlows() const noexcept;

        // What of the light of the light in the direction reaches a point in the air, per wavelength: shadows and
        // transmissive objects on the way up to the distance, not the fog (Fog::transmittances, 8 rays at a time).
        // lightIndex: the light's slot of the shadow cache
        [[nodiscard]] spectral::SpectralVector litFractionInAir(
            const Float4& point, const Float4& direction, Float distance, const Float4::VectorBoolType& cullingMask,
            ASizeT lightIndex, const SpectralContext& spectralContext,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics
        ) const noexcept;

        // What of the light of the light in the direction reaches a point straight, with the fog on the way: 0 where an
        // object is in the way, also from behind, or a transmissive one bends it (bendsLight). For the photons of the
        // caustics, which start at such points of the air or land on such a point of a surface (from.object, node).
        // direction and distance: to where the shadow ray ends, just before the light
        [[nodiscard]] spectral::SpectralVector straightLight(
            const SceneIntersection& from, const Float4& direction, Float distance, ASizeT lightIndex,
            const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics
        ) const noexcept;

        // What a colour of a gobo or an image leaves of the light per wavelength, per what its peak channel leaves
        [[nodiscard]] static spectral::SpectralVector
        colourShare(const Float4& color, const SpectralContext& spectralContext) noexcept;

        // Samples the lighting of a facet in the scene.
        [[nodiscard]] LightShading sample(
            const SceneShaderContainment& containment, const SceneIntersection& intersection
        ) const noexcept override;

        // Computes the lighting of a facet in the scene, with up to areaLightRays shadow rays to an area light (a
        // sphere or box light). glossyRays is the number of glossy reflection rays the intersection traces (0 for
        // none): with shadow rays, the highlights of area lights weigh them against those rays by multiple importance
        // sampling, which add the light where they find the emitter (Raytracer::traceGlossyReflection).
        // pointLightSamples bounds the shadow rays to point lights (and to sphere lights without shadow rays of their
        // own): with more of them, the intersection picks that many by their unshadowed diffuse light, each picked
        // light weighed by its picks per their expected number (unbiased; 0 takes every light). An environment
        // background lights as a light too (sampleEnvironmentLight), its diffuse light weighed against the diffuseRays
        // the intersection gathers its indirect light with (0: none). With areaLightFirstRays (not 0), a sphere, box,
        // disc, tube or form light, or a spot without gobo, honeycomb and mirrored hull, whose first so many shadow
        // rays all reach it or all don't gets no more of them where the intersection takes no highlight from it
        // (RaytraceBaseParameters::areaLightFirstRays; the samplers' firstSamples).
        [[nodiscard]] LightShading sampleLighting(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
            Float roughness, const brdf::SpecularFresnel& fresnel,
            const SceneIntersection& intersection, ASizeT areaLightRays, ASizeT glossyRays,
            ASizeT pointLightSamples, PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics,
            ASizeT diffuseRays = 0, ASizeT areaLightFirstRays = 0
        ) const noexcept;

        // The irradiance that a past sky's suns gave the hit, as a surface seen from outside: with the shadows that the
        // scene as it stands throws, through what is transmissive (SkyCourse, Raytracer::absorbedLight)
        [[nodiscard]] spectral::Spectrum sunlight(
            const Raytrace& incidentRay, const SceneIntersection& intersection, const Daylight& daylight,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics
        ) const noexcept;

        // The same with the specular lobe given (the overload above takes the GGX reflection of the roughness around
        // the intersection's smoothed normal, shading::GGXReflectionLobe): every light's highlight is its irradiance
        // from its directions times the lobe's value there (Lobe::value; a light with a size that one direction stands
        // for widens it by Lobe's spread), with the Fresnel reflectance at Lobe::fresnelCosines, and weighed against
        // the glossy rays by Lobe::density. The glossy rays must be sampled from the same lobe. What depends on the
        // wavelength stays with fresnel and the roughness: the reflectance, the albedo the lobe leaves the diffuse
        // base and the compensation of its multiple scattering.
        [[nodiscard]] LightShading sampleLighting(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Lobe& lobe,
            Float roughness, const brdf::SpecularFresnel& fresnel,
            const SceneIntersection& intersection, ASizeT areaLightRays, ASizeT glossyRays,
            ASizeT pointLightSamples, PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics,
            ASizeT diffuseRays = 0, ASizeT areaLightFirstRays = 0
        ) const noexcept;

        // How an environment light (an environment background) and the rays that find the background share its light
        // in a direction (multiple importance sampling, the power heuristic): the weight of the environment light's
        // shadow rays (lightSamples of them, the density of the environment's sampler) against the other strategy's
        // rays (their count and density per solid angle: the diffuse rays' cos / pi, the glossy rays' VNDF); the
        // other strategy's weight is 1 minus it. Without shadow rays (lightSamples 0) the rays take it all.
        [[nodiscard]] static Float
        environmentWeight(ASizeT lightSamples, Float lightDensity, ASizeT rays, Float rayDensity) noexcept;

        // Scale visibilityCutoff by the ray's importance (Raytrace::importance), which allows us to filter out
        // unnecessary lighting that doesn't add visible changes to the scene.
        static Float4 adaptedVisibilityCutoff(Float visibilityCutoff, Float importance) noexcept;

        // The number of shadow rays to an area light: up to maxSamples, fewer the less the intersection adds to the
        // pixel (the incident ray's visibility index)
        [[nodiscard]] static ASizeT areaLightSamples(ASizeT maxSamples, Float visibilityIndex) noexcept;

        // How sampleLighting's shadow rays estimate the highlight of an area light towards one of its points (toPoint,
        // relative to the intersection), for a glossy reflection ray that found the light's emitter there:
        // - emits: whether the point is the light's, on its sphere, on one of its faces that emit towards the
        //   intersection or on a spot's opening (an emitter that doesn't match its light is no light)
        // - pdf: the density per solid angle of the shadow rays' directions there, 0 where sampleLighting doesn't
        //   sample the light's highlight (a sphere whose center is below the horizon, a light below the cutoff, an
        //   intersection seen from inside its object, which gets no highlight)
        // - radiance: the light's radiance as the shadow rays take it (a spot's along the ray through its opening:
        //   the emitter's times the honeycomb's transmission, black where the ray meets the hull)
        struct LightPointDensity
        {
            bool emits{};
            Float pdf{};
            spectral::Spectrum radiance;
        };

        [[nodiscard]] LightPointDensity lightPointDensity(
            const LightInfo& light, const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
            const SceneIntersection& intersection, const Float4& toPoint
        ) const noexcept;

        // What lightPointDensity takes from the light and the intersection alone, for the glossy rays of one hit that
        // find the same light's emitter: the light's cap or faces as the intersection sees them and whether
        // sampleLighting samples the light there. light is null for a light without an emitter that lights (a point
        // light, a light that isn't the scene's).
        struct LightPointSampler
        {
            spectral::Spectrum radiance;
            Float4 vertex;
            std::optional<SphereLightCap> cap;
            std::optional<BoxLightFaces> faces;
            std::optional<SpotLightPatch> patch;
            // a form light that isn't lit by its outline
            std::optional<SurfaceLightView> view{};
            // a spot's mirrored hull: its reflectance per bounce; the wavelengths of a coloured gobo
            spectral::SpectralVector reflectance{};
            const SpectralContext* spectralContext{};
            const LightInfo* light{};
            // whether the shadow rays sample the light's highlight at the intersection, and that of a mirrored hull's
            // traced bounces
            bool sampled{};
            bool traced{};
        };

        [[nodiscard]] LightPointSampler lightPointSampler(
            const LightInfo& light, const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
            const SceneIntersection& intersection
        ) const noexcept;

        // lightPointDensity towards a point of the sampler's light
        [[nodiscard]] static LightPointDensity
        lightPointDensity(const LightPointSampler& sampler, const Float4& toPoint) noexcept;

        // lightPointDensity towards a point of a spot light's opening (the sampler's patch): the emitter seen through it
        // (SpotLightGeometry::openingView: the honeycomb's and the gobo's transmission, a mirrored hull's reflectance
        // to its bounces), the black hull elsewhere; the density of the part of the opening the shadow rays spread over
        // (the direct part and the images; for a mirrored hull's traced bounces the whole opening), none where they
        // don't
        [[nodiscard]] static LightPointDensity
        spotPointDensity(const LightPointSampler& sampler, const Float4& toPoint) noexcept;

        // The share of its radiance that a light with a LightSurface sends from a point of its glowing surface
        // (relative to its position) in a unit direction, per wavelength: its image's factor there, a coloured one's as
        // a gel of its colour, times what its honeycomb lets pass
        static spectral::SpectralVector surfaceShare(
            const LightInfo& light, const Float4& fromCenter, const Float4& toward,
            const SpectralContext& spectralContext
        ) noexcept;

        // The share of the emitter's light that a view through a spot's opening gets, per wavelength: the view's
        // factor, a coloured gobo's colour and a mirrored hull's reflectance to its bounces
        static spectral::SpectralVector openingShare(
            const SpotLightGeometry& spot, const SpotLightGeometry::OpeningView& view,
            const spectral::SpectralVector& hullReflectance, const SpectralContext& spectralContext
        ) noexcept;

        // lightPointDensity towards a point of a disc, tube or form light (the sampler's patch: its outline, or its
        // view): its radiance where it glows towards the ray, the density of the outline's point the direction meets,
        // or of the form's point
        [[nodiscard]] static LightPointDensity
        shapePointDensity(const LightPointSampler& sampler, const Float4& toPoint) noexcept;

    private:
        // The unshadowed light of a point light (or of a sphere light, a directional light or a spot's point emitter)
        // at an intersection: the direction and distance to the light (a sphere light's center, a spot's emitter;
        // infinite for a directional light), where its shadow ray ends (at the light, a spot's at its shutter),
        // Lambert's cosine and the cosine attenuated over the distance (a directional light's isn't; a sphere light's
        // is its exact form factor where the horizon cuts it, Snyder 1996; a spot's is its cone's share). lit is false
        // where sampleLighting skips the light: behind the surface (all of a sphere light), outside a spot's cone, or
        // below the cutoff.
        struct PointLightIncidence
        {
            Float4 direction;
            Float4 distance;
            Float4 shadowDistance;
            Float4 diffuseIntensity;
            Float4 attenuatedDiffuseIntensity;
            bool lit{};
            // a coloured gobo's colour (its transmission per its peak channel's, which the intensities hold)
            bool colored{};
            Float4 goboColor;
        };

        std::unique_ptr<const BackgroundShader> backgroundShader;
        // the background shader as an environment (environment()), cast where it is set: a checked cast per hit took
        // 0.5 to 2 % of a render
        const EnvironmentLight* backgroundEnvironment{};
        // the background's sky without its clouds, null for another one, and how far (m) things show without the air
        // before them
        const SkyShader* backgroundSky{};
        Float clearDistance{std::numeric_limits<Float>::max()};
        // the background's clouds, null without any, and how high (m) their base lies
        const CloudedSkyShader* backgroundClouds{};
        Float cloudsBase{std::numeric_limits<Float>::max()};
        // the same without what falls from them
        Float cloudsAlone{std::numeric_limits<Float>::max()};
        Float metersPerUnit{One<Float>()};
        EnvironmentPortals environmentPortals;
        // the portals as they were set, for their tables of another background
        std::vector<EnvironmentPortal> portalList;

        // The portals of portalList with the tables of the background's brightness
        void buildEnvironmentPortals();

        // null without fog: a branch for every ray of the scenes that have none
        std::shared_ptr<const Fog> fog;
        std::shared_ptr<const Fog> heatFog;

        HeatSurroundings heatSurroundings;
        GlowList glows;
        // the luminance of the environment's radiance over all directions, for the fog's picks; 0 without fog or
        // environment
        Float environmentFluence{};
        void measureEnvironment();

        RGBS ambientLight;
        std::optional<UInt_32> ambientSpectrum;
        Float ambientScale{};
        LightsCollection lights;
        ColorSpectra colorSpectra;
        std::vector<Float> colorLightLuminances;

        // The terms of a light's highlight that come from the lanes of its block (PointLightLanes): the lobe's value
        // (Lobe::value) and the angular part of the Fresnel reflectance at the half vector
        // (SpecularFresnel::angularTerms)
        struct PointLightHighlight
        {
            Float value;
            brdf::SpecularFresnel::AngularTerm fresnelTerm;
        };

        [[nodiscard]] static PointLightIncidence pointLightIncidence(
            const LightInfo& light, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff
        ) noexcept;

        // Adds the light of a point light (or of a sphere light from its center, a hard shadow, or of a directional
        // light) to lighting, times the weight of its pick (1 where every light is taken): its diffuse light and its
        // highlight (a sphere light's with the lobe widened by its size, Karis 2013, a mirror reflects its emissive
        // sphere instead; a directional light's widened by its angular radius, whose cone takes up to coneSamples
        // shadow rays). highlight has the highlight's terms of a plain point light, or is null: then they are derived
        // from the incidence here. compensation is the lobe's SpecularFresnel::multipleScattering at the view direction.
        void addPointLight(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            ASizeT lightIndex,
            const LightInfo& light, const PointLightIncidence& incidence, const PointLightHighlight* highlight,
            const spectral::SpectralVector& compensation, Float weight, ASizeT coneSamples, RayCast& shadowRay,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // A flat photometric opening's light beyond its radiance's limit (PhotometricLightGeometry::restFactor): what
        // the limit leaves out of the profile's intensity towards a hit near the opening's plane, from the opening's
        // middle as a point light's. Not inlined into sampleLighting, which every hit runs and few take this in.
        void addOpeningRest(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            ASizeT lightIndex, const LightInfo& light, const spectral::SpectralVector& compensation, Float weight,
            RayCast& shadowRay, PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics,
            LightShading& lighting
        ) const noexcept;

        // What the fog along a shadow ray and the sky's air before a distant lamp (airDims) leave of the fraction of
        // the light: all of it without either
        [[nodiscard]] spectral::SpectralVector throughAir(
            const SpectralContext& spectralContext, const RayCast& shadowRay, const spectral::SpectralVector& fraction
        ) const noexcept;
        [[nodiscard]] spectral::SpectralVector throughAir(
            const SpectralContext& spectralContext, const Float4& point, const Float4& direction, Float distance,
            const spectral::SpectralVector& fraction
        ) const noexcept;

        // The same in a scene with one of the two
        [[nodiscard]] spectral::SpectralVector leftByAir(
            const SpectralContext& spectralContext, const Float4& point, const Float4& direction, Float distance,
            const spectral::SpectralVector& fraction
        ) const noexcept;

        // The fraction of the light that reaches the intersection along the shadow ray, per wavelength, but for the fog
        // and the air (throughAir). passesBent: also through glass that bends the light, where the photons bring what
        // it bends (SpectralContext::caustics; always without them)
        spectral::SpectralVector computeLitAreaFraction(
            const RayCast& shadowRay, const SceneIntersection& intersection, ASizeT lightIndex,
            const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics, bool passesBent = false
        ) const noexcept;

        // Adds the light that glass and mirrors throw on the intersection (SpectralContext::caustics), of a surface
        // with a specular lobe what that leaves of it. Not inlined: every hit of the scenes without caustics runs what
        // calls it
        static void addCaustics(
            const SpectralContext& spectralContext, const SceneIntersection& intersection, Float roughness,
            const brdf::SpecularFresnel& fresnel, bool coarse, Float weight, LightShading& lighting
        ) noexcept;

        // The lit fraction along one shadow ray to the center of the cap of a sphere light (LightInfo::radius) that is
        // visible from the intersection, or where the horizon cuts it to the middle of the part above it: a hard
        // shadow, without samples
        spectral::SpectralVector computeLitSphereFraction(
            RayCast shadowRay, const SceneIntersection& intersection, ASizeT lightIndex, const LightInfo& light,
            const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics
        ) const noexcept;

        // The lit fraction of a directional light of an angular radius (LightInfo::angularRadius): the mean of up to
        // maxSamples shadow rays into its cone (uniform in solid angle, fewer the less the intersection adds to the
        // pixel), a soft shadow; directions below the surface are shadowed
        spectral::SpectralVector computeLitConeFraction(
            RayCast shadowRay, const Raytrace& incidentRay, const SceneIntersection& intersection, ASizeT lightIndex,
            const LightInfo& light, ASizeT maxSamples, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics
        ) const noexcept;

        // Adds the lighting of a sphere light (LightInfo::radius) to lighting, with up to maxSamples shadow rays
        // (SphereLightCap): its exact irradiance (its form factor, also where the horizon cuts it) times the lit
        // fraction of the rays, each weighed by the irradiance from its point (its cosine per density, the ratio
        // estimator of Heitz et al. 2018; points below the horizon don't light). Rough surfaces get its highlight from
        // the same rays, the GGX BRDF towards their points with the sphere's radiance (light sampling, the intensity
        // spread over the sphere's cross section), weighed against the glossyRays by the power heuristic.
        // compensation, here and for the lights below, is the lobe's SpecularFresnel::multipleScattering at the view
        // direction, 1 where the highlight is a mirror's: the hit's, looked up once for all its lights.
        void sampleSphereLight(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            const spectral::SpectralVector& compensation, ASizeT lightIndex,
            const LightInfo& light, ASizeT maxSamples, ASizeT firstSamples, ASizeT glossyRays,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // Adds the lighting of a box light (LightInfo::halfExtents) to lighting: the exact irradiance of its faces that
        // the intersection sees (BoxLightFaces) times their lit fraction, from up to maxSamples shadow rays to points
        // spread evenly over their area, fewer the less the intersection adds to the pixel. The lit fraction weighs
        // each ray by the irradiance from its point (the ratio estimator of Heitz et al. 2018), so only penumbrae are
        // noisy. Rough surfaces get the light's highlight from the same rays: the GGX BRDF towards their points, lit
        // ones only, averaged over the visible area (light sampling: no bias, exact shadows), weighed against the
        // glossyRays by the power heuristic. With 0, one ray to the faces' nearest point (a hard shadow), and each
        // face's highlight from its representative point (Karis 2013), the lobe widened by the face's size: 0.26 to
        // 1.8 times the integrated BRDF for large faces.
        void sampleBoxLight(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            const spectral::SpectralVector& compensation, ASizeT lightIndex,
            const LightInfo& light, ASizeT maxSamples, ASizeT firstSamples, ASizeT glossyRays,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // The weight a disc, tube or form light is sampled with at the intersection: 0 to leave it out, as one that
        // lies below the horizon. At the hits of diffuse rays, where its irradiance costs more than the few shadow
        // rays, a ray into its middle tells (with more than a few lights) whether it is probably hidden: then it is
        // sampled only for a share of the hits, with the weight that keeps the mean.
        [[nodiscard]] Float shapeLightWeight(
            const Raytrace& incidentRay, const SceneIntersection& intersection, ASizeT lightIndex,
            const LightInfo& light, RayCast& shadowRay, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics
        ) const noexcept;

        // Adds the lighting of a light that SpotLightPatch outlines to lighting: a spot light with an emitter of an area
        // (LightInfo::spot), a disc or tube light (LightInfo::shape), a convex form light (LightInfo::form). The exact
        // irradiance of the part of its emitter the intersection sees (through the shutter; a shape's outline) times
        // its lit fraction, from up to maxSamples shadow rays to points spread evenly over that part, fewer the less
        // the intersection adds to the pixel, ending at the shutter (at the shape). The lit fraction weighs each ray by
        // the irradiance from its point (the ratio estimator of Heitz et al. 2018) and takes a spot's honeycomb's and
        // gobo's transmission along it; a mirrored hull's images count with the reflectance to their bounces, its other
        // bounces (a curved hull's, those beyond the images') come from as many rays again, traced back from the
        // opening. Rough surfaces get the light's highlight from the same rays (light sampling), weighed against the
        // glossyRays, which see the emitter through the opening (the shape), by the power heuristic. With 0, one ray to
        // the part's centroid (a hard shadow), and the highlight from its representative point (Karis 2013), the lobe
        // widened by the part's size, as a box light's face; a mirrored hull's traced bounces from the same points of
        // the opening everywhere, one ray to the center of those that light.
        void samplePatchLight(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            const spectral::SpectralVector& compensation, ASizeT lightIndex,
            const LightInfo& light, ASizeT maxSamples, ASizeT firstSamples, ASizeT glossyRays,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // Adds the lighting of a form light that isn't lit by its outline (LightInfo::form: a torus, a capped torus, a
        // link or a flat-sided form) to lighting: its irradiance without shadows (SurfaceLightView) times its lit
        // fraction, from up to maxSamples shadow rays to points of its surface that face the intersection, fewer the
        // less that adds to the pixel. They end at the points, so that the form hides its own parts. Weighed by the
        // irradiance from their points and for the highlight as samplePatchLight does. With 0, one ray to the light's
        // position (up to where it enters the form) and the highlight from the one of some fixed points nearest to the
        // reflected direction, the lobe widened by the form's size.
        void sampleSurfaceLight(
            const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            const spectral::SpectralVector& compensation, ASizeT lightIndex,
            const LightInfo& light, ASizeT maxSamples, ASizeT firstSamples, ASizeT glossyRays,
            PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // Adds the light of an environment background (its sampler: directions by its brightness) to lighting: up to
        // maxSamples shadow rays (fewer the less the intersection adds to the pixel) to its directions, unshadowed ones
        // bringing its radiance there times the cosine per their density, its diffuse light weighed against the
        // diffuseRays (their density cos / pi) and its highlight against the glossyRays by the power heuristic (those
        // rays weigh it back where they find the background: Raytracer). The shadow cache's slot after the lights'.
        void sampleEnvironmentLight(
            const EnvironmentLight& environmentShader, const Raytrace& incidentRay, Float roughness,
            const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
            const spectral::SpectralVector& compensation, ASizeT maxSamples,
            ASizeT glossyRays, ASizeT diffuseRays, PerLightShadowCache::ShadowCacheType& shadowCache,
            StatisticsCookie& statistics, LightShading& lighting
        ) const noexcept;

        // Whether something opaque lies on a shadow ray's chord through the transmissive object it entered at entry,
        // and what. Transmissive things in there (a liquid in its glass, a bubble) have their parts of the chord:
        // innerDistance is how much of it lies in them, and passing what their surfaces (their indices against the
        // object's, aroundEta) and their absorption let pass; nothing where one bends the light and !passesBent.
        [[nodiscard]] bool findOpaqueInside(
            const RayCast& chord, const SceneIntersection& entry, const Float4& aroundEta,
            const SpectralContext& spectralContext, bool passesBent, SceneIntersection& occluder,
            spectral::SpectralVector& passing, Float& innerDistance
        ) const noexcept;

        // Follows a shadow ray through transmissive objects up to the light: each object lets the Fresnel transmission
        // of its entry and exit pass (the exact equations, at the ray's angle on the outer side) and absorbs along the
        // straight chord between them (Beer-Lambert), but for the parts of it in transmissive objects inside it,
        // which absorb there themselves. The ray isn't refracted: an object that bends the light
        // (bendsLight) passes it as if it didn't where passesBent, else blocks it. An opaque object blocks the light,
        // also inside a transmissive one.
        spectral::SpectralVector transmitShadowRay(
            const RayCast& shadowRay, const SceneIntersection& intersection, ASizeT lightIndex,
            const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache, bool passesBent
        ) const noexcept;

        // Calculates the diffuse intensity according to Lambert's cosine law (Lambertian reflection). Vector
        // lightDirection is the direction from the facet to the light source. Vector normal is the normal-vector
        // at the facet.
        static Float4 lambertDiffuseIntensity(const Float4& lightDirection, const Float4& normal) noexcept;

        // The diffuse intensity (Lambert's cosine) of a point light's intensity at the distance: falling off as the
        // inverse square of the distance
        static Float4 inverseSquareIntensity(const Float4& lightDistance, const Float4& diffuseIntensity) noexcept;
    };
}
