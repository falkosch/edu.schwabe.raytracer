#pragma once

#include "shading/Raytrace.h"
#include "shading/fog/FogScattering.h"
#include "shading/sky/AirVeil.h"
#include "shading/heat/HeatConduction.h"

#include "ATrousDenoiser.h"
#include "BRDFParameters.h"
#include "FogImage.h"
#include "IlluminatedIntersection.h"
#include "RaytracerCache.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>

namespace raytracer
{
    using namespace vectorization;

    class CausticMap;
    class CausticNets;
    class ObjectShader;
    class RenderProgress;
    struct SurfaceHeat;

    class Raytracer final
    {
    public:
        Raytracer();

        ~Raytracer();

        // Requests a render with the parameters, replacing any requested before; returns the id of its run
        // (RaytraceConfiguration::runId)
        ASizeT trigger(const RaytraceParameters& parameters);

        void stop();

        void enqueueWork(std::function<void()> work);

        // The progress of the render that runs, or of the last one (nullptr before the first): its pass and which
        // image tiles are rendered, for showing them while it runs
        [[nodiscard]] std::shared_ptr<const RenderProgress> getProgress();

    private:
        std::atomic<ASizeT> runId;

        RaytraceConfiguration running;

        RaytraceConfiguration current;

        std::mutex mutex;

        std::condition_variable_any workAvailable;

        std::function<void()> pendingWork;

        // the running render's, replaced (under the mutex) when the next one starts
        std::shared_ptr<RenderProgress> progress;

        // what the running render's tiles show until it is denoised, where their pixels take their wavelengths in turn
        // (evenPixelContexts); null where they show the image itself (worker thread only, the progress has it too)
        std::shared_ptr<HDRImage> shownTiles;

        // whether a newer request stopped the render before the running one (worker thread only): the running one then
        // renders the middle of its image before it can be stopped
        bool previousCancelled{false};

        // The irradiance records of the last render that traced any (worker thread only), which a render whose
        // request says keepIrradianceRecords adds to instead of starting anew
        std::unique_ptr<IrradianceCache> irradianceRecords;

        // The caustics of the last render that traced any, and of how many photons (worker thread only): kept as the
        // records are, since they are the scene's light, not the view's
        std::unique_ptr<CausticMap> caustics;
        ASizeT causticPhotons{};

        // The nets of light in the scene's water (worker thread only): kept from frame to frame, as far as the water
        // and the lamps are the same
        std::unique_ptr<CausticNets> causticNets;

        // What the records and the caustics were traced for (worker thread only; null: the observer): another sensor's
        // are at other wavelengths
        std::shared_ptr<const spectral::SensorResponse> keptSensor;

        // whether a request since the running render's records didn't say keepIrradianceRecords (under the mutex):
        // requests replace each other before they render, and one that changed the scene must not be forgotten
        bool recordsStale{true};

        // whether the records and the caustics are of a scene or for a sensor before the last request's: until a render
        // that doesn't keep them has traced its own (worker thread only)
        bool recordsOutdated{true};

        // whether the running render adds to the records of the one before it (worker thread only)
        bool keepsRecords{false};

        // The spectral contexts of the last render (worker thread only): they depend on the scene, the sensor and the
        // numbers of sub-samples, not on the view, so a render that keeps the records takes them as they are
        struct KeptContexts;
        std::unique_ptr<KeptContexts> keptContexts;
        bool contextsOutdated{true};
        bool keepsContexts{false};

        // The same for the caustics: a render that is stopped after its photons and before its records leaves the
        // photons to the next one (worker thread only)
        bool causticsOutdated{true};
        bool keepsCaustics{false};

        // The newest request whose photons aren't those of the request before it (written under the mutex): one that
        // only moves the camera doesn't stop the photons' pass of the running render, whose photons it needs too
        std::atomic<ASizeT> causticsRunId{};

        // when the newest request came (under the mutex): a cancelled render logs how long it took to stop
        std::chrono::steady_clock::time_point requested;

        // The output buffers of the renders before (worker thread only): a render takes a set that nobody else
        // holds any more instead of new memory, whose pages the system hands out one by one (4 ms of a preview of
        // 512 x 512, and 1 ms for the thread that let the old ones go:
        // .backlog/DONE/rendering-frame-output-costs.md). Sets of the running render's resolution only, at most
        // MaxOutputSets, and none of more than MaxRecycledPixels: a full render's are released as before
        std::vector<RaytraceOutput> outputSets;

