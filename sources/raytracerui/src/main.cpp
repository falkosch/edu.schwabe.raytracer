#include "stdafx.h"

#include "OptionReader.h"
#include "image_file_format.h"
#include "tests/SceneCatalog.h"

#include "OpenGLWindowsRaytracerUI.h"

#include <logging.h>

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include <crtdbg.h>
#include <windows.h>
#ifdef __clang__
#include <omp.h>
#endif

// MAX_TRACE_DEPTH > 2000 causes stack overflows (16 MB per thread, set in the root CMakeLists.txt)
// MAX_TRACE_DEPTH > 31 for most scenes has no significant visual change anymore
#ifdef NDEBUG
const Size2 FAST_PREVIEW_SIZE{512, 512};
constexpr ASizeT MAX_TRACE_DEPTH = 31;
#else
const Size2 FAST_PREVIEW_SIZE{64, 64};
constexpr ASizeT MAX_TRACE_DEPTH = 0;
#endif

const auto PERSPECTIVE_Z_PLANES = Float2(static_cast<Float>(0.01), Two<Float>());

const auto PERSPECTIVE_Z_PLANE_EXTENDS = Two<Float2>();

// x => x * x * screen-pixels == image-pixels
const auto SAMPLING_FACTOR = One<Float>();

// n => (n+1)x(n+1) samples/image-pixel
constexpr ASizeT SUPER_SAMPLING_FACTOR = 0;

// distribution ray tracing: the most reflection rays per glossy hit and shadow rays per area light (sphere or box
// light), 0 for Whitted
constexpr ASizeT GLOSSY_SAMPLES = 32;
constexpr ASizeT AREA_LIGHT_RAYS = 32;
// previews: an area light whose first rays agree (all reach it, or none) takes no more at that hit
constexpr ASizeT AREA_LIGHT_FIRST_RAYS = 9;

// diffuse interreflection (one bounce): the most rays a diffuse hit gathers the light of other surfaces with, in place
// of the ambient light; 0 for none
constexpr ASizeT DIFFUSE_SAMPLES = 32;

// subsurface scattering: the most points around a hit on a scattering surface at which it gathers the light that
// enters; 0 for none (Lambert's diffusion)
constexpr ASizeT SUBSURFACE_SAMPLES = 32;

// dispersion: the most rays a refraction of a dispersive glass splits into where its wavelengths spread apart (up to
// one per wavelength of a context, 8); 1 for one ray by their mean index
constexpr ASizeT DISPERSION_RAYS = 8;

// many-light sampling: the most point lights whose shadow rays a diffuse ray's hit traces, picked by their light where
// a scene has more (0 for all)
constexpr ASizeT MANY_LIGHT_SAMPLES = 32;

// a thermal camera's further bounces of heat: the most rays in a row that the hits of a diffuse ray's path send on (0
// for one bounce, as light has)
constexpr ASizeT HEAT_BOUNCES = 1;

// fog: the most points of a ray, with a shadow ray to a light each, at which a scene's fog scatters light towards it (0
// for fixed points without shadows)
constexpr ASizeT FOG_SAMPLES = 8;

// a camera's lens in previews: the most rays through it that a pixel takes where what it shows is out of focus (0 for
// the pinhole's preview, everything sharp)
constexpr ASizeT DOF_PRIMARY_RAYS = 32;

// caustics: how many photons the lights send at the scene's glass and mirrors for the light these throw on diffuse
// surfaces (0 for none: glass shadows as if it didn't bend the light)
constexpr ASizeT CAUSTIC_PHOTONS = 131072;

// against fireflies: the most radiance of one glossy reflection ray or diffuse ray (0 for no limit). Biased, like the
// irradiance cache and the denoiser: it drops part of the light of rare bright paths (caustics through mirrors and
// glass, glossy reflections of lights) for half the noise. Measured 2026-11-25 against unclamped references: full
// renders up to 1.4 percentage points darker in the Cornell box (rough mirror -2.5 against -1.1 % unclamped) and 6 in
// the Showcase (glass dragon -7.6 against -1.6 %); .backlog/DONE/rendering-physical-material-model.md, section 11
constexpr auto GLOSSY_CLAMP = static_cast<Float>(4);

// after a glossy reflection or a diffuse ray, mirrors don't show area lights' emissive objects either (less glitter and
// fewer caustic speckles). Biased: that light goes missing
constexpr bool REGULARIZE_PATHS = true;

// adaptive sampling: the most further rounds of sub-samples a pixel takes where its neighbours' sub-samples spread (the
// standard error of their mean in display values above the threshold); 0 rounds is off. It needs 2 x 2 sub-samples
// (full renders).
constexpr ASizeT ADAPTIVE_ROUNDS = 3;
constexpr auto ADAPTIVE_THRESHOLD = static_cast<Float>(2.0 / 255.0);

// denoising, guided by the normals, depths and albedos of the pixels' surfaces: of fast previews (one sample per pixel)
// and of full renders (Enter), which it would cost glossy detail
constexpr bool DENOISE = true;
constexpr bool FULL_RENDER_DENOISE = false;

// irradiance caching: diffuse hits interpolate records of the irradiance instead of tracing diffuse rays
constexpr bool IRRADIANCE_CACHING = true;

// texture filtering: textures and the environment are filtered over what each ray stands for (its pixel's part, or its
// share of a lobe) instead of sampled at its point
constexpr bool TEXTURE_FILTERING = true;

// the least super-sampling factor of a full render (Enter)
#ifdef NDEBUG
constexpr ASizeT FULL_RENDER_SUPER_SAMPLING_FACTOR = 2;
#else
constexpr ASizeT FULL_RENDER_SUPER_SAMPLING_FACTOR = 0;
#endif

constexpr Float MAX_DISTANCE = std::numeric_limits<Float>::max();

constexpr Int CULLING_ORIENTATION = -1;

const Float VISIBILITY_CUTOFF = reciprocal(static_cast<Float>(512));

// the pixels per side of the image tiles the threads take (G/H, --tile-size=<n>)
constexpr ASizeT TILE_SIZE = 8;