        static constexpr ASizeT MaxOutputSets = 4;

        static constexpr ASizeT MaxRecycledPixels = 1024 * 1024;

        // The denoiser's buffers, kept between the frames of up to MaxRecycledPixels (worker thread only)
        std::shared_ptr<ATrousDenoiser::Workspace> denoiserWorkspace{ATrousDenoiser::createWorkspace()};

        // The frames' sums per pixel for the denoiser (Frame's guides, albedos and moments; worker thread only), kept
        // as its workspace is
        std::unique_ptr<HDRImage> frameImages[3];

        // Per pixel the widest blur, in pixels, that the primary rays of a denoised frame saw (smoothBlurredGuides);
        // kept alike, empty without a lens
        std::vector<Float> lensBlurs;

        // The fog's light per pixel of the frames that are denoised, in scenes with fog; kept alike
        FogImage fogImage;

        // With the pass load logged: a line of the time since `started` for one of a frame's fixed parts (the
        // buffers, the maps), in milliseconds: they are fractions of one
        void logFramePart(const char* part, std::chrono::steady_clock::time_point started) const;

        // The frame image of the index for a frame of the resolution: the one of the frame before, as that left it,
        // where it has that resolution, else a new one
        [[nodiscard]] HDRImage& frameImage(ASizeT index, const Size2& resolution);

        std::jthread workerThread;

        void workerLoop(const std::stop_token& stopToken);

        // Gives the running render its output buffers: a set of outputSets that is free, as its render left it (the
        // first round writes every pixel), or new ones
        void takeOutputBuffers();

        // The running render's progress, for the UI to read from here on
        void startProgress();

        // what the passes of a frame share
        struct Frame;

        // Renders the running configuration's image: its passes one after the other. Whether it finished: a newer
        // request stops a cancellable render (RaytraceParameters::cancellable), stop() any render
        [[nodiscard]] bool trace(const std::stop_token& stopToken);

        // the light that glass and mirrors throw on the surfaces (RaytraceBaseParameters::causticPhotons), before all
        // other passes: these take it where they light a surface (SpectralContext::caustics)
        void traceCaustics(Frame& frame);

        // The nets of light of the scene's water for all of the frame's rays (SpectralContext::causticNets)
        void setUpCausticNets(Frame& frame);

        void traceIrradianceRecords(Frame& frame);

        // every pixel's first round, then the further rounds of adaptive sampling
        void tracePixels(Frame& frame);

        static void traceFirstRound(
            Frame& frame, const Size2& tileStart, const Size2& tileExtent, RaytracerCache& cache
        );

        [[nodiscard]] static bool traceFurtherRounds(
            Frame& frame, const Size2& tileStart, const Size2& tileExtent, RaytracerCache& cache
        );

        static void refinePixel(Frame& frame, const Size2& pixel, ASizeT rounds, RaytracerCache& cache);

        void denoise(Frame& frame);

        // The light that the lens's opening bends, over the finished image (diffractImage)
        void diffract(Frame& frame);

        [[nodiscard]] static IlluminatedIntersection trace(const Raytrace& raytrace, RaytracerCache& cache);

        // Whether the sky's air may show before what a ray finds at a distance (SceneShader::airShows): not inside an
        // object and for the primary rays of the irradiance records, whose light isn't used
        [[nodiscard]] static bool
        airMayShow(const Raytrace& raytrace, Float distance, const RaytracerCache& cache) noexcept;

        // What the sky's air and its clouds along a ray do to the light from a distance: nothing where the air has no
        // light of the sky, under a roof and in a tunnel, by a place of the way that each ray picks anew. Not inlined:
        // every ray of the scenes without a sky runs what calls it
        [[nodiscard]] static AirVeil airAlong(const Raytrace& raytrace, Float distance, RaytracerCache& cache);

        // What the light of what a ray hits at the distance is behind the air before it, with the air's own, and the
        // denoiser's guides with the shapes of clouds
        static void passThroughAir(
            const Raytrace& raytrace, Float distance, spectral::Spectrum& color, PixelFeatures* features,
            RaytracerCache& cache
        );