// Command-line options: --scene=<id> picks the start scene (ids in tests/SceneCatalog.cpp; or a scene file, a path
// ending in .json), --sensor=<name> sees it with another sensor than its own (scenemodel::SensorNames),
// --exposure=<stops> scales the displayed image by 2^stops, --max-trace-depth=<n>,
// --glossy-samples=<n>, --area-light-rays=<n>, --diffuse-samples=<n>, --subsurface-samples=<n>, --dispersion-rays=<n>,
// --many-light-samples=<n>, --heat-bounces=<n>, --fog-samples=<n>, --dof-primary-rays=<n>, --caustic-photons=<n> and
// --super-sampling=<n>
// replace MAX_TRACE_DEPTH, GLOSSY_SAMPLES, AREA_LIGHT_RAYS, DIFFUSE_SAMPLES, SUBSURFACE_SAMPLES, DISPERSION_RAYS,
// MANY_LIGHT_SAMPLES, HEAT_BOUNCES, FOG_SAMPLES, DOF_PRIMARY_RAYS, CAUSTIC_PHOTONS and SUPER_SAMPLING_FACTOR, --full-render renders the first image like Enter does (at
// least FULL_RENDER_SUPER_SAMPLING_FACTOR), --seed=<n> picks another sample pattern of the distribution ray tracing (0
// is the default), --adaptive-rounds=<n> and --adaptive-threshold=<x> replace ADAPTIVE_ROUNDS and ADAPTIVE_THRESHOLD,
// --denoise=<0|1>, --full-render-denoise=<0|1>, --irradiance-caching=<0|1>, --texture-filtering=<0|1> and
// --regularize-paths=<0|1> replace DENOISE, FULL_RENDER_DENOISE, IRRADIANCE_CACHING, TEXTURE_FILTERING and
// REGULARIZE_PATHS, --pass-load logs the threads' load per pass, --tile-size=<n> replaces TILE_SIZE,
// --exit-after-render renders without showing the window and exits once the first image is saved as ray-traced.png
// (exit code 0; 1 where a file of it isn't saved, 2 for a scene, sensor or value that an option doesn't take, 3 after
// an abort), --save-hdr=<file> saves the first image also scene-referred (no exposure, before the view transform) as a
// .pfm, .hdr or .exr file (32-bit floats), --save-spectral=<file>.exr its spectra (8 bins of 50 nm, the spectral layout
// of Fichet et al. 2021) beside its scene-referred R, G and B.
constexpr std::string_view SCENE_OPTION = "--scene=";
constexpr std::string_view SENSOR_OPTION = "--sensor=";
constexpr std::string_view EXPOSURE_OPTION = "--exposure=";
constexpr std::string_view MAX_TRACE_DEPTH_OPTION = "--max-trace-depth=";
constexpr std::string_view GLOSSY_SAMPLES_OPTION = "--glossy-samples=";
constexpr std::string_view AREA_LIGHT_RAYS_OPTION = "--area-light-rays=";
constexpr std::string_view AREA_LIGHT_FIRST_RAYS_OPTION = "--area-light-first-rays=";
constexpr std::string_view DIFFUSE_SAMPLES_OPTION = "--diffuse-samples=";
constexpr std::string_view SUBSURFACE_SAMPLES_OPTION = "--subsurface-samples=";
constexpr std::string_view DISPERSION_RAYS_OPTION = "--dispersion-rays=";
constexpr std::string_view MANY_LIGHT_SAMPLES_OPTION = "--many-light-samples=";
constexpr std::string_view HEAT_BOUNCES_OPTION = "--heat-bounces=";
constexpr std::string_view FOG_SAMPLES_OPTION = "--fog-samples=";
constexpr std::string_view DOF_PRIMARY_RAYS_OPTION = "--dof-primary-rays=";
constexpr std::string_view CAUSTIC_PHOTONS_OPTION = "--caustic-photons=";
constexpr std::string_view SEED_OPTION = "--seed=";
constexpr std::string_view SUPER_SAMPLING_OPTION = "--super-sampling=";
constexpr std::string_view GLOSSY_CLAMP_OPTION = "--glossy-clamp=";
constexpr std::string_view REGULARIZE_PATHS_OPTION = "--regularize-paths=";
constexpr std::string_view PASS_LOAD_OPTION = "--pass-load";
constexpr std::string_view VISIBILITY_CUTOFF_OPTION = "--visibility-cutoff=";
constexpr std::string_view ADAPTIVE_ROUNDS_OPTION = "--adaptive-rounds=";
constexpr std::string_view ADAPTIVE_THRESHOLD_OPTION = "--adaptive-threshold=";
constexpr std::string_view DENOISE_OPTION = "--denoise=";
constexpr std::string_view FULL_RENDER_DENOISE_OPTION = "--full-render-denoise=";
constexpr std::string_view IRRADIANCE_CACHING_OPTION = "--irradiance-caching=";
constexpr std::string_view TEXTURE_FILTERING_OPTION = "--texture-filtering=";
constexpr std::string_view TILE_SIZE_OPTION = "--tile-size=";
constexpr std::string_view FULL_RENDER_OPTION = "--full-render";
constexpr std::string_view EXIT_AFTER_RENDER_OPTION = "--exit-after-render";
constexpr std::string_view SAVE_HDR_OPTION = "--save-hdr=";
constexpr std::string_view SAVE_SPECTRAL_OPTION = "--save-spectral=";
// --camera-moves=<n> renders n more previews before --exit-after-render exits, each after a step of the camera to the
// side (the A key), and saves the last one; --keep-records=<0|1> tells whether they keep the irradiance records of
// the render before them (they do, as the window's camera moves).
constexpr std::string_view CAMERA_MOVES_OPTION = "--camera-moves=";
constexpr std::string_view KEEP_RECORDS_OPTION = "--keep-records=";
constexpr std::string_view CAMERA_KEY_OPTION = "--camera-key=";

static const auto Log = logging::scope("Main");

namespace
{
    // Windows throttles a process it takes for background work (no window in the foreground, as with
    // --exit-after-render or behind another window): on the i9-14900KF its threads then crowd on the 16 efficiency
    // cores while the performance cores idle. The render is the app's purpose: opt out of the throttling (high QoS),
    // whatever the window's state. The process priority still orders it against other processes.
    void keepFullExecutionSpeed()
    {
        PROCESS_POWER_THROTTLING_STATE throttling{
            .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION,
            .ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
            .StateMask = 0
        };
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &throttling, sizeof(throttling));
    }

    // MSVC's OpenMP threads take the executable's stack size, those of clang-cl's runtime 4 MB unless told otherwise:
    // give them the main thread's, before the first parallel region starts them
    void giveOpenMPThreadsTheMainThreadsStackSize()
    {
#ifdef __clang__
        ULONG_PTR low = 0;
        ULONG_PTR high = 0;
        GetCurrentThreadStackLimits(&low, &high);
        kmp_set_stacksize_s(high - low);
#endif
    }
}

namespace raytracerui
{
    namespace
    {
        // Unattended runs (--exit-after-render) have nobody to answer the modal dialog of a failed assert or debug CRT
        // check: print the message to stderr instead, write the log and abort.
        void reportFailuresWithoutDialogs()
        {
            _set_error_mode(_OUT_TO_STDERR);
            _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
            _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
            _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
            _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
            _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
            std::signal(SIGABRT, [](int)
            {
                Log.error([] { return "Aborted by a failed assertion or runtime check, see stderr"; });
                logging::Logger::instance().stop();
            });
        }

        [[nodiscard]] LRESULT runRaytracerUI(
            const ASizeT sceneIndex, const std::string& sceneFile,
            const std::optional<scenemodel::Sensor> sensor, const Float exposure,
            const RaytraceBaseParameters& tracing, const ASizeT superSampling, const ASizeT tileSize,
            const bool fullRender,
            const bool fullRenderDenoise, const bool exitAfterRender, const std::string& hdrFile,
            const std::string& spectralFile, const ASizeT cameraMoves, const int cameraKey, const bool keepRecords
        )
        {
            Resources resources{};
            Scene scene{
                std::make_unique<WideKDTreeTraverser<SceneIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            };

            // outlives the raytracer, which renders with it until it stops
            Camera camera{};

            Raytracer raytracer{};

            // the start scene, compiled before the first render
            SceneSession session{
                scene, resources, [&raytracer](std::function<void()> work) { raytracer.enqueueWork(std::move(work)); }
            };
            const auto opened = sceneFile.empty()
                                    ? session.open(sceneCatalog()[sceneIndex], static_cast<int>(sceneIndex), true)
                                    : session.openFile(sceneFile, true);
            if (!opened)
            {
                return LRESULT{2};
            }

            if (sensor)
            {
                session.edit().camera.sensor = *sensor;
            }

            // the view of the start scene's camera
            const auto& sceneCamera = session.model().camera;
            camera.setProjection(sceneCamera.fieldOfView, PERSPECTIVE_Z_PLANE_EXTENDS, PERSPECTIVE_Z_PLANES);
            camera.setViewMatrix(scenemodel::compileCamera(sceneCamera));

            RaytraceParameters parameters{};
            parameters.visibilityCutoff = tracing.visibilityCutoff;
            parameters.maxDistance = MAX_DISTANCE;
            parameters.maxTraceDepth = tracing.maxTraceDepth;
            parameters.glossySamples = tracing.glossySamples;
            parameters.areaLightRays = tracing.areaLightRays;
            parameters.areaLightFirstRays = tracing.areaLightFirstRays;
            parameters.diffuseSamples = tracing.diffuseSamples;
            parameters.subsurfaceSamples = tracing.subsurfaceSamples;
            parameters.dispersionRays = tracing.dispersionRays;
            parameters.manyLightSamples = tracing.manyLightSamples;
            parameters.heatBounces = tracing.heatBounces;
            parameters.fogSamples = tracing.fogSamples;
            parameters.dofPrimaryRays = tracing.dofPrimaryRays;
            parameters.causticPhotons = tracing.causticPhotons;
            parameters.seedOffset = tracing.seedOffset;
            parameters.glossyClamp = tracing.glossyClamp;
            parameters.regularizePaths = tracing.regularizePaths;
            parameters.logPassLoad = tracing.logPassLoad;
            parameters.adaptiveRounds = tracing.adaptiveRounds;
            parameters.adaptiveThreshold = tracing.adaptiveThreshold;
            parameters.denoise = tracing.denoise;
            parameters.irradianceCaching = tracing.irradianceCaching;
            parameters.textureFiltering = tracing.textureFiltering;
            parameters.sceneShader = &scene;
            parameters.cullingOrientation = CULLING_ORIENTATION;
            parameters.perspectiveZPlanes = PERSPECTIVE_Z_PLANES;
            parameters.perspectiveFOV = sceneCamera.fieldOfView;
            parameters.samplingFactor = SAMPLING_FACTOR;
            parameters.superSamplingFactor = superSampling;
            parameters.tileSize = tileSize;
            parameters.camera = &camera;

            // a render that exits shows no window
            auto ui = std::make_unique<
                OpenGLWindowsRaytracerUI>(raytracer, parameters, FAST_PREVIEW_SIZE, session, exitAfterRender);
            ui->setExposure(exposure);
            ui->setFullRenderSuperSamplingFactor(FULL_RENDER_SUPER_SAMPLING_FACTOR);
            ui->setFullRenderDenoise(fullRenderDenoise);
            if (fullRender)
            {
                ui->setFullFirstRender();
            }
            ui->setExitAfterFirstImage(exitAfterRender);
            ui->setFirstImageHDRFile(hdrFile);
            ui->setFirstImageSpectralFile(spectralFile);
            ui->setCameraMoves(cameraMoves);
            ui->setCameraMoveKey(cameraKey);
            ui->setKeepIrradianceRecords(keepRecords);
            WPARAM returnCode{};
            try
            {
                returnCode = ui->run();
            }
            catch (const std::exception& exception)
            {
                std::string what = exception.what();
                Log.error([what] { return what; });
            }
            catch (...)
            {
                Log.error([] { return "non standard exception occurred"; });
            }

            if (exitAfterRender && !ui->savedFirstImage())
            {
                Log.error([] { return "Not all of the image's files are saved"; });
                return LRESULT{1};
            }
            return static_cast<LRESULT>(returnCode);
        }
    }
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    logging::Logger::instance().setLogFile("raytracer.log");
    logging::Logger::instance().start();
    keepFullExecutionSpeed();
    giveOpenMPThreadsTheMainThreadsStackSize();