        // What the scene's fog along a ray up to what it hits (or without an end where it hits nothing) does to its
        // light; no fog inside an object and for the primary rays of the irradiance records, whose light isn't used.
        // The light that it meets has all of the sky's air before it, as the background and passThroughAir give it: the
        // air and the clouds that lie before the fog keep theirs (FogScattering::before) and take of the fog's.
        // whole: the ray from its first start, travelled: how far from there the raytrace's starts
        [[nodiscard]] static FogScattering fogAlong(
            const Raytrace& raytrace, const IlluminatedIntersection& hit, const Raytrace& whole, Float travelled,
            RaytracerCache& cache
        );

        // The air and the clouds before the fog (fogAlong)
        static void
        keepAirBefore(FogScattering& fog, const Raytrace& whole, Float travelled, RaytracerCache& cache);

        // What the hit's light is behind the fog along the ray, with the light that the fog adds. Not inlined: every
        // ray of the scenes without fog runs what calls it
        static void
        passThroughFog(const Raytrace& raytrace, IlluminatedIntersection& hit, RaytracerCache& cache);

        // The light the fog scatters towards the ray times the share, on top of the ray's own, or apart from it where a
        // primary ray keeps it (Raytrace::fog)
        static void addFogLight(
            const Raytrace& raytrace, const FogScattering& fog, Float share, spectral::Spectrum& color
        ) noexcept;

        [[nodiscard]] static IlluminatedIntersection
        traceThroughCutouts(const Raytrace& raytrace, RaytracerCache& cache);

        // partialHit: where a hit goes that covers only a part of the ray's width (FacetIntersection::coverage below
        // 1), for a ray that has one; left as it is by the others
        [[nodiscard]] static IlluminatedIntersection
        traceSurface(const Raytrace& raytrace, RaytracerCache& cache, SceneIntersection* partialHit);

        // What a surface seen by a thermal camera glows by on top of its own temperature: the emittance that the light
        // it absorbs adds, and the share of its surroundings' heat that it sends back because that warms it, as a
        // diffusion
        struct Warmth
        {
            spectral::Spectrum emittance{spectral::Spectrum::zero()};
            spectral::Spectrum reemission{spectral::Spectrum::zero()};

            // of the heat radiation that it sends back the share that it took up on its other side (a sheet's)
            Float farShare{};
        };

        // The other side of a sheet of heat's conductor, where a hit's light and heat come from too: found by a ray
        // through it (farSideOf), with the share of it in this side's temperature (HeatConduction::farShare) and the
        // conduction with the sheet's depth: half of it, as both sides lose heat
        struct HeatSheet
        {
            SceneIntersection farSide;
            Float farShare{};
            HeatConduction conduction;
        };

        // The warmth of the hit of a thermal camera's ray on an opaque surface; emitted: the share of a blackbody's
        // heat that it emits towards the ray. Not inlined into what every hit runs
        [[nodiscard]] static Warmth warmthOf(
            const Raytrace& raytrace, const ObjectShader& objectShader, const SurfaceHeat& surfaceHeat,
            const spectral::SpectralVector& emitted, RaytracerCache& cache, const BRDFParameters& brdf
        );

        // The watts per square metre of the scene's light that the hit's surface has of what it absorbed until now, as
        // its heat stays and spreads (HeatConduction); intersection: the hit without its material's bumps
        [[nodiscard]] static Float absorbedLight(
            const Raytrace& raytrace, const SpectralContext& light, const SurfaceHeat& surfaceHeat,
            const HeatSheet& sheet, RaytracerCache& cache, const SceneIntersection& intersection, Float viewDistance
        );

        // The watts per square metre that a point of a surface absorbs at the time of the cache's daylight: of the
        // lights' light, of the sun's and of what one ray finds of the other surfaces' and the sky's
        [[nodiscard]] static Float absorbedAt(
            SceneIntersection& point, const Raytrace& lightRay, Float maxDistance, RaytracerCache& cache
        );

        // The sheet at a hit whose heat goes through to another side; its farShare is 0 where there is none. The hit
        // without its material's bumps, which would send the ray to the other side askew
        [[nodiscard]] static HeatSheet heatSheetAt(
            const SceneIntersection& intersection, const SurfaceHeat& surfaceHeat, Float unitsPerMeter, Float air
        );

        // microfacetEta: the refraction indices of a rough dielectric interface (incident side first), whose lobes
        // weigh each microfacet by its own Fresnel reflectance; nullptr for the smooth surface's
        static void traceGlossyReflection(
            const Raytrace& incidentRaytrace, Float maxDistance, Float reflectionVisibilityIndex,
            Float reflectionImportance, Float roughness, const Float4* microfacetEta, RaytracerCache& cache,
            BRDFParameters& brdf
        );

        // One bounce of diffuse interreflection: adds the irradiance that up to diffuseSamples cosine-weighted rays
        // gather to the hit's diffuse lighting, in place of the ambient light
        static void traceDiffuseReflection(
            const Raytrace& incidentRaytrace, Float maxDistance, RaytracerCache& cache, BRDFParameters& brdf
        );

        // A thermal camera's further bounces: one more diffuse ray from the hit of a diffuse ray, as often as the
        // surface sends heat on
        static void traceHeatBounce(
            const Raytrace& incidentRaytrace, Float maxDistance, RaytracerCache& cache, BRDFParameters& brdf
        );

        // Subsurface scattering: replaces the lights' diffuse light at the hit by that at up to subsurfaceSamples
        // points around it, weighed by the reflectance profile of the surface's mean free paths. diffuseRays: the
        // rays the hit gathers its indirect light with, as sampleLighting takes them
        static void traceSubsurface(
            const Raytrace& incidentRaytrace, ASizeT diffuseRays, RaytracerCache& cache, BRDFParameters& brdf
        );

        // Subsurface scattering by a random walk through the object (SubsurfaceMethod::RandomWalk), in place of
        // traceSubsurface: the lights' diffuse light where up to subsurfaceSamples walks from the hit leave the object
        static void traceSubsurfaceWalk(
            const Raytrace& incidentRaytrace, ASizeT diffuseRays, RaytracerCache& cache, BRDFParameters& brdf
        );

        // Thin translucency: the irradiance on the far side of a surface with a translucency
        // (LightShading::translucent), its lights' and, where the hit gathers indirect light, its diffuse rays'
        static void traceTranslucency(
            const Raytrace& incidentRaytrace, Float maxDistance, ASizeT diffuseRays, RaytracerCache& cache,
            BRDFParameters& brdf
        );

        // The irradiance one diffuse ray brings to the sample-th point where light enters a scattering medium
        [[nodiscard]] static spectral::Spectrum gatherEntryIrradiance(
            const SceneIntersection& entry, const Raytrace& incidentRaytrace, const BRDFParameters& brdf,
            Float visibilityIndex, Float importance, ASizeT sample, RaytracerCache& cache
        );

        // The irradiance that `samples` rays in the lobe's directions from the surface point bring (their seeds and
        // sequence from the incident ray's by the two values)
        [[nodiscard]] static spectral::Spectrum gatherIrradiance(
            const Lobe& lobe, const SceneIntersection& origin, const Float4& geometricNormal,
            const Raytrace& incidentRaytrace, Float maxDistance, ASizeT samples, Float visibilityIndex,
            Float importance, UInt_32 raySeeds, UInt_32 sequenceSeed, RaytracerCache& cache
        );

        // features: the denoiser's guides, which the mirror reflection or refraction passes on (nullptr for none)
        static void traceReflection(
            const Raytrace& incidentRaytrace, Float maxDistance, const Float4* microfacetEta, PixelFeatures* features,
            RaytracerCache& cache, BRDFParameters& brdf
        );

        // totalInternalReflection: the ray's light doesn't refract (at a dispersive interface: none of its lanes').
        // The refracted rays are in the media beyond the surface (RayMedia), and what they bring is absorbed over
        // their way by the lengths of absorbing (the medium they are in; nullptr in air)
        static void traceTransmission(
            const Raytrace& incidentRaytrace, Float maxDistance, bool leavingMaterial,
            const Float4& transmittedDirection, bool totalInternalReflection, const Float4* microfacetEta,
            PixelFeatures* features, RaytracerCache& cache, BRDFParameters& brdf
        );

        static void traceDispersedTransmission(
            const Raytrace& incidentRaytrace, Float maxDistance, bool leavingMaterial,
            const spectral::SpectralVector& smoothTransmission, Float transmissionVisibilityIndex,
            Float transmissionImportance, PixelFeatures* features, const RayMedia& beyond,
            const spectral::SpectralVector* absorbing, RaytracerCache& cache, BRDFParameters& brdf
        );

        static void traceRoughTransmission(
            const Raytrace& incidentRaytrace, Float maxDistance, bool leavingMaterial, const Float4& interfaceEta,
            Float transmissionVisibilityIndex, Float transmissionImportance, const RayMedia& beyond,
            const spectral::SpectralVector* absorbing, RaytracerCache& cache, BRDFParameters& brdf
        );
    };
}