    std::error_code error;
    Log.info([path = std::filesystem::current_path(error).string()] { return "Working directory: " + path; });

    auto sceneIndex = Zero<ASizeT>();
    std::string sceneFile;
    std::optional<scenemodel::Sensor> sensor;
    auto exposure = Zero<Float>();
    // the options for the ray tracing, the rest of the parameters is set up in runRaytracerUI
    RaytraceBaseParameters tracing{};
    tracing.visibilityCutoff = VISIBILITY_CUTOFF;
    tracing.maxTraceDepth = MAX_TRACE_DEPTH;
    tracing.glossySamples = GLOSSY_SAMPLES;
    tracing.areaLightRays = AREA_LIGHT_RAYS;
    tracing.areaLightFirstRays = AREA_LIGHT_FIRST_RAYS;
    tracing.diffuseSamples = DIFFUSE_SAMPLES;
    tracing.subsurfaceSamples = SUBSURFACE_SAMPLES;
    tracing.dispersionRays = DISPERSION_RAYS;
    tracing.manyLightSamples = MANY_LIGHT_SAMPLES;
    tracing.heatBounces = HEAT_BOUNCES;
    tracing.fogSamples = FOG_SAMPLES;
    tracing.dofPrimaryRays = DOF_PRIMARY_RAYS;
    tracing.causticPhotons = CAUSTIC_PHOTONS;
    tracing.glossyClamp = GLOSSY_CLAMP;
    tracing.regularizePaths = REGULARIZE_PATHS;
    tracing.adaptiveRounds = ADAPTIVE_ROUNDS;
    tracing.adaptiveThreshold = ADAPTIVE_THRESHOLD;
    tracing.denoise = DENOISE;
    tracing.irradianceCaching = IRRADIANCE_CACHING;
    tracing.textureFiltering = TEXTURE_FILTERING;
    auto superSampling = SUPER_SAMPLING_FACTOR;
    auto tileSize = TILE_SIZE;
    auto fullRender = false;
    auto fullRenderDenoise = FULL_RENDER_DENOISE;
    auto exitAfterRender = false;
    auto cameraMoves = Zero<ASizeT>();
    auto keepRecords = true;
    auto cameraKey = int{'A'};
    std::string hdrFile;
    std::string spectralFile;
    raytracerui::OptionReader options;
    // split as every program's, a quoted path with spaces is one (in UTF-8, the process's code page)
    for (const std::string argument : std::span(__argv, static_cast<ASizeT>(__argc)).subspan(1))
    {
        if (argument.starts_with(SCENE_OPTION))
        {
            const auto id = argument.substr(SCENE_OPTION.size());
            if (const auto found = raytracerui::findScene(id))
            {
                sceneIndex = *found;
            }
            else if (id.ends_with(".json"))
            {
                sceneFile = id;
            }
            else
            {
                Log.error([id] { return "Unknown scene '" + id + "', starting the default scene"; });
                options.refuse();
            }
        }
        else if (argument.starts_with(SENSOR_OPTION))
        {
            const auto name = argument.substr(SENSOR_OPTION.size());
            sensor = scenemodel::sensorNamed(name);
            if (!sensor)
            {
                Log.error([name] { return "Unknown sensor '" + name + "', seeing with the scene's"; });
                options.refuse();
            }
        }
        else if (argument.starts_with(EXPOSURE_OPTION))
        {
            exposure = options.number(argument, EXPOSURE_OPTION, exposure);
        }
        else if (argument.starts_with(MAX_TRACE_DEPTH_OPTION))
        {
            tracing.maxTraceDepth = options.count(argument, MAX_TRACE_DEPTH_OPTION, tracing.maxTraceDepth);
        }
        else if (argument.starts_with(GLOSSY_SAMPLES_OPTION))
        {
            tracing.glossySamples = options.count(argument, GLOSSY_SAMPLES_OPTION, tracing.glossySamples);
        }
        else if (argument.starts_with(AREA_LIGHT_RAYS_OPTION))
        {
            tracing.areaLightRays = options.count(argument, AREA_LIGHT_RAYS_OPTION, tracing.areaLightRays);
        }
        else if (argument.starts_with(AREA_LIGHT_FIRST_RAYS_OPTION))
        {
            tracing.areaLightFirstRays =
                options.count(argument, AREA_LIGHT_FIRST_RAYS_OPTION, tracing.areaLightFirstRays);
        }
        else if (argument.starts_with(DIFFUSE_SAMPLES_OPTION))
        {
            tracing.diffuseSamples = options.count(argument, DIFFUSE_SAMPLES_OPTION, tracing.diffuseSamples);
        }
        else if (argument.starts_with(SUBSURFACE_SAMPLES_OPTION))
        {
            tracing.subsurfaceSamples = options.count(argument, SUBSURFACE_SAMPLES_OPTION, tracing.subsurfaceSamples);
        }
        else if (argument.starts_with(DISPERSION_RAYS_OPTION))
        {
            tracing.dispersionRays = options.count(argument, DISPERSION_RAYS_OPTION, tracing.dispersionRays);
        }
        else if (argument.starts_with(FOG_SAMPLES_OPTION))
        {
            tracing.fogSamples = options.count(argument, FOG_SAMPLES_OPTION, tracing.fogSamples);
        }
        else if (argument.starts_with(DOF_PRIMARY_RAYS_OPTION))
        {
            tracing.dofPrimaryRays = options.count(argument, DOF_PRIMARY_RAYS_OPTION, tracing.dofPrimaryRays);
        }
        else if (argument.starts_with(CAUSTIC_PHOTONS_OPTION))
        {
            tracing.causticPhotons = options.count(argument, CAUSTIC_PHOTONS_OPTION, tracing.causticPhotons);
        }
        else if (argument.starts_with(MANY_LIGHT_SAMPLES_OPTION))
        {
            tracing.manyLightSamples = options.count(argument, MANY_LIGHT_SAMPLES_OPTION, tracing.manyLightSamples);
        }
        else if (argument.starts_with(HEAT_BOUNCES_OPTION))
        {
            tracing.heatBounces = options.count(argument, HEAT_BOUNCES_OPTION, tracing.heatBounces);
        }
        else if (argument.starts_with(SEED_OPTION))
        {
            tracing.seedOffset = static_cast<UInt_32>(options.count(argument, SEED_OPTION, tracing.seedOffset));
        }
        else if (argument.starts_with(GLOSSY_CLAMP_OPTION))
        {
            tracing.glossyClamp = options.number(argument, GLOSSY_CLAMP_OPTION, tracing.glossyClamp);
        }
        else if (argument.starts_with(VISIBILITY_CUTOFF_OPTION))
        {
            tracing.visibilityCutoff = options.number(argument, VISIBILITY_CUTOFF_OPTION, tracing.visibilityCutoff);
        }
        else if (argument.starts_with(REGULARIZE_PATHS_OPTION))
        {
            tracing.regularizePaths = options.flag(argument, REGULARIZE_PATHS_OPTION, tracing.regularizePaths);
        }
        else if (argument == PASS_LOAD_OPTION)
        {
            tracing.logPassLoad = true;
        }
        else if (argument.starts_with(DENOISE_OPTION))
        {
            tracing.denoise = options.flag(argument, DENOISE_OPTION, tracing.denoise);
        }
        else if (argument.starts_with(FULL_RENDER_DENOISE_OPTION))
        {
            fullRenderDenoise = options.flag(argument, FULL_RENDER_DENOISE_OPTION, fullRenderDenoise);
        }
        else if (argument.starts_with(IRRADIANCE_CACHING_OPTION))
        {
            tracing.irradianceCaching = options.flag(argument, IRRADIANCE_CACHING_OPTION, tracing.irradianceCaching);
        }
        else if (argument.starts_with(TEXTURE_FILTERING_OPTION))
        {
            tracing.textureFiltering = options.flag(argument, TEXTURE_FILTERING_OPTION, tracing.textureFiltering);
        }
        else if (argument.starts_with(ADAPTIVE_ROUNDS_OPTION))
        {
            tracing.adaptiveRounds = options.count(argument, ADAPTIVE_ROUNDS_OPTION, tracing.adaptiveRounds);
        }
        else if (argument.starts_with(ADAPTIVE_THRESHOLD_OPTION))
        {
            tracing.adaptiveThreshold = options.number(argument, ADAPTIVE_THRESHOLD_OPTION, tracing.adaptiveThreshold);
        }
        else if (argument.starts_with(SUPER_SAMPLING_OPTION))
        {
            superSampling = options.count(argument, SUPER_SAMPLING_OPTION, superSampling);
        }
        else if (argument.starts_with(TILE_SIZE_OPTION))
        {
            tileSize = options.count(argument, TILE_SIZE_OPTION, tileSize);
        }
        else if (argument == FULL_RENDER_OPTION)
        {
            fullRender = true;
        }
        else if (argument == EXIT_AFTER_RENDER_OPTION)
        {
            exitAfterRender = true;
        }
        else if (argument.starts_with(CAMERA_MOVES_OPTION))
        {
            cameraMoves = options.count(argument, CAMERA_MOVES_OPTION, cameraMoves);
        }
        else if (argument.starts_with(KEEP_RECORDS_OPTION))
        {
            keepRecords = options.flag(argument, KEEP_RECORDS_OPTION, keepRecords);
        }
        else if (argument.starts_with(CAMERA_KEY_OPTION))
        {
            // the keys that move the camera: w, s, a, d, space, c
            const auto key = argument.substr(CAMERA_KEY_OPTION.size());
            if (key == "space")
            {
                cameraKey = VK_SPACE;
            }
            else if (key.size() == 1 && std::string_view{"wsadc"}.contains(key[0]))
            {
                cameraKey = std::toupper(static_cast<unsigned char>(key[0]));
            }
            else
            {
                Log.warn([key] { return "Ignoring --camera-key=" + key + ": it takes w, s, a, d, space or c"; });
            }
        }
        else if (argument.starts_with(SAVE_HDR_OPTION))
        {
            const auto file = argument.substr(SAVE_HDR_OPTION.size());
            if (raytracerui::isHighDynamicRange(raytracerui::imageFileFormat(file)))
            {
                hdrFile = file;
            }
            else
            {
                Log.error([file] { return "Not saving '" + file + "': --save-hdr takes a .pfm, .hdr or .exr file"; });
                options.refuse();
            }
        }
        else if (argument.starts_with(SAVE_SPECTRAL_OPTION))
        {
            const auto file = argument.substr(SAVE_SPECTRAL_OPTION.size());
            if (raytracerui::imageFileFormat(file) == raytracerui::ImageFileFormat::OpenEXR)
            {
                spectralFile = file;
            }
            else
            {
                Log.error([file] { return "Not saving '" + file + "': --save-spectral takes an .exr file"; });
                options.refuse();
            }
        }
        else
        {
            Log.warn([argument] { return "Ignoring unknown argument '" + argument + "'"; });
        }
    }
    Log.info([sceneIndex, sceneFile]
    {
        return std::string{"Scene: "} + (sceneFile.empty() ? raytracerui::sceneCatalog()[sceneIndex].label : sceneFile);
    });
    if (exitAfterRender)
    {
        raytracerui::reportFailuresWithoutDialogs();
        if (!options.valid())
        {
            // a script would take the image for the one it asked for
            Log.error([] { return "Not rendering: the options above aren't what they take"; });
            logging::Logger::instance().stop();
            return 2;
        }
    }

    const auto result = static_cast<int>(
        raytracerui::runRaytracerUI(
            sceneIndex, sceneFile, sensor, exposure, tracing, superSampling, tileSize, fullRender, fullRenderDenoise,
            exitAfterRender, hdrFile, spectralFile, cameraMoves, cameraKey, keepRecords
        )
    );
    logging::Logger::instance().stop();
    return result;
}
