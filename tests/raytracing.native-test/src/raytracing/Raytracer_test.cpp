#include "raytracing_tests.h"

#include "common/TempFile.h"

#include <raytracing/common/float_array.h>
#include <raytracing/RaytraceConfiguration.h>
#include <raytracing/RaytraceObserver.h>
#include <raytracing/Raytracer.h>
#include <raytracing/RenderProgress.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/CutoutMask.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/scene/Camera.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/BoxLightFaces.h>
#include <raytracing/shading/EnvironmentPortal.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/color/primaries.h>
#include <raytracing/shading/fog/FogVolume.h>
#include <raytracing/shading/heat/HeatContext.h>
#include <raytracing/shading/heat/HeatPlumes.h>
#include <raytracing/shading/heat/SkyCourse.h>
#include <raytracing/shading/heat/SurfaceBalance.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/Dispersion.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/shaders/BumpShader.h>
#include <raytracing/shading/shaders/CloudedSkyShader.h>
#include <raytracing/shading/shaders/ColorSpectrumBackgroundShader.h>
#include <raytracing/shading/shaders/ColorEnvironmentShader.h>
#include <raytracing/shading/shaders/EnvironmentShader.h>
#include <raytracing/shading/shaders/HDRImageShader.h>
#include <raytracing/shading/shaders/RGBBackgroundShader.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/shaders/SolidNoiseShader.h>
#include <raytracing/shading/shaders/SpaceShader.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <condition_variable>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(RaytracerTest) {
    // Keeps the image and the pass index map of the first render
    struct ImageObserver final : RaytraceObserver {
      std::mutex mutex;
      std::condition_variable rendered;
      std::shared_ptr<HDRImage> image;
      std::shared_ptr<PassIndexMap> passIndexMap;
      std::shared_ptr<SpectralImage> spectralImage;
      ASizeT primaryRays{};
      ASizeT secondaryRays{};

      void notifyUpdate(const RaytraceConfiguration &configuration) override {
        std::lock_guard lock(mutex);
        image = configuration.image;
        passIndexMap = configuration.passIndexMap;
        spectralImage = configuration.spectralImage;
        primaryRays = configuration.statistics.primaryRays;
        secondaryRays = configuration.statistics.secondaryRays;
        rendered.notify_all();
      }
    };

    // The wall the camera looks at: white and diffuse, facing +z at z = -1
    static constexpr auto WallZ = static_cast<Float>(-0.999);

    // The red or white plate beside the wall's center: at x = 0.3, facing the center with its -x face
    static constexpr auto PlateX = static_cast<Float>(0.299);

    // A thin box of the diffusion and emittance, nothing else (no highlights, reflections or refraction)
    static std::unique_ptr<SceneObject> panel(
        const Float3 &halfExtents, const Float3 &center, const Float4 &diffusion,
        const Float4 &emittance = Zero<Float4>()
    ) {
      auto object = std::make_unique<SceneObject>("panel");
      object->setForm(std::make_unique<Box>());
      object->scale(halfExtents);
      object->translate(center);
      const auto none = Zero<Float4>();
      object->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(diffusion));
      object->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(emittance));
      object->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
          RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
      ));
      return object;
    }

    static std::unique_ptr<SceneObject> wall() {
      return panel(
          Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), zeroW(One<Float4>())
      );
    }

    // A plate perpendicular to the wall, from just in front of it to z = 1
    static std::unique_ptr<SceneObject> plate(const Float4 &diffusion) {
      return panel(
          Float3(static_cast<Float>(0.001), Two<Float>(), static_cast<Float>(0.999)),
          Float3(PlateX + static_cast<Float>(0.001), Zero<Float>(), static_cast<Float>(0.002)), diffusion
      );
    }

    // The emitting square above the wall's center, half size 0.5 at y = 0.5, spanning z = -0.9 to 0.1
    static const Float4 &squareCenter() {
      static const auto center = Float4(Zero<Float>(), Half<Float>(), static_cast<Float>(-0.4), One<Float>());
      return center;
    }

    // A white box light of radiance 1 of the square's shape, emitting downwards
    static std::unique_ptr<LightInfo> squareLight() {
      auto light = std::make_unique<LightInfo>();
      light->position = squareCenter();
      light->emittance = One<RGBS>();
      light->halfExtents = Float4(Half<Float>(), Zero<Float>(), Half<Float>(), Zero<Float>());
      light->emittingFaces = LightInfo::faceBit(1, false);
      return light;
    }

    // The square as an emissive object of radiance 1
    static std::unique_ptr<SceneObject> squareEmitter() {
      return panel(
          Float3(Half<Float>(), static_cast<Float>(0.0001), Half<Float>()),
          Float3(x(squareCenter()), y(squareCenter()), z(squareCenter())), Zero<Float4>(), zeroW(One<Float4>())
      );
    }

    static void setUpEmpty(Scene &scene, const RGBS &background = Zero<RGBS>(), const RGBS &ambient = Zero<RGBS>()) {
      scene.setBackgroundShader(std::make_unique<RGBBackgroundShader>(background));
      scene.setAmbientLight(ambient);
    }

    // A rough opaque panel in the wall's place, with the specular channel (F0) and the reflectance channel (the
    // specular lobe's weight), no diffusion: it reflects by its specular lobe only
    static std::unique_ptr<SceneObject> glossyWall(
        const Float reflectance, const Float specular, const Float roughness
    ) {
      auto object = wall();
      object->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      object->setReflectanceShader(
          std::make_unique<Resources::ConstMaterialShader>(Float4(reflectance, reflectance, reflectance, Zero<Float>()))
      );
      object->setSpecularShader(
          std::make_unique<Resources::ConstMaterialShader>(Float4(specular, specular, specular, Zero<Float>())));
      object->setRoughnessShader(
          std::make_unique<Resources::ConstMaterialShader>(Float4(roughness, roughness, roughness, Zero<Float>())));
      return object;
    }

    // Renders the wall's center: one pixel of a 1 degree view from (0, 0, 3.2) towards -z, (n + 1) x (n + 1)
    // sub-samples for the super-sampling n, with up to the diffuse rays per hit, or from irradiance records. Returns
    // the pixel, sRGB-linear.
    static Float4 renderWallCenter(
        Scene &scene, const ASizeT diffuseSamples, const bool irradianceCaching = false, const ASizeT superSampling = 3
    ) {
      RaytraceParameters parameters{};
      parameters.diffuseSamples = diffuseSamples;
      parameters.irradianceCaching = irradianceCaching;
      return renderWallCenter(scene, parameters, superSampling);
    }

    // Renders the wall's center as above, with the sampling of the parameters
    static Float4 renderWallCenter(Scene &scene, const RaytraceParameters &parameters, const ASizeT superSampling) {
      Camera camera{};
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));
      return renderCenter(scene, camera, parameters, superSampling);
    }

    // The same from the camera's place
    static Float4 renderCenter(
        Scene &scene, Camera &camera, RaytraceParameters parameters, const ASizeT superSampling
    ) {
      scene.buildSceneGraph();
      const auto FieldOfView = One<Float>();
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);

      ImageObserver observer{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = std::max(parameters.maxTraceDepth, ASizeT{4});
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(1, 1);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = superSampling;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
      return Float4(observer.image->getData());
    }

    // The mean colour of a square image of the resolution that sees only the panel of renderWallCenter's scenes, and
    // the spread of its pixels' red (largest minus smallest); denoised, it samples (an area light's rays: the scene
    // has none) and denoises
    static Float4 renderPanelMean(Scene &scene, const ASizeT resolution, const ASizeT superSampling,
                                  const bool denoised, Float &redSpread) {
      return renderPanelMean(scene, RaytraceParameters{}, resolution, superSampling, denoised, redSpread);
    }

    // The same with the sampling of the parameters
    static Float4 renderPanelMean(Scene &scene, RaytraceParameters parameters, const ASizeT resolution,
                                  const ASizeT superSampling, const bool denoised, Float &redSpread) {
      scene.buildSceneGraph();
      constexpr auto FieldOfView = static_cast<Float>(0.4);
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      ImageObserver observer{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(resolution, resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = superSampling;
      parameters.areaLightRays = denoised ? 1 : 0;
      parameters.denoise = denoised;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
      auto sum = Zero<Float4>();
      auto lowest = std::numeric_limits<Float>::max();
      auto highest = std::numeric_limits<Float>::lowest();
      for (auto i = Zero<ASizeT>(); i < resolution * resolution; ++i) {
        const auto pixel = Float4(observer.image->getData() + i);
        sum += pixel;
        lowest = std::min(lowest, x(pixel));
        highest = std::max(highest, x(pixel));
      }
      redSpread = highest - lowest;
      return sum / Float4(static_cast<Float>(resolution * resolution));
    }

    // Renders renderPanelMean's view at the resolution with the parameters, which ask for the pixels' spectra or not
    // (spectralOutput); the observer keeps the image, its spectra and the primary rays. The render's progress
    static std::shared_ptr<const RenderProgress> renderView(
        Scene &scene, RaytraceParameters parameters, const ASizeT resolution, const ASizeT superSampling,
        ImageObserver &observer
    ) {
      scene.buildSceneGraph();
      constexpr auto FieldOfView = static_cast<Float>(0.4);
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(resolution, resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = superSampling;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
      return raytracer.getProgress();
    }

    // The sums of the CIE 1931 functions over 1 nm cells of each bin of the spectral image (lane k from 380 + 50 k to
    // 430 + 50 k nm), at the cells' middles: the bins' means times 50
    static const spectral::CmfSample &binSums() {
      static const auto sums = [] {
        auto result = spectral::CmfSample{Zero<Float8>(), Zero<Float8>(), Zero<Float8>()};
        for (auto step = 0; step < 50; ++step) {
          const auto cmf = spectral::cmfAt(
              spectral::wavelengthsAt(spectral::LAMBDA_MIN + static_cast<Float>(step) + Half<Float>())
          );
          result.xBar += cmf.xBar;
          result.yBar += cmf.yBar;
          result.zBar += cmf.zBar;
        }
        return result;
      }();
      return sums;
    }

    // The XYZ of a pixel's bins as the spectral layout converts them (the integrals of the bins, constant over each,
    // and the CIE 1931 functions), per the integral of y-bar (the saved file's scale: the renderer's units)
    [[nodiscard]] static Float4 binnedXYZ(const Float8 &bins) {
      const auto &cmf = binSums();
      return Float4(
                 horizontalSum(bins * cmf.xBar), horizontalSum(bins * cmf.yBar), horizontalSum(bins * cmf.zBar),
                 Zero<Float>()
             )
          / Float4(horizontalSum(cmf.yBar));
    }

    // How far the bins' colours are from the image's, over the pixels: the largest difference of the chromaticity
    // (x or y) and of the luminance relative to it, and the same for the image's mean colour
    struct BinningError {
      Float pixelChromaticity{};
      Float pixelLuminance{};
      Float meanChromaticity{};
      Float meanLuminance{};
    };

    [[nodiscard]] static BinningError binningError(const HDRImage &image, const SpectralImage &spectra) {
      const auto chromaticity = [](const Float4 &a, const Float4 &b) {
        const auto sumA = x(a) + y(a) + z(a);
        const auto sumB = x(b) + y(b) + z(b);
        return std::max(std::abs(x(a) / sumA - x(b) / sumB), std::abs(y(a) / sumA - y(b) / sumB));
      };
      auto error = BinningError{};
      auto imageSum = Zero<Float4>();
      auto binnedSum = Zero<Float4>();
      const auto count = x(image.getResolution()) * y(image.getResolution());
      for (auto i = Zero<ASizeT>(); i < count; ++i) {
        const auto imageXYZ = xyzOf(image[i]);
        const auto binned = binnedXYZ(spectra[i]);
        error.pixelChromaticity = std::max(error.pixelChromaticity, chromaticity(imageXYZ, binned));
        error.pixelLuminance = std::max(error.pixelLuminance, std::abs(y(binned) / y(imageXYZ) - One<Float>()));
        imageSum += imageXYZ;
        binnedSum += binned;
      }
      error.meanChromaticity = chromaticity(imageSum, binnedSum);
      error.meanLuminance = std::abs(y(binnedSum) / y(imageSum) - One<Float>());
      return error;
    }

    static void logBinningError(const wchar_t *const what, const BinningError &error) {
      Logger::WriteMessage(
          (std::wstring{what} + L": pixels xy " + std::to_wstring(error.pixelChromaticity) + L", Y "
           + std::to_wstring(error.pixelLuminance) + L"; mean xy " + std::to_wstring(error.meanChromaticity) + L", Y "
           + std::to_wstring(error.meanLuminance) + L"\n")
              .c_str()
      );
    }

    // Keeps the runs it gets, in their order
    // The last run and its secondary rays
    struct RaysObserver final : RaytraceObserver {
      std::mutex mutex;
      std::condition_variable rendered;
      ASizeT run{};
      ASizeT secondaryRays{};
      std::shared_ptr<HDRImage> image;

      void notifyUpdate(const RaytraceConfiguration &configuration) override {
        std::lock_guard lock(mutex);
        run = configuration.runId;
        secondaryRays = configuration.statistics.secondaryRays;
        image = configuration.image;
        rendered.notify_all();
      }
    };

    struct RunObserver final : RaytraceObserver {
      std::mutex mutex;
      std::condition_variable rendered;
      std::vector<ASizeT> runs;

      void notifyUpdate(const RaytraceConfiguration &configuration) override {
        std::lock_guard lock(mutex);
        runs.push_back(configuration.runId);
        rendered.notify_all();
      }
    };

    // Waits until the run's tiles are being traced (or it is done) and returns its progress
    static std::shared_ptr<const RenderProgress> waitForTiles(Raytracer &raytracer, const ASizeT run) {
      for (;;) {
        const auto progress = raytracer.getProgress();
        if (progress && progress->runId() == run && progress->pass() >= RenderProgress::Pass::FirstRound) {
          return progress;
        }
        std::this_thread::yield();
      }
    }

    // The parameters of a render of the wall under the square light at the resolution, 16 sub-samples per pixel with
    // 64 shadow rays each (slow: seconds at 512 pixels), into the scene, the camera and the observer
    [[nodiscard]] static RaytraceParameters slowRender(
        Scene &scene, Camera &camera, RunObserver &observer, const ASizeT resolution, const bool cancellable
    ) {
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(wall());
      scene.getLights().push_back(squareLight());
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(10);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(8)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(resolution, resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 3;
      parameters.areaLightRays = 64;
      parameters.tileSize = 8;
      parameters.cancellable = cancellable;
      parameters.centerFirst = true;
      parameters.observer = &observer;
      parameters.camera = &camera;
      return parameters;
    }

    // Requests a slow render (slowRender) at the resolution, waits until its tiles are being traced or done, requests a
    // small second render and waits for it. Returns the runs the observer got. With aThirdBetween, a second slow
    // cancellable render comes between the two (it follows a cancelled one); tilesBetween then gets how many tiles it
    // rendered and how many it has.
    static std::vector<ASizeT> renderTwice(
        const ASizeT resolution, const bool cancellable, const bool aThirdBetween = false,
        Size2 *const tilesBetween = nullptr
    ) {
      Scene scene{};
      Camera camera{};
      RunObserver observer{};
      auto parameters = slowRender(scene, camera, observer, resolution, cancellable);

      Raytracer raytracer{};
      waitForTiles(raytracer, raytracer.trigger(parameters));
      auto between = std::shared_ptr<const RenderProgress>();
      if (aThirdBetween) {
        between = waitForTiles(raytracer, raytracer.trigger(parameters));
      }

      parameters.resolution = Size2(8, 8);
      parameters.cancellable = false;
      {
        std::unique_lock lock(observer.mutex);
        const auto last = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return !observer.runs.empty() && observer.runs.back() == last; });
      }
      if (between && tilesBetween) {
        *tilesBetween = Size2(between->tilesRendered(), static_cast<ASizeT>(between->tiles().count()));
      }
      return observer.runs;
    }

    // The parameters of a small render of the wall and the plate under ambient light with a mirror and a lamp, whose
    // light the mirror throws by a few photons, from irradiance records, into the scene, the camera and the observer
    [[nodiscard]] static RaytraceParameters mirrorRoom(Scene &scene, Camera &camera, RaysObserver &observer) {
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
      auto mirror = panel(
          Float3(static_cast<Float>(0.001), static_cast<Float>(0.2), static_cast<Float>(0.2)),
          Float3(NegativeOne<Float>(), Zero<Float>(), Zero<Float>()), Zero<Float4>()
      );
      mirror->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      mirror->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      mirror->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      scene.getSceneObjects().push_back(std::move(mirror));
      auto lamp = std::make_unique<LightInfo>();
      lamp->position = Float4(Zero<Float>(), Half<Float>(), Half<Float>(), One<Float>());
      lamp->emittance = One<RGBS>();
      scene.getLights().push_back(std::move(lamp));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(10);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(32)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.diffuseSamples = 16;
      parameters.irradianceCaching = true;
      parameters.causticPhotons = 1024;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(32, 32);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.tileSize = 8;
      parameters.observer = &observer;
      parameters.camera = &camera;
      return parameters;
    }

    // Waits until the run sends its photons
    static std::shared_ptr<const RenderProgress> waitForPhotons(Raytracer &raytracer, const ASizeT run) {
      for (;;) {
        auto progress = raytracer.getProgress();
        if (progress && progress->runId() == run && progress->pass() != RenderProgress::Pass::Pending) {
          Assert::IsTrue(progress->pass() == RenderProgress::Pass::CausticPhotons, L"at its photons", LINE_INFO());
          return progress;
        }
        std::this_thread::yield();
      }
    }

    static Float rgbSum(const Float4 &rgb) {
      return x(rgb) + y(rgb) + z(rgb);
    }

    // The XYZ of an image's sRGB-linear colour (its w left out)
    [[nodiscard]] static Float4 xyzOf(const Float4 &rgb) {
      return color::sRGBLinearToXYZ() * zeroW(rgb);
    }

    // Whether two XYZ colours have the same chromaticity (x and y within the tolerance)
    [[nodiscard]] static bool sameChromaticity(const Float4 &a, const Float4 &b, const Float tolerance) {
      const auto sumA = x(a) + y(a) + z(a);
      const auto sumB = x(b) + y(b) + z(b);
      return std::abs(x(a) / sumA - x(b) / sumB) <= tolerance && std::abs(y(a) / sumA - y(b) / sumB) <= tolerance;
    }

    // A narrow band of luminance 1, a line for width 0
    [[nodiscard]] static std::shared_ptr<const spectral::CumulativeSpectrum>
    narrowBand(const Float peak, const Float width) {
      return std::make_shared<const spectral::CumulativeSpectrum>(
          spectral::CumulativeSpectrum::narrowBand(peak, width)
      );
    }

  public:
    TEST_METHOD(diffuseRaysEstimateAnEmittersIrradianceAsALightsFormFactor) {
      // a box light of the square lights the wall by its exact form factor, the square as an emissive object (no
      // light) by the diffuse rays that find it: the same irradiance
      Scene lit{};
      setUpEmpty(lit);
      lit.getSceneObjects().push_back(wall());
      lit.getLights().push_back(squareLight());
      const auto byLight = renderWallCenter(lit, 0);

      Scene glowing{};
      setUpEmpty(glowing);
      glowing.getSceneObjects().push_back(wall());
      glowing.getSceneObjects().push_back(squareEmitter());
      const auto byDiffuseRays = renderWallCenter(glowing, 64);

      Assert::IsTrue(rgbSum(byLight) > static_cast<Float>(0.1), L"the light reaches the wall", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), rgbSum(byDiffuseRays) / rgbSum(byLight), static_cast<Float>(0.02), L"the same irradiance",
          LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), rgbSum(renderWallCenter(glowing, 0)), static_cast<Float>(1e-6),
          L"no light without diffuse rays", LINE_INFO()
      );
    }

    TEST_METHOD(lightsHighlightIsTheGlossyReflectionOfAnEmitterOfItsRadianceAndShape) {
      // One specular BRDF: the wall's highlight of the square box light (shadow rays alone) and its glossy reflection
      // of the emissive square of the same radiance (glossy rays alone) agree, for a lobe of the weight 0.5 and F0 0.5
      // (Schlick's per microfacet in both) and for a dielectric interface (the indices' Fresnel)
      const auto render = [](std::unique_ptr<SceneObject> wallObject, const bool light) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(std::move(wallObject));
        if (light) {
          scene.getLights().push_back(squareLight());
        } else {
          scene.getSceneObjects().push_back(squareEmitter());
        }
        RaytraceParameters parameters{};
        // the glossy rays are many more: they shrink with the lobe's reflectance (0.04 of glass at normal incidence)
        parameters.areaLightRays = light ? 256 : 0;
        parameters.glossySamples = light ? 0 : 2048;
        return rgbSum(renderWallCenter(scene, parameters, 15));
      };

      const auto highlight = render(glossyWall(Half<Float>(), Half<Float>(), Half<Float>()), true);
      const auto reflection = render(glossyWall(Half<Float>(), Half<Float>(), Half<Float>()), false);
      Assert::IsTrue(highlight > static_cast<Float>(0.01), L"a highlight", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), reflection / highlight, static_cast<Float>(0.03), L"opaque: the same light", LINE_INFO()
      );

      // dark glass, seen from outside: it absorbs what it refracts (an absorption length of a 20th of the wall's
      // thickness), so that the pane shows no second reflection of its back, which the shadow rays don't sample
      const auto glass = [] {
        auto object = glossyWall(One<Float>(), Zero<Float>(), Half<Float>());
        object->setTransmittanceShader(
            std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e-4)))));
        object->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
        ));
        return object;
      };
      const auto glassHighlight = render(glass(), true);
      const auto glassReflection = render(glass(), false);
      Assert::IsTrue(glassHighlight > static_cast<Float>(0.001), L"a highlight of glass", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), glassReflection / glassHighlight, static_cast<Float>(0.03), L"glass: the same light",
          LINE_INFO()
      );
    }

    TEST_METHOD(aCameraInACloudyBlockSeesThroughIt) {
      // A white sky through a block without reflections that absorbs within a length of 2: from in it half a unit up
      // to its side, from before it one all through
      const auto render = [](const Float place) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        auto block = panel(Float3(Half<Float>()), Float3(Zero<Float>(), Zero<Float>(), place), Zero<Float4>());
        block->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        block->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(Two<Float4>())));
        scene.getSceneObjects().push_back(std::move(block));
        return rgbSum(renderWallCenter(scene, RaytraceParameters(), 3));
      };
      // (the camera stands at z = 3.2)
      const auto sky = render(static_cast<Float>(10));
      Assert::AreEqual(
          static_cast<Float>(0.7788), render(static_cast<Float>(3.2)) / sky, static_cast<Float>(0.005), L"from in it",
          LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.6065), render(Zero<Float>()) / sky, static_cast<Float>(0.005), L"through it",
          LINE_INFO()
      );
    }

    TEST_METHOD(coatedWhiteSurfaceReflectsAtMostTheLightAroundIt) {
      // White furnace: a white diffuse base under a specular lobe of F0 0.04 in a uniform sky of
      // white (the background and the ambient light): it reflects at most the sky's radiance at every angle, also
      // where the lobe reflects most (towards grazing angles), and about all of it; a mirror lobe (Whitted) as well
      const auto render = [](const Float tilt, const Float roughness, const bool withWall) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>(), One<RGBS>());
        if (withWall) {
          auto object = std::make_unique<SceneObject>("coated wall");
          object->setForm(std::make_unique<Box>());
          object->scale(Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)));
          object->rotate(Float3(Zero<Float>(), tilt, Zero<Float>()));
          object->translate(Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()));
          const auto none = Zero<Float4>();
          object->setDiffusionShader(
              std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          object->setReflectanceShader(
              std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          object->setSpecularShader(
              std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(0.04)))));
          object->setRoughnessShader(
              std::make_unique<Resources::ConstMaterialShader>(Float4(roughness, roughness, roughness, Zero<Float>())));
          object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
          object->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
          object->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
              RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
          ));
          scene.getSceneObjects().push_back(std::move(object));
        } else {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(0.1)), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()),
              Zero<Float4>()
          ));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 64;
        return rgbSum(renderWallCenter(scene, parameters, 3));
      };

      const auto sky = render(Zero<Float>(), Zero<Float>(), false);
      Assert::IsTrue(sky > Half<Float>(), L"the sky", LINE_INFO());
      for (const auto roughness : floatArray({0.0, 0.3})) {
        for (const auto tilt : floatArray({0, 60, 80})) {
          const auto albedo = render(tilt, roughness, true) / sky;
          Assert::IsTrue(albedo < static_cast<Float>(1.005), L"at most the sky", LINE_INFO());
          Assert::IsTrue(albedo > static_cast<Float>(0.96), L"about all of it", LINE_INFO());
        }
      }
    }

    TEST_METHOD(roughWhiteConductorReflectsAllTheLightAroundIt) {
      // White furnace: a conductor of F0 1 (white) in a uniform white sky reflects about all of it at
      // every angle and roughness, with the multiple scattering between its microfacets compensated (single
      // scattering loses up to half at roughness 1 and grazing angles)
      const auto render = [](const Float tilt, const Float roughness, const bool withWall) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        if (withWall) {
          auto object = glossyWall(One<Float>(), One<Float>(), roughness);
          object->rotate(Float3(Zero<Float>(), tilt, Zero<Float>()));
          scene.getSceneObjects().push_back(std::move(object));
        } else {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(0.1)), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()),
              Zero<Float4>()
          ));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 256;
        return rgbSum(renderWallCenter(scene, parameters, 3));
      };

      const auto sky = render(Zero<Float>(), Zero<Float>(), false);
      for (const auto roughness : floatArray({0.3, 0.7, 1.0})) {
        for (const auto tilt : floatArray({0, 60, 80})) {
          Assert::AreEqual(
              One<Float>(), render(tilt, roughness, true) / sky, static_cast<Float>(0.02), L"all of it", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(roughMeasuredMetalReflectsItsAlbedoOfTheLightAroundIt) {
      // A measured metal's lobe (F0 and F82 tables: Schlick's curve less the edge term) in a uniform white sky reflects
      // its directional albedo at every angle and roughness: the glossy rays' Fresnel reflectance with its edge term
      // (SpecularFresnel::angularTerms) and the compensation agree with the albedo tables' E_6. Flat tables, F0 0.9 and
      // F82 0.75: an edge as strong as aluminium's
      const auto f0 = static_cast<Float>(0.9);
      const auto f82 = static_cast<Float>(0.75);
      const auto render = [&](const Float tilt, const Float roughness, const bool withWall) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        if (withWall) {
          const auto table = [](const Float value) {
            const std::array values{value, value};
            return std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::measured(static_cast<Float>(380), static_cast<Float>(400), values)
            );
          };
          const auto constant = [](const Float4 &value) {
            return std::make_unique<Resources::ConstMaterialShader>(value);
          };
          ObjectShader::Material material{};
          material.diffusion = constant(Zero<Float4>());
          material.reflectance = constant(zeroW(One<Float4>()));
          material.specular = constant(zeroW(Float4(f0)));
          material.roughness = constant(Float4(roughness, roughness, roughness, Zero<Float>()));
          material.transmittance = constant(Zero<Float4>());
          material.refractionEta =
              constant(RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum));
          material.emittance = constant(Zero<Float4>());
          material.specularSpectrum = {scene.addColorSpectrum(table(f0)), true, zeroW(Float4(f0))};
          material.edgeSpectrum = scene.addColorSpectrum(table(f82));
          auto object = wall();
          object->setMaterial(std::move(material));
          object->rotate(Float3(Zero<Float>(), tilt, Zero<Float>()));
          scene.getSceneObjects().push_back(std::move(object));
        } else {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(0.1)), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()),
              Zero<Float4>()
          ));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 256;
        return rgbSum(renderWallCenter(scene, parameters, 3));
      };

      const auto edged = brdf::SpecularFresnel::opaque(
          One<spectral::SpectralVector>(), spectral::SpectralVector(f0), spectral::SpectralVector(f82)
      );
      const auto schlick = brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), spectral::SpectralVector(f0));
      const auto sky = render(Zero<Float>(), Zero<Float>(), false);
      for (const auto roughness : floatArray({0.3, 0.7})) {
        for (const auto tilt : floatArray({0, 60, 80})) {
          const auto cosine = std::cos(tilt * Pi<Float>() / static_cast<Float>(180));
          const auto albedo = x1(edged.directionalAlbedo(cosine, roughness));
          Assert::AreEqual(
              One<Float>(), render(tilt, roughness, true) / sky / albedo, static_cast<Float>(0.01), L"its albedo",
              LINE_INFO()
          );
          if (tilt > static_cast<Float>(70)) {
            // the edge term shows: Schlick's lobe of that F0 reflects more there (8 % at roughness 0.3, 3 % at 0.7;
            // the render is within 0.3 % of the edged lobe's albedo)
            Assert::IsTrue(
                x1(schlick.directionalAlbedo(cosine, roughness)) > albedo * static_cast<Float>(1.025),
                L"below Schlick's", LINE_INFO()
            );
          }
        }
      }
    }

    TEST_METHOD(roughGlassPassesAndReflectsAllTheLightAroundIt) {
      // White furnace: a thin pane of rough clear glass in a uniform white sky shows the sky, what its faces reflect
      // and transmit (and reflect totally inside) adding up, with the multiple scattering between the microfacets
      // compensated; under a film of the index 2 too, which reflects and transmits by its interference
      const auto render = [](const bool withPane, const Float film = Zero<Float>(),
                             const Float roughness = static_cast<Float>(0.7), const ASizeT superSampling = 3) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        if (withPane) {
          auto pane = glossyWall(One<Float>(), Zero<Float>(), roughness);
          pane->rotate(Float3(Zero<Float>(), static_cast<Float>(30), Zero<Float>()));
          pane->setTransmittanceShader(
              std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6)))));
          pane->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
              RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
          ));
          pane->setFilm(std::make_unique<Resources::ConstMaterialShader>(Float4(film)), Two<Float>());
          scene.getSceneObjects().push_back(std::move(pane));
        } else {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(0.1)), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()),
              Zero<Float4>()
          ));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 64;
        parameters.maxTraceDepth = 16;
        return rgbSum(renderWallCenter(scene, parameters, superSampling));
      };
      const auto sky = render(false);
      Assert::AreEqual(One<Float>(), render(true) / sky, static_cast<Float>(0.03), L"the sky", LINE_INFO());
      // (the compensation is the bare interface's: at a roughness of 0.7 a film loses 3 to 6 % of the light)
      for (const auto film : floatArray({70, 200, 400})) {
        Assert::AreEqual(
            One<Float>(), render(true, film, static_cast<Float>(0.3), 31) / sky, static_cast<Float>(0.03),
            L"under a film", LINE_INFO()
        );
      }
    }

    TEST_METHOD(whiteMilkGlassUnderAFilmReflectsAtMostTheLightAroundIt) {
      // White furnace: a slab whose white diffusion takes all that its surface lets pass, under a film that reflects up
      // to a third: the diffuse base gets and gives back what the film leaves, not what the bare glass would
      const auto render = [](const Float tilt, const Float film, const bool withSlab) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>(), One<RGBS>());
        if (withSlab) {
          auto slab = glossyWall(One<Float>(), Zero<Float>(), Zero<Float>());
          slab->rotate(Float3(Zero<Float>(), tilt, Zero<Float>()));
          slab->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          slab->setTransmittanceShader(
              std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6)))));
          slab->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
              RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
          ));
          slab->setFilm(
              std::make_unique<Resources::ConstMaterialShader>(Float4(film)), static_cast<Float>(2.3)
          );
          scene.getSceneObjects().push_back(std::move(slab));
        } else {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(0.1)), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()),
              Zero<Float4>()
          ));
        }
        return rgbSum(renderWallCenter(scene, RaytraceParameters{}, 3));
      };
      const auto sky = render(Zero<Float>(), Zero<Float>(), false);
      for (const auto film : floatArray({0, 60, 350})) {
        for (const auto tilt : floatArray({0, 60})) {
          Assert::AreEqual(
              One<Float>(), render(tilt, film, true) / sky, static_cast<Float>(0.015), L"all the light", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aFilmColoursWhatItLetsThrough) {
      // a glowing white wall behind a pane of air, a film of the index 2.4 on both of its faces: half a wave of green
      // thick it lets green pass and holds red and blue back, a quarter of a wave it holds all back, green the most:
      // (1 - R) / (1 + R) of the two faces, R = ((2.4^2 - 1) / (2.4^2 + 1))^2
      const auto render = [](const Float thickness) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>()), Zero<Float4>(), zeroW(One<Float4>())
        ));
        auto pane = glossyWall(One<Float>(), Zero<Float>(), Zero<Float>());
        pane->setTransmittanceShader(
            std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
        );
        pane->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
        ));
        pane->setFilm(std::make_unique<Resources::ConstMaterialShader>(Float4(thickness)), static_cast<Float>(2.4));
        scene.getSceneObjects().push_back(std::move(pane));
        RaytraceParameters parameters{};
        parameters.maxTraceDepth = 24;
        return renderWallCenter(scene, parameters, 3);
      };
      const auto open = render(Zero<Float>());
      const auto half = render(static_cast<Float>(550.0 / 2.0 / 2.4)) / open;
      Assert::IsTrue(y(half) > static_cast<Float>(0.9), L"green passes", LINE_INFO());
      Assert::IsTrue(x(half) < y(half) - static_cast<Float>(0.03), L"red less", LINE_INFO());
      Assert::IsTrue(z(half) < y(half) - static_cast<Float>(0.1), L"blue less", LINE_INFO());
      const auto quarter = render(static_cast<Float>(550.0 / 4.0 / 2.4)) / open;
      Assert::AreEqual(static_cast<Float>(0.338), y(quarter), static_cast<Float>(0.02), L"green held back", LINE_INFO());
    }

    TEST_METHOD(transmissionSharesWhatTheLobeLeavesWithTheDiffusion) {
      // a thin pane of clear glass in front of an emitting wall: the diffusion 0.5 halves what passes each of its
      // faces (the pane reflects the black sky)
      const auto render = [](const Float diffusion) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>()), Zero<Float4>(), zeroW(One<Float4>())
        ));
        auto pane = glossyWall(One<Float>(), Zero<Float>(), Zero<Float>());
        pane->setDiffusionShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(diffusion, diffusion, diffusion, Zero<Float>())));
        pane->setTransmittanceShader(
            std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
        );
        pane->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
        ));
        scene.getSceneObjects().push_back(std::move(pane));
        return rgbSum(renderWallCenter(scene, 0, false, 0));
      };
      const auto clear = render(Zero<Float>());
      Assert::IsTrue(clear > Half<Float>(), L"the wall through the pane", LINE_INFO());
      Assert::AreEqual(
          sqr(One<Float>() - Half<Float>()), render(Half<Float>()) / clear, static_cast<Float>(0.005),
          L"half at each face", LINE_INFO()
      );
    }

    // A render of the prism (prismRender): the XYZ of its middle row and the secondary rays it traced
    struct PrismRender {
      std::vector<Float4> row;
      ASizeT secondaryRays{};
    };

    // The middle row of a 64 x 64 view of 4 degrees from (0, 0, 3.2) towards -z, through a prism of crown glass
    // (N-BK7's index at the d line) at its least deviation, of a white slit 38.6 degrees to the right behind it (the
    // layout from a trace of the d line through the prism: the camera's axis passes the middle of the entry face), the
    // prism dispersing as given, a refraction into up to dispersionRays rays; Whitted ray tracing (one context of 8
    // wavelengths)
    [[nodiscard]] static PrismRender prismRender(const spectral::Dispersion &dispersion, const ASizeT dispersionRays = 8) {
      Scene scene{};
      setUpEmpty(scene);
      auto prism = std::make_unique<SceneObject>("prism");
      prism->setForm(std::make_unique<TriangularPrism>());
      prism->scale(Float3(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.3)));
      prism->rotate(Float3(Zero<Float>(), static_cast<Float>(70.68), Zero<Float>()));
      prism->translate(Float3(static_cast<Float>(0.11375), Zero<Float>(), Zero<Float>()));
      prism->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      prism->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
      );
      prism->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(RefractionIndices::refractionEta(
          RefractionIndices::Vacuum, spectral::Dispersion::indexOf(spectral::Glass::BK7)
      )));
      prism->setDispersion(dispersion);
      scene.getSceneObjects().push_back(std::move(prism));
      // 0.01 wide, upright, 2 behind the prism along the d line's way out
      scene.getSceneObjects().push_back(panel(
          Float3(static_cast<Float>(0.005), Two<Float>(), static_cast<Float>(0.005)),
          Float3(static_cast<Float>(1.335), Zero<Float>(), static_cast<Float>(-1.70943)), Zero<Float4>(),
          zeroW(One<Float4>())
      ));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(4);
      constexpr auto Resolution = ASizeT{64};
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 8;
      parameters.glossySamples = 0;
      parameters.dispersionRays = dispersionRays;
      parameters.areaLightRays = 0;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(Resolution, Resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 0;
      parameters.observer = &observer;
      parameters.camera = &camera;
      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });

      PrismRender render{};
      const auto* middle = observer.image->getData() + Resolution * Resolution / 2;
      for (auto column = Zero<ASizeT>(); column < Resolution; ++column) {
        render.row.push_back(xyzOf(Float4(middle + column)));
      }
      render.secondaryRays = observer.secondaryRays;
      return render;
    }

    // The XYZ of the prism's middle row (prismRender)
    [[nodiscard]] static std::vector<Float4> prismRow(const spectral::Dispersion &dispersion) {
      return prismRender(dispersion).row;
    }

    // The chromaticity x and y of an XYZ colour
    [[nodiscard]] static Float2 chromaticity(const Float4 &xyz) {
      const auto sum = x(xyz) + y(xyz) + z(xyz);
      return Float2(x(xyz) / sum, y(xyz) / sum);
    }

    // The pixels of a row brighter than a hundredth of its brightest: the first and the last
    [[nodiscard]] static std::pair<ASizeT, ASizeT> litPixels(const std::vector<Float4> &row) {
      auto brightest = Zero<Float>();
      for (const auto &pixel : row) {
        brightest = std::max(brightest, y(pixel));
      }
      auto first = row.size();
      auto last = Zero<ASizeT>();
      for (auto column = Zero<ASizeT>(); column < row.size(); ++column) {
        if (y(row[column]) > brightest / static_cast<Float>(100)) {
          first = std::min(first, column);
          last = column;
        }
      }
      return {first, last};
    }

    TEST_METHOD(aPrismSpreadsAWhiteSlitIntoARainbow) {
      // without dispersion the slit stays one white line 2 pixels wide; the crown glass spreads it into a band of 9,
      // from violet (x 0.15, y 0.02) to red (x 0.73, y 0.27): the lanes' images side by side, each refracted by its
      // own index
      const auto plain = prismRow(spectral::Dispersion());
      const auto [plainFirst, plainLast] = litPixels(plain);
      Assert::IsTrue(plainFirst <= plainLast, L"the slit through the prism", LINE_INFO());
      Assert::IsTrue(plainLast - plainFirst <= 2, L"a narrow line", LINE_INFO());
      for (auto column = plainFirst; column <= plainLast; ++column) {
        const auto white = chromaticity(plain[column]);
        Assert::AreEqual(x(chromaticity(plain[plainFirst])), x(white), static_cast<Float>(0.01), L"white", LINE_INFO());
      }

      const auto dispersed = prismRow(spectral::Dispersion::of(spectral::Glass::BK7));
      const auto [first, last] = litPixels(dispersed);
      Assert::IsTrue(last - first + 1 >= 3 * (plainLast - plainFirst + 1), L"a band", LINE_INFO());
      const auto one = chromaticity(dispersed[first]);
      const auto other = chromaticity(dispersed[last]);
      // red (x above 0.6) at one end, blue or violet (x below 0.2) at the other
      Assert::IsTrue(std::max(x(one), x(other)) > static_cast<Float>(0.6), L"red at an end", LINE_INFO());
      Assert::IsTrue(std::min(x(one), x(other)) < static_cast<Float>(0.2), L"blue at the other", LINE_INFO());
    }

    TEST_METHOD(aRefractionSplitsIntoAtMostTheDispersionRays) {
      // one ray: a narrow line, as many rays as without dispersion (28672: a ray per refraction); two rays at each of
      // the two refractions: more, and a band; eight (one per lane): twice those of two (98304 against 49152)
      const auto glass = spectral::Dispersion::of(spectral::Glass::BK7);
      const auto plain = prismRender(spectral::Dispersion());
      const auto one = prismRender(glass, 1);
      const auto two = prismRender(glass, 2);
      const auto all = prismRender(glass);
      Assert::AreEqual(plain.secondaryRays, one.secondaryRays, L"one ray", LINE_INFO());
      Assert::AreEqual(plain.secondaryRays, prismRender(glass, 0).secondaryRays, L"0 as 1", LINE_INFO());
      Assert::IsTrue(two.secondaryRays > one.secondaryRays, L"two rays", LINE_INFO());
      Assert::IsTrue(all.secondaryRays > two.secondaryRays, L"eight rays", LINE_INFO());
      const auto [plainFirst, plainLast] = litPixels(plain.row);
      const auto [oneFirst, oneLast] = litPixels(one.row);
      const auto [twoFirst, twoLast] = litPixels(two.row);
      Assert::IsTrue(oneLast - oneFirst <= plainLast - plainFirst, L"a line", LINE_INFO());
      Assert::IsTrue(twoLast - twoFirst > plainLast - plainFirst, L"a band", LINE_INFO());
    }

    TEST_METHOD(aPrismOutsideItsDispersionsDomainDoesNotDisperse) {
      // an Abbe number of 0.1 at the prism's index, below the least (the scene model rejects it): the red indices
      // below 0 reflected more than all light, and the rays inside the prism gained light at every reflection, so the
      // visibility cutoff never ended them (in the Dispersion scene with glossy rays, a render that never finished).
      // Its hits refract by the one index: as the prism without dispersion, ray for ray
      const auto plain = prismRender(spectral::Dispersion());
      const auto outside = prismRender(spectral::Dispersion::abbe(static_cast<Float>(0.1)));
      Assert::AreEqual(plain.secondaryRays, outside.secondaryRays, L"the rays", LINE_INFO());
      for (auto column = Zero<ASizeT>(); column < plain.row.size(); ++column) {
        Assert::IsTrue(allTrue(plain.row[column] == outside.row[column]), L"the pixels", LINE_INFO());
      }
    }

    TEST_METHOD(aGroupInsideAPrismReflectsByItsOwnLanes) {
      // an Abbe number of 1: inside the prism the violet lanes reflect totally where the others refract out. A group
      // of the others reflects by its own lanes' reflectance, a few percent, and the cutoff ends it soon: 133864 rays
      // against 98304 of N-BK7. By all lanes' largest reflectance, the violet's 1, the groups reflected at full
      // importance up to the trace depth: 244488
      const auto strong = prismRender(spectral::Dispersion::abbe(One<Float>()));
      const auto crown = prismRender(spectral::Dispersion::of(spectral::Glass::BK7));
      Assert::IsTrue(strong.secondaryRays < crown.secondaryRays * 3 / 2, L"groups end by their own light", LINE_INFO());
    }

    TEST_METHOD(aPrismAtTheLeastAbbeNumberRendersFinitely) {
      // the strongest dispersion the prism's index allows: its red indices just above 0
      const auto nd = spectral::Dispersion::indexOf(spectral::Glass::BK7);
      const auto row = prismRow(spectral::Dispersion::abbe(
          spectral::Dispersion::leastAbbeNumber(nd) * (One<Float>() + static_cast<Float>(0.01))
      ));
      for (const auto &pixel : row) {
        Assert::IsTrue(allTrue(pixel == pixel) && x(pixel) < std::numeric_limits<Float>::infinity(), L"finite",
                       LINE_INFO());
      }
    }

    // The XYZ of a 64 x 64 view of 20 degrees from (0, 0, 3.2) towards -z through a prism of dense flint glass (SF11's
    // index at the d line) of roughness 0.15 at its least deviation, of a white slit 66.3 degrees to the right behind
    // it (the layout as prismRender's, the entry face filling the view's right four fifths), the prism dispersing as
    // given; 3 x 3 sub-samples, 16 glossy samples, the sample pattern of the seed offset; or a preview: one sub-sample
    // per pixel, denoised or not
    enum class PrismSampling { Full, Preview, DenoisedPreview };

    [[nodiscard]] static std::vector<Float4> roughPrismImage(
        const spectral::Dispersion &dispersion, const UInt_32 seed, const PrismSampling sampling = PrismSampling::Full
    ) {
      Scene scene{};
      setUpEmpty(scene);
      auto prism = std::make_unique<SceneObject>("prism");
      prism->setForm(std::make_unique<TriangularPrism>());
      prism->scale(Float3(static_cast<Float>(1.2), One<Float>(), static_cast<Float>(1.2)));
      prism->rotate(Float3(Zero<Float>(), static_cast<Float>(56.83), Zero<Float>()));
      prism->translate(Float3(static_cast<Float>(0.53541), Zero<Float>(), Zero<Float>()));
      prism->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      prism->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Float4(static_cast<Float>(0.15))));
      prism->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      prism->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
      );
      prism->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(RefractionIndices::refractionEta(
          RefractionIndices::Vacuum, spectral::Dispersion::indexOf(spectral::Glass::SF11)
      )));
      prism->setDispersion(dispersion);
      scene.getSceneObjects().push_back(std::move(prism));
      // 0.02 wide, upright, 2 behind the prism along the d line's way out, 8 times white
      scene.getSceneObjects().push_back(panel(
          Float3(static_cast<Float>(0.01), Two<Float>(), static_cast<Float>(0.01)),
          Float3(static_cast<Float>(3.31648), Zero<Float>(), static_cast<Float>(-1.80288)), Zero<Float4>(),
          zeroW(Float4(static_cast<Float>(8)))
      ));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(20);
      constexpr auto Resolution = ASizeT{64};
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 8;
      parameters.glossySamples = 16;
      parameters.areaLightRays = 0;
      parameters.denoise = sampling == PrismSampling::DenoisedPreview;
      parameters.seedOffset = seed;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(Resolution, Resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = sampling == PrismSampling::Full ? 2 : 0;
      parameters.observer = &observer;
      parameters.camera = &camera;
      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });

      std::vector<Float4> image;
      for (auto pixel = Zero<ASizeT>(); pixel < Resolution * Resolution; ++pixel) {
        image.push_back(xyzOf(Float4(observer.image->getData() + pixel)));
      }
      return image;
    }

    // The band through the rough prism (roughPrismImage): the rows 24 to 39, the columns 12 to 63 that see the slit
    // through the prism's entry face
    static constexpr auto BandRows = std::pair<ASizeT, ASizeT>{24, 40};
    static constexpr auto BandColumns = std::pair<ASizeT, ASizeT>{12, 64};

    // The chromaticity x of the band's four quarters, left to right (their summed XYZ)
    [[nodiscard]] static std::array<Float, 4> bandProfile(const std::vector<Float4> &image) {
      std::array<Float, 4> profile{};
      const auto width = (BandColumns.second - BandColumns.first) / profile.size();
      for (auto quarter = Zero<ASizeT>(); quarter < profile.size(); ++quarter) {
        auto sum = Zero<Float4>();
        for (auto row = BandRows.first; row < BandRows.second; ++row) {
          for (auto column = BandColumns.first + quarter * width; column < BandColumns.first + (quarter + 1) * width;
               ++column) {
            sum += image[row * 64 + column];
          }
        }
        profile[quarter] = x(chromaticity(sum));
      }
      return profile;
    }

    // The colour noise between two renders of the band (other sample patterns): the root mean square of the
    // differences of their 4 x 4 blocks' opponent colours (X / Xn - Y and Z / Zn - Y, Xn and Zn D65's), per sqrt 2,
    // relative to the band's mean luminance
    [[nodiscard]] static Float colourNoise(const std::vector<Float4> &one, const std::vector<Float4> &other) {
      const auto opponents = [](const Float4 &xyz) {
        return Float2(x(xyz) / static_cast<Float>(0.9505) - y(xyz), z(xyz) / static_cast<Float>(1.089) - y(xyz));
      };
      auto squares = Zero<Float>();
      auto luminance = Zero<Float>();
      auto blocks = Zero<ASizeT>();
      for (auto row = BandRows.first; row < BandRows.second; row += 4) {
        for (auto column = BandColumns.first; column < BandColumns.second; column += 4) {
          auto sumOne = Zero<Float4>();
          auto sumOther = Zero<Float4>();
          for (auto pixel = Zero<ASizeT>(); pixel < 16; ++pixel) {
            sumOne += one[(row + pixel / 4) * 64 + column + pixel % 4];
            sumOther += other[(row + pixel / 4) * 64 + column + pixel % 4];
          }
          const auto difference = opponents(sumOne) - opponents(sumOther);
          squares += x(difference) * x(difference) + y(difference) * y(difference);
          luminance += (y(sumOne) + y(sumOther)) / Two<Float>();
          ++blocks;
        }
      }
      return std::sqrt(squares / static_cast<Float>(blocks) / Two<Float>()) / (luminance / static_cast<Float>(blocks));
    }

    TEST_METHOD(aRoughDenseFlintPrismBlursTheRainbow) {
      // the microfacets blur the slit over the prism's face by more than its wavelengths spread apart (both faces
      // rough: each refraction samples a wavelength's index and weighs every wavelength by its own density): the
      // band's colour runs from bluish to reddish, x 0.301, 0.311, 0.320 and 0.327 by quarters (as a render of 10 x
      // 10 sub-samples at 512 x 512: 0.304 to 0.334 by eighths); without dispersion it stays white, x 0.313
      const auto plain = bandProfile(roughPrismImage(spectral::Dispersion(), 0));
      const auto dispersed = bandProfile(roughPrismImage(spectral::Dispersion::of(spectral::Glass::SF11), 0));
      for (auto quarter = One<ASizeT>(); quarter < dispersed.size(); ++quarter) {
        Assert::IsTrue(dispersed[quarter] > dispersed[quarter - 1], L"redder to the right", LINE_INFO());
        Assert::AreEqual(plain[0], plain[quarter], static_cast<Float>(0.002), L"white", LINE_INFO());
      }
      Assert::IsTrue(dispersed[3] - dispersed[0] > static_cast<Float>(0.015), L"a gradient", LINE_INFO());
    }

    // The band's summed XYZ (roughPrismImage) over the sample patterns of four seed offsets
    [[nodiscard]] static Float4 bandLight(const spectral::Dispersion &dispersion, const PrismSampling sampling) {
      auto sum = Zero<Float4>();
      for (auto seed = Zero<UInt_32>(); seed < 4; ++seed) {
        const auto image = roughPrismImage(dispersion, seed, sampling);
        for (auto row = BandRows.first; row < BandRows.second; ++row) {
          for (auto column = BandColumns.first; column < BandColumns.second; ++column) {
            sum += image[row * 64 + column];
          }
        }
      }
      return sum;
    }

    TEST_METHOD(aPreviewOfARoughPrismKeepsTheSlitsLight) {
      // a preview's few rays through rough glass find the slit in a few pixels, far brighter than the others: the
      // denoiser's limit of single bright pixels took 85 % of the band's light (and left a band behind a prism of
      // roughness 0.06, whose exit splits the wavelengths, purple). Their light above their neighbours' mean now
      // spreads over the prism's face: the band keeps its light (here 1.05 of four other previews', which scatter;
      // 0.95 at 512 x 512) and its colour (x +0.001, y +0.008)
      const auto glass = spectral::Dispersion::of(spectral::Glass::SF11);
      const auto raw = bandLight(glass, PrismSampling::Preview);
      const auto denoised = bandLight(glass, PrismSampling::DenoisedPreview);
      Assert::IsTrue(y(denoised) > static_cast<Float>(0.8) * y(raw), L"the light stays", LINE_INFO());
      Assert::IsTrue(y(denoised) < static_cast<Float>(1.25) * y(raw), L"no more light", LINE_INFO());
      Assert::AreEqual(
          x(chromaticity(raw)), x(chromaticity(denoised)), static_cast<Float>(0.015), L"the colour's x", LINE_INFO()
      );
      Assert::AreEqual(
          y(chromaticity(raw)), y(chromaticity(denoised)), static_cast<Float>(0.015), L"the colour's y", LINE_INFO()
      );
    }

    TEST_METHOD(aRoughDenseFlintPrismsColoursHaveLittleNoise) {
      // between two sample patterns, the band's 4 x 4 blocks differ in colour by 0.07 of its luminance (0.03 without
      // dispersion, the hero wavelengths' own noise); a lane per ray (option B of the backlog item) had twenty times
      // the dispersed prism's colour noise at 512 x 512
      const auto glass = spectral::Dispersion::of(spectral::Glass::SF11);
      const auto noise = colourNoise(roughPrismImage(glass, 0), roughPrismImage(glass, 1));
      Assert::IsTrue(noise < static_cast<Float>(0.12), L"colour noise", LINE_INFO());
    }

    TEST_METHOD(aFloorDoesNotShadowADirectionalLightAtItsHorizon) {
      // A directional light along the view, at the horizon of an infinite floor below the wall: a plane rotated by -90
      // degrees. The wall's shadow ray runs parallel to the floor and reaches the light; when cos 90 degrees rounded
      // to -4.4e-8, the tilted floor met it 3e7 away.
      const auto render = [](const bool withFloor) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        if (withFloor) {
          auto floor =
              panel(One<Float3>(), Float3(Zero<Float>(), -OneHalf<Float>(), Zero<Float>()), zeroW(One<Float4>()));
          floor->setForm(std::make_unique<Plane>());
          floor->rotate(Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>()));
          scene.getSceneObjects().push_back(std::move(floor));
        }
        auto light = std::make_unique<LightInfo>();
        light->emittance = One<RGBS>();
        light->direction = OneZ<Float4>();
        scene.getLights().push_back(std::move(light));
        return rgbSum(renderWallCenter(scene, 0, false, 0));
      };
      const auto open = render(false);
      Assert::IsTrue(open > static_cast<Float>(0.1), L"the light reaches the wall", LINE_INFO());
      Assert::AreEqual(open, render(true), static_cast<Float>(1e-6), L"also above the floor", LINE_INFO());
    }

    TEST_METHOD(noFacetOfACoarseBallLiesInItsOwnShadow) {
      // A lathe of 8 cones for a ball, as a directional light from above and the side grazes it: from the light's pole
      // to the shadow's edge the light falls off by the cosine as on a real one, no cone that faces away is dark
      const auto rendered = [](std::unique_ptr<const Form> form) {
        Scene scene{};
        setUpEmpty(scene);
        // (as large as the view)
        auto ball = panel(
            Float3(static_cast<Float>(0.013)), Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
            zeroW(One<Float4>())
        );
        ball->setForm(std::move(form));
        scene.getSceneObjects().push_back(std::move(ball));
        auto light = std::make_unique<LightInfo>();
        light->emittance = One<RGBS>();
        light->direction = normalize3(
            Float4(static_cast<Float>(0.1), One<Float>(), static_cast<Float>(0.3), Zero<Float>())
        );
        scene.getLights().push_back(std::move(light));
        ImageObserver observer;
        static_cast<void>(renderView(scene, RaytraceParameters{}, 64, 1, observer));
        return observer.image;
      };
      std::vector<Float2> profile;
      for (auto index = 0; index <= 8; ++index) {
        const auto angle = Pi<double>() * index / 8;
        profile.emplace_back(static_cast<Float>(std::sin(angle)), static_cast<Float>(-std::cos(angle)));
      }
      const auto coarse = rendered(std::make_unique<Lathe>(profile, One<Float>()));
      const auto fine = rendered(std::make_unique<Sphere>());
      auto lit = 0;
      auto dark = 0;
      for (auto index = 0; index < 64 * 64; ++index) {
        // (within its outline: the ball's radius is 28 pixels)
        if (std::hypot(index % 64 - 31.5, index / 64 - 31.5) > 24) {
          continue;
        }
        const auto expected = x(Float4(fine->getData() + index));
        const auto found = x(Float4(coarse->getData() + index));
        if (expected > static_cast<Float>(0.02)) {
          ++lit;
          dark += found < Half<Float>() * expected ? 1 : 0;
        }
      }
      Assert::IsTrue(lit > 900, L"the lit half", LINE_INFO());
      Assert::AreEqual(0, dark, L"none dark", LINE_INFO());
    }

    TEST_METHOD(glossyRaysSeeTheMaterialOfAnEmittersFacesThatDontEmit) {
      // the square light emits upwards, away from the wall below it: the wall's glossy reflection of the emitter's
      // bottom (a grey housing under the ambient light) is that of the same box as a plain object, not black
      const auto render = [](const bool asLight) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
        scene.getSceneObjects().push_back(glossyWall(One<Float>(), One<Float>(), static_cast<Float>(0.3)));
        auto emitter = squareEmitter();
        emitter->setEmittanceShader(std::make_unique<Resources::BoxFacesMaterialShader>(
            LightInfo::faceBit(1, true), zeroW(One<Float4>()), Zero<Float4>()
        ));
        emitter->setDiffusionShader(std::make_unique<Resources::BoxFacesMaterialShader>(
            LightInfo::faceBit(1, true), Zero<Float4>(), zeroW(Float4(static_cast<Float>(0.6)))
        ));
        auto light = squareLight();
        light->emittingFaces = LightInfo::faceBit(1, true);
        if (asLight) {
          emitter->setLightEmitter(light.get());
          scene.getLights().push_back(std::move(light));
        }
        scene.getSceneObjects().push_back(std::move(emitter));
        RaytraceParameters parameters{};
        parameters.glossySamples = 64;
        parameters.areaLightRays = 16;
        return rgbSum(renderWallCenter(scene, parameters, 3));
      };
      const auto plain = render(false);
      Assert::IsTrue(plain > static_cast<Float>(0.01), L"the housing in the reflection", LINE_INFO());
      Assert::AreEqual(
          plain, render(true), static_cast<Float>(1e-4) * plain, L"the same as a light's emitter", LINE_INFO()
      );
    }

    TEST_METHOD(diffuseRaysSkipTheEmissiveObjectsOfAreaLights) {
      // the shadow rays bring the light's light; a diffuse ray that finds its emitter adds nothing
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(wall());
      auto light = squareLight();
      auto emitter = squareEmitter();
      emitter->setLightEmitter(light.get());
      scene.getSceneObjects().push_back(std::move(emitter));
      scene.getLights().push_back(std::move(light));

      const auto withoutDiffuseRays = renderWallCenter(scene, 0);
      const auto withDiffuseRays = renderWallCenter(scene, 64);
      Assert::IsTrue(rgbSum(withoutDiffuseRays) > static_cast<Float>(0.1), L"the light reaches the wall", LINE_INFO());
      Assert::AreEqual(
          rgbSum(withoutDiffuseRays), rgbSum(withDiffuseRays), static_cast<Float>(1e-6), L"counted once", LINE_INFO()
      );
    }

    TEST_METHOD(aGlowingObjectShowsItsLightsSpectrum) {
      // the wall glows as a box light's emitter, its emittance channel red: a green LED's shows the LED's band (a
      // saturated green of the light's luminance), not the channel; an RGB light's shows the channel's red
      const auto band = narrowBand(static_cast<Float>(530), static_cast<Float>(20));
      const auto render = [](LightInfo info) {
        Scene scene{};
        setUpEmpty(scene);
        auto emitter = wall();
        emitter->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(OneX<Float4>()));
        auto light = std::make_unique<LightInfo>(std::move(info));
        light->position = Float4(Zero<Float>(), Zero<Float>(), WallZ, One<Float>());
        light->halfExtents = Float4(Two<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>());
        light->emittingFaces = LightInfo::faceBit(2, true);
        emitter->setLightEmitter(light.get());
        scene.getSceneObjects().push_back(std::move(emitter));
        scene.getLights().push_back(std::move(light));
        return renderWallCenter(scene, 0);
      };

      LightInfo white{};
      white.emittance = One<RGBS>();
      const auto red = render(std::move(white));
      Assert::AreEqual(One<Float>(), x(red), static_cast<Float>(0.05), L"the channel's red", LINE_INFO());
      Assert::IsTrue(std::abs(y(red)) < static_cast<Float>(0.05) && std::abs(z(red)) < static_cast<Float>(0.05),
                     L"nothing but red", LINE_INFO());
      const auto green = xyzOf(render(LightInfo::banded(band, One<Float>())));
      Assert::IsTrue(sameChromaticity(band->xyz(), green, static_cast<Float>(0.01)), L"the band's", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(green), static_cast<Float>(0.02), L"its luminance", LINE_INFO());
    }

    TEST_METHOD(aSensorOfTheLuminanceGivesTheLuminance) {
      // a blue wall beside a red plate under a warm light, by the observer and by a sensor whose one channel is y-bar:
      // the same wavelengths, so the sensor's grey is the luminance of the observer's colour, exactly without diffuse
      // rays, and with them within their noise (how many a hit traces goes by what each sees of its reflectance)
      const auto yBar = [] {
        std::vector<Float> values;
        for (auto index = 0; index <= 80; ++index) {
          values.push_back(x1(spectral::cmfAt(Float8(static_cast<Float>(380 + 5 * index))).yBar));
        }
        return values;
      }();
      const auto luminances = std::make_shared<const spectral::SensorResponse>(
          spectral::WavelengthRange(), spectral::LAMBDA_MIN, static_cast<Float>(5), yBar
      );
      const auto render = [](std::shared_ptr<const spectral::SensorResponse> sensor, const ASizeT diffuseSamples,
                             const ASizeT superSampling) {
        Scene scene{};
        setUpEmpty(scene);
        auto blue = wall();
        blue->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(
            Float4(static_cast<Float>(0.1), static_cast<Float>(0.3), static_cast<Float>(0.8), Zero<Float>())
        ));
        scene.getSceneObjects().push_back(std::move(blue));
        scene.getSceneObjects().push_back(plate(
            Float4(static_cast<Float>(0.8), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
        ));
        auto light = std::make_unique<LightInfo>(LightInfo::blackbody(static_cast<Float>(3000), One<Float>()));
        light->direction = Float4(NegativeOne<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = diffuseSamples;
        parameters.sensor = std::move(sensor);
        return renderWallCenter(scene, parameters, superSampling);
      };
      const auto compare = [&](const ASizeT diffuseSamples, const ASizeT superSampling, const Float tolerance) {
        const auto colour = xyzOf(render(nullptr, diffuseSamples, superSampling));
        const auto grey = render(luminances, diffuseSamples, superSampling);
        Assert::IsTrue(y(colour) > static_cast<Float>(0.01), L"the light reaches the wall", LINE_INFO());
        Assert::AreEqual(y(colour), x(grey), tolerance * y(colour), L"the luminance", LINE_INFO());
        Assert::AreEqual(x(grey), z(grey), static_cast<Float>(1e-6), L"a grey", LINE_INFO());
      };
      compare(0, 0, static_cast<Float>(1e-4));
      compare(0, 2, static_cast<Float>(1e-4));
      compare(256, 3, static_cast<Float>(0.01));
    }

    TEST_METHOD(anInfraredIlluminatorLightsTheSensorsImageAlone) {
      // an illuminator of 850 nm, straight on the wall and by way of the white plate: exactly 0 to the observer, light
      // to what sees the near infrared; and to colour infrared's camera in its third channel alone, red
      const auto band = narrowBand(static_cast<Float>(850), static_cast<Float>(40));
      const auto render = [&band](const spectral::Sensor sensor) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
        auto light = std::make_unique<LightInfo>(LightInfo::banded(band, One<Float>()));
        light->direction = Float4(NegativeOne<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 16;
        parameters.sensor = spectral::builtInSensor(sensor);
        return renderWallCenter(scene, parameters, 3);
      };
      const auto dark = render(spectral::Sensor::Observer);
      Assert::IsTrue(allTrue3(dark == Zero<Float4>()), L"exactly nothing", LINE_INFO());
      for (const auto sensor :
           {spectral::Sensor::Silicon, spectral::Sensor::Infrared, spectral::Sensor::GalliumArsenideIntensifier}) {
        Assert::IsTrue(x(render(sensor)) > static_cast<Float>(0.05), L"lit", LINE_INFO());
      }
      const auto shown = render(spectral::Sensor::ColorInfrared);
      Assert::IsTrue(x(shown) > static_cast<Float>(0.05), L"near infrared", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(shown), static_cast<Float>(1e-3) * x(shown), L"no red", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(shown), static_cast<Float>(1e-3) * x(shown), L"no green", LINE_INFO());
      Assert::IsTrue(
          x(render(spectral::Sensor::Ultraviolet)) < static_cast<Float>(1e-6), L"nor in the ultraviolet", LINE_INFO()
      );
    }

    TEST_METHOD(irradianceRecordsAreAtTheSensorsWavelengths) {
      // the light that the plate throws on the wall, by its diffuse rays and from irradiance records, which keep their
      // rays' light at their own contexts' wavelengths: the same to a sensor with another range
      const auto render = [](const bool irradianceCaching) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(
            Float4(static_cast<Float>(0.9), static_cast<Float>(0.4), static_cast<Float>(0.1), Zero<Float>())
        ));
        auto light = std::make_unique<LightInfo>(LightInfo::blackbody(static_cast<Float>(2700), One<Float>()));
        light->direction = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 256;
        parameters.irradianceCaching = irradianceCaching;
        parameters.sensor = spectral::builtInSensor(spectral::Sensor::ColorInfrared);
        return renderWallCenter(scene, parameters, 3);
      };
      const auto traced = render(false);
      const auto cached = render(true);
      Assert::IsTrue(z(traced) > static_cast<Float>(0.01), L"the plate's light reaches the wall", LINE_INFO());
      Assert::IsTrue(x(traced) > Two<Float>() * z(traced), L"infrared more than green", LINE_INFO());
      for (auto channel = Zero<ASizeT>(); channel < ASizeT{3}; ++channel) {
        Assert::AreEqual(
            traced[channel], cached[channel], static_cast<Float>(0.03) * traced[channel], L"the same", LINE_INFO()
        );
      }
    }

    // A surface's heat: the emissivity, the most of the rest that the specular lobe reflects, and its roughness
    struct HeatSurface {
      Float emissivity;
      Float specular;
      Float roughness;
    };

    static void heat(SceneObject &object, const HeatSurface &surface, const std::optional<Float> kelvin) {
      auto properties = HeatProperties();
      properties.emissivity = surface.emissivity;
      properties.specular = surface.specular;
      object.setHeatProperties(properties);
      object.setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Float4(surface.roughness)));
      auto temperature = ObjectTemperature();
      temperature.kelvin = kelvin;
      object.setTemperature(std::move(temperature));
    }

    // The apparent temperature of the wall's center to the thermal camera
    static Float wallTemperature(Scene &scene, const ASizeT superSampling = 3) {
      RaytraceParameters parameters{};
      parameters.diffuseSamples = 64;
      parameters.glossySamples = 32;
      parameters.sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto seen = renderWallCenter(scene, parameters, superSampling);
      return parameters.sensor->getTemperatures()->temperature(y(seen));
    }

    static constexpr auto AirTemperature = static_cast<Float>(280);

    static void setUpHeat(Scene &scene) {
      setUpEmpty(scene);
      scene.setHeatSurroundings({AirTemperature, std::nullopt});
    }

    TEST_METHOD(aBlackbodyReadsItsTemperature) {
      for (const auto kelvin : floatArray({233.15, 280.0, 310.0, 500.0})) {
        Scene scene{};
        setUpHeat(scene);
        auto plate = wall();
        heat(*plate, {One<Float>(), Zero<Float>(), One<Float>()}, kelvin);
        scene.getSceneObjects().push_back(std::move(plate));
        Assert::AreEqual(kelvin, wallTemperature(scene), static_cast<Float>(0.05), L"its own", LINE_INFO());
      }
    }

    TEST_METHOD(everyPixelReadsABlackbodyAlike) {
      // a preview's pixels take wavelengths of their own by turns, which showed as a pattern of 1.4 degrees in the
      // image of a plate of 50 degrees Celsius
      for (const auto kelvin : floatArray({200.0, 323.15, 400.0})) {
        Scene scene{};
        setUpHeat(scene);
        auto plate = wall();
        heat(*plate, {One<Float>(), Zero<Float>(), One<Float>()}, kelvin);
        scene.getSceneObjects().push_back(std::move(plate));
        RaytraceParameters parameters{};
        parameters.sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
        auto spread = Zero<Float>();
        const auto mean = renderPanelMean(scene, parameters, 10, 0, true, spread);
        const auto &scale = *parameters.sensor->getTemperatures();
        Assert::AreEqual(kelvin, scale.temperature(y(mean)), static_cast<Float>(0.01), L"its own", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), spread, static_cast<Float>(1e-5) * y(mean), L"no pattern", LINE_INFO());
      }
    }

    TEST_METHOD(anEnclosureOfOneTemperatureLooksEven) {
      // six walls at one temperature and in the view a surface at that temperature: whatever it reflects it doesn't
      // emit (Kirchhoff), so it can't be told from the walls. Where the air outside is colder, the hits of diffuse rays
      // take that for what lies beyond them: the twentieth that the walls reflect is the air's then, at most
      constexpr auto Kelvin = static_cast<Float>(330);
      constexpr auto Half = static_cast<Float>(6);
      constexpr auto Thin = static_cast<Float>(0.001);
      const auto none = Zero<Float>();
      const std::array surfaces{
          HeatSurface{static_cast<Float>(0.95), none, One<Float>()},
          HeatSurface{static_cast<Float>(0.3), none, One<Float>()},
          HeatSurface{static_cast<Float>(0.9), static_cast<Float>(0.04), static_cast<Float>(0.5)},
          HeatSurface{static_cast<Float>(0.6), static_cast<Float>(0.2), static_cast<Float>(0.8)},
          HeatSurface{static_cast<Float>(0.05), One<Float>(), none},
          HeatSurface{static_cast<Float>(0.05), One<Float>(), static_cast<Float>(0.6)},
          HeatSurface{static_cast<Float>(0.4), One<Float>(), One<Float>()}
      };
      constexpr auto WallEmissivity = static_cast<Float>(0.95);
      const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto &scale = *sensor->getTemperatures();
      const auto whole = scale.signal(Kelvin);
      for (const auto &surface : surfaces) {
        for (const auto outside : {Kelvin, AirTemperature}) {
          Scene scene{};
          setUpEmpty(scene);
          scene.setHeatSurroundings({outside, std::nullopt});
          auto seen = wall();
          heat(*seen, surface, Kelvin);
          scene.getSceneObjects().push_back(std::move(seen));
          for (auto axis = Zero<ASizeT>(); axis < ASizeT{3}; ++axis) {
            for (const auto side : {-Half, Half}) {
              auto halfExtents = Float3(Half, Half, Half);
              halfExtents[axis] = Thin;
              auto center = Zero<Float3>();
              center[axis] = side;
              auto enclosing = panel(halfExtents, center, Zero<Float4>());
              heat(*enclosing, {WallEmissivity, none, One<Float>()}, Kelvin);
              scene.getSceneObjects().push_back(std::move(enclosing));
            }
          }
          const auto lost = (One<Float>() - surface.emissivity) * (One<Float>() - WallEmissivity)
              * (whole - scale.signal(outside));
          const auto temperature = wallTemperature(scene);
          // (the noise of the rough ones' reflections; none where the air has the walls' temperature)
          const auto tolerance = static_cast<Float>(outside == Kelvin ? 0.01 : 0.25);
          Assert::IsTrue(temperature < Kelvin + tolerance, L"not warmer than the walls", LINE_INFO());
          Assert::IsTrue(temperature > scale.temperature(whole - lost) - tolerance, L"nor colder", LINE_INFO());
        }
      }
    }

    TEST_METHOD(polishedMetalReadsAsWhatItMirrors) {
      // a hot plate of polished metal that faces the air: a twentieth of its own heat and the rest of the air's
      constexpr auto Kelvin = static_cast<Float>(400);
      constexpr auto Emissivity = static_cast<Float>(0.05);
      const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto &scale = *sensor->getTemperatures();
      const auto expected = scale.temperature(
          Emissivity * scale.signal(Kelvin) + (One<Float>() - Emissivity) * scale.signal(AirTemperature)
      );
      Scene scene{};
      setUpHeat(scene);
      auto plate = wall();
      heat(*plate, {Emissivity, One<Float>(), Zero<Float>()}, Kelvin);
      scene.getSceneObjects().push_back(std::move(plate));
      Assert::AreEqual(expected, wallTemperature(scene), static_cast<Float>(0.05), L"mostly the air's", LINE_INFO());
    }

    TEST_METHOD(anObjectWithoutATemperatureHasTheAirs) {
      // and its pattern adds to it
      for (const auto patterned : {false, true}) {
        Scene scene{};
        setUpHeat(scene);
        auto plate = wall();
        heat(*plate, {static_cast<Float>(0.95), Zero<Float>(), One<Float>()}, std::nullopt);
        if (patterned) {
          auto temperature = ObjectTemperature();
          temperature.pattern = std::make_unique<Resources::ConstMaterialShader>(Half<Float4>());
          temperature.span = static_cast<Float>(20);
          heat(*plate, {One<Float>(), Zero<Float>(), One<Float>()}, std::nullopt);
          plate->setTemperature(std::move(temperature));
        }
        scene.getSceneObjects().push_back(std::move(plate));
        const auto expected = AirTemperature + (patterned ? static_cast<Float>(10) : Zero<Float>());
        Assert::AreEqual(expected, wallTemperature(scene), static_cast<Float>(0.05), L"the air's", LINE_INFO());
      }
    }

    TEST_METHOD(lightsDontShowToAThermalCamera) {
      const auto render = [](const bool lit) {
        Scene scene{};
        setUpHeat(scene);
        auto plate = wall();
        heat(*plate, {static_cast<Float>(0.7), static_cast<Float>(0.1), Half<Float>()}, static_cast<Float>(300));
        scene.getSceneObjects().push_back(std::move(plate));
        if (lit) {
          scene.getLights().push_back(squareLight());
          scene.setBackgroundShader(std::make_unique<RGBBackgroundShader>(One<RGBS>()));
          scene.setAmbientLight(One<RGBS>());
        }
        return wallTemperature(scene);
      };
      Assert::AreEqual(render(false), render(true), L"the same", LINE_INFO());
    }

    // A sun of a flat spectrum that lights a white surface to white, facing the wall
    static std::unique_ptr<LightInfo> flatSun() {
      const auto flat = floatArray({1.0, 1.0});
      auto light = std::make_unique<LightInfo>(LightInfo::banded(
          std::make_shared<const spectral::CumulativeSpectrum>(
              spectral::CumulativeSpectrum::ofTable(static_cast<Float>(300), static_cast<Float>(800), flat)
          ), Pi<Float>()
      ));
      light->direction = OneZ<Float4>();
      return light;
    }

    // What a black wall in still air of AirTemperature has to balance
    static SurfaceBalance wallBalance() {
      auto balance = SurfaceBalance{AirTemperature, AirTemperature, Zero<Float>(), Zero<Float>(), One<Float>()};
      balance.setBuoyancy(Zero<Float>(), One<Float>());
      return balance;
    }

    // A black surface that settles, of the substance
    static void conduct(SceneObject &object, const HeatConduction &conduction) {
      object.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      auto properties = HeatProperties();
      properties.emissivity = One<Float>();
      properties.conduction = conduction;
      object.setHeatProperties(properties);
      object.setTemperature(ObjectTemperature());
    }

    static HeatConduction stone() {
      return {static_cast<Float>(2.8), static_cast<Float>(2.6e6)};
    }

    // A block 4 deep whose front is the wall's
    static std::unique_ptr<SceneObject> block() {
      return panel(Two<Float3>(), Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3)), Zero<Float4>());
    }

    TEST_METHOD(aSheetIsAsWarmOnBothSides) {
      // the wall, 2 mm of steel, in the sun from the front and from behind: half of what it absorbs leaves on each
      // side. Without a substance the front knows nothing of the back's light
      constexpr auto Lux = static_cast<Float>(50000);
      const auto render = [&](const bool behind, const bool conducts) {
        Scene scene{};
        setUpHeat(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.illuminance = Lux;
        scene.setHeatSurroundings(surroundings);
        auto sun = flatSun();
        if (behind) {
          sun->direction = -OneZ<Float4>();
        }
        scene.getLights().push_back(std::move(sun));
        auto sheet = wall();
        conduct(*sheet, conducts ? HeatConduction{static_cast<Float>(50), static_cast<Float>(3.5e6)}
                                 : HeatConduction());
        scene.getSceneObjects().push_back(std::move(sheet));
        return wallTemperature(scene);
      };
      const auto absorbed = Lux * wattsPerLux();
      const auto shared = wallBalance().temperature(Half<Float>() * absorbed);
      // (which side a sample takes is drawn, a hundredth of the kelvins it got warmer by)
      const auto tolerance = static_cast<Float>(0.01) * (shared - AirTemperature) + static_cast<Float>(0.1);
      Assert::AreEqual(shared, render(false, true), tolerance, L"the lit side", LINE_INFO());
      Assert::AreEqual(shared, render(true, true), tolerance, L"the dark side", LINE_INFO());
      Assert::AreEqual(AirTemperature, render(true, false), static_cast<Float>(0.05), L"without", LINE_INFO());
    }

    TEST_METHOD(aThinWallMayStandForAThickOne) {
      // the wall as a fifth of a metre of foam: what warms its front hardly gets to its back, however thin its form is
      constexpr auto Lux = static_cast<Float>(50000);
      auto foam = HeatConduction{static_cast<Float>(0.035), static_cast<Float>(29000)};
      foam.thickness = static_cast<Float>(0.2);
      const auto render = [&](const bool behind) {
        Scene scene{};
        setUpHeat(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.illuminance = Lux;
        scene.setHeatSurroundings(surroundings);
        auto sun = flatSun();
        if (behind) {
          sun->direction = -OneZ<Float4>();
        }
        scene.getLights().push_back(std::move(sun));
        auto sheet = wall();
        conduct(*sheet, foam);
        scene.getSceneObjects().push_back(std::move(sheet));
        return wallTemperature(scene);
      };
      const auto balance = wallBalance();
      const auto absorbed = Lux * wattsPerLux();
      const auto through = foam.farShare(balance.losses(AirTemperature));
      const auto lit = balance.temperature((One<Float>() - through) * absorbed);
      const auto tolerance = static_cast<Float>(0.02) * (lit - AirTemperature);
      Assert::AreEqual(lit, render(false), tolerance, L"the lit side", LINE_INFO());
      Assert::AreEqual(balance.temperature(through * absorbed), render(true), tolerance, L"the back", LINE_INFO());
    }

    TEST_METHOD(heatSpreadsIntoTheShadowsOfStone) {
      // a block of stone whose shadow begins a hand's breadth beside the view, which lies in it: the share of the lit
      // side's heat that gets there is the mean over the delays of how much of the spread reaches the light. In a
      // scene of ten units per metre less than a finger's breadth
      constexpr auto Lux = static_cast<Float>(50000);
      constexpr auto Edge = static_cast<Float>(0.1);
      const auto slant = std::sqrt(Half<Float>());
      const auto balance = wallBalance();
      const auto render = [&](const HeatConduction &conduction, const Float unitsPerMeter) {
        Scene scene{};
        setUpHeat(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.illuminance = Lux;
        surroundings.unitsPerMeter = unitsPerMeter;
        scene.setHeatSurroundings(surroundings);
        auto sun = flatSun();
        sun->direction = Float4(slant, Zero<Float>(), slant, Zero<Float>());
        scene.getLights().push_back(std::move(sun));
        auto seen = block();
        conduct(*seen, conduction);
        scene.getSceneObjects().push_back(std::move(seen));
        // its left edge lies above x = -Edge as the sun sees it
        constexpr auto Above = static_cast<Float>(1.5);
        auto screen = panel(Float3(Two<Float>(), static_cast<Float>(8), static_cast<Float>(0.001)),
                            Float3(Above - Edge + Two<Float>(), Zero<Float>(), Half<Float>()), Zero<Float4>());
        // (as warm as the air, a mirror to it)
        heat(*screen, {Zero<Float>(), Zero<Float>(), One<Float>()}, AirTemperature);
        scene.getSceneObjects().push_back(std::move(screen));
        return wallTemperature(scene, 9);
      };
      const auto expected = [&](const Float unitsPerMeter) {
        // (the block's depth is 4 units, half of it for each side; what the far side gives away is dark)
        auto conduction = stone();
        const auto losses = balance.losses(AirTemperature);
        conduction.thickness = static_cast<Float>(4) / unitsPerMeter;
        const auto here = One<Float>() - conduction.farShare(losses);
        conduction.thickness = Two<Float>() / unitsPerMeter;
        constexpr ASizeT Steps = 4096;
        auto share = 0.0;
        for (auto step = Zero<ASizeT>(); step < Steps; ++step) {
          const auto position = (static_cast<Float>(step) + Half<Float>()) / static_cast<Float>(Steps);
          const auto delays = conduction.delays(Float8(position), losses);
          const auto spread = static_cast<double>(conduction.spreads(delays)[0] * unitsPerMeter);
          share += 0.5 * std::erfc(static_cast<double>(Edge) / spread / std::sqrt(2.0)) / static_cast<double>(Steps);
        }
        return balance.temperature(static_cast<Float>(share) * here * slant * Lux * wattsPerLux());
      };
      Assert::AreEqual(
          AirTemperature, render(HeatConduction(), One<Float>()), static_cast<Float>(0.05), L"a hard shadow",
          LINE_INFO()
      );
      for (const auto units : floatArray({1.0, 10.0})) {
        const auto warmer = expected(units) - AirTemperature;
        Assert::IsTrue(warmer > static_cast<Float>(5), L"some gets there", LINE_INFO());
        Assert::AreEqual(
            warmer, render(stone(), units) - AirTemperature, static_cast<Float>(0.1) * warmer, L"as it spreads",
            LINE_INFO()
        );
      }
    }

    TEST_METHOD(aStonesPebblesAreOneTemperature) {
      // bumps of six centimetres in slanting sunlight: paint has a warm and a cold side of each, but in stone the heat
      // walks from one to the other within the hour; boulders of ten metres have two sides in stone as well
      constexpr auto Lux = static_cast<Float>(50000);
      const auto slant = std::sqrt(Half<Float>());
      const auto apart = [&](const HeatConduction &conduction, const Float size) {
        auto least = std::numeric_limits<Float>::max();
        auto most = Zero<Float>();
        for (const auto seed : {1, 2, 3, 4, 5, 6}) {
          Scene scene{};
          setUpHeat(scene);
          auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
          surroundings.illuminance = Lux;
          scene.setHeatSurroundings(surroundings);
          auto sun = flatSun();
          sun->direction = Float4(slant, Zero<Float>(), slant, Zero<Float>());
          scene.getLights().push_back(std::move(sun));
          auto seen = block();
          const auto channel = [](const Float value) {
            return std::make_unique<Resources::ConstMaterialShader>(Float4(value));
          };
          ObjectShader::Material material;
          material.diffusion = channel(Zero<Float>());
          material.reflectance = channel(Zero<Float>());
          material.specular = channel(Zero<Float>());
          material.roughness = channel(One<Float>());
          material.transmittance = channel(Zero<Float>());
          material.refractionEta = channel(One<Float>());
          material.emittance = channel(Zero<Float>());
          const auto noise = OctaveNoise(static_cast<UInt_32>(seed), One<ASizeT>(), Half<Float>(), NoiseShape::Smooth);
          material.normal = std::make_unique<BumpShader>(
              std::make_unique<SolidNoiseShader>(Float3(size), noise), size
          );
          seen->setMaterial(std::move(material));
          conduct(*seen, conduction);
          scene.getSceneObjects().push_back(std::move(seen));
          const auto kelvin = wallTemperature(scene, 5);
          least = min(least, kelvin);
          most = max(most, kelvin);
        }
        return most - least;
      };
      const auto pebble = static_cast<Float>(0.06);
      const auto boulder = static_cast<Float>(10);
      const auto painted = apart(HeatConduction(), pebble);
      const auto pebbles = apart(stone(), pebble);
      const auto boulders = apart(stone(), boulder);
      Assert::IsTrue(painted > static_cast<Float>(6), L"painted pebbles", LINE_INFO());
      Assert::IsTrue(pebbles < static_cast<Float>(2), L"pebbles", LINE_INFO());
      Assert::IsTrue(boulders > static_cast<Float>(6), L"boulders", LINE_INFO());
    }

    // A wall in the light of a sky's course: the sun's elevations now and in the 23 hours before, facing the wall
    // (suns: as many of them, a share of the light each)
    static Float underTheSky(
        const double now, const double before, const HeatConduction &conduction, const ASizeT suns = One<ASizeT>()
    ) {
      const auto place = [&](const double degrees) {
        auto sun = sky::SkyLight{static_cast<Float>(degrees) * Pi<Float>() / static_cast<Float>(180), Pi<Float>()};
        sun.uncovered = One<Float>() / static_cast<Float>(suns);
        return std::vector(suns, sun);
      };
      std::vector times(24, place(before));
      times[0] = place(now);
      Scene scene{};
      setUpHeat(scene);
      auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
      surroundings.illuminance = static_cast<Float>(SkyShader::WhiteIlluminance);
      // (40 m deep: its far side is none of its front's)
      surroundings.unitsPerMeter = static_cast<Float>(0.1);
      surroundings.skyCourse = std::make_shared<const SkyCourse>(
          std::move(times), static_cast<Float>(3), SkyShader::groundAlbedo(zeroW(Float4(static_cast<Float>(0.2)))),
          One<Float>()
      );
      scene.setHeatSurroundings(surroundings);
      auto seen = block();
      conduct(*seen, conduction);
      scene.getSceneObjects().push_back(std::move(seen));
      return wallTemperature(scene);
    }

    TEST_METHOD(stoneKeepsTheDaysSun) {
      // after sunset paint is as cold as the air, stone nearly as warm as in the sun, and just after sunrise as cold as
      // by night
      const auto day = underTheSky(40, 40, HeatConduction());
      Assert::IsTrue(day > AirTemperature + static_cast<Float>(30), L"in the sun", LINE_INFO());
      Assert::AreEqual(
          day, underTheSky(40, 40, stone()), static_cast<Float>(1), L"an even day: as warm", LINE_INFO()
      );
      Assert::AreEqual(
          AirTemperature, underTheSky(-30, 40, HeatConduction()), static_cast<Float>(0.1), L"at once", LINE_INFO()
      );
      const auto evening = underTheSky(-30, 40, stone());
      const auto morning = underTheSky(40, -30, stone());
      const auto warming = day - AirTemperature;
      Assert::IsTrue(evening > AirTemperature + static_cast<Float>(0.7) * warming, L"keeps it", LINE_INFO());
      Assert::IsTrue(morning < AirTemperature + static_cast<Float>(0.3) * warming, L"follows late", LINE_INFO());
    }

    TEST_METHOD(severalSunsWarmTogether) {
      Assert::AreEqual(
          underTheSky(-30, 40, stone()), underTheSky(-30, 40, stone(), 3), static_cast<Float>(0.1),
          L"three with a third of the light each", LINE_INFO()
      );
    }

    TEST_METHOD(theSkysLightOfNowIsCountedOnce) {
      // the same sky and sun as the scene's lights and as a course that stands still: as warm
      const auto elevation = Pi<Float>() / static_cast<Float>(4);
      const auto ground = SkyShader::groundAlbedo(zeroW(Float4(static_cast<Float>(0.2))));
      const auto render = [&](const bool course) {
        Scene scene{};
        setUpHeat(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.illuminance = static_cast<Float>(SkyShader::WhiteIlluminance);
        if (course) {
          surroundings.skyCourse = std::make_shared<const SkyCourse>(
              std::vector(1, std::vector(1, sky::SkyLight{elevation, Pi<Float>()})), static_cast<Float>(3), ground,
              One<Float>()
          );
        }
        scene.setHeatSurroundings(surroundings);
        auto shader = std::make_unique<SkyShader>(elevation, Pi<Float>(), static_cast<Float>(3), ground, One<Float>());
        scene.getLights().push_back(std::make_unique<LightInfo>(shader->sun()));
        scene.setBackgroundShader(std::move(shader));
        auto seen = block();
        conduct(*seen, HeatConduction());
        scene.getSceneObjects().push_back(std::move(seen));
        return wallTemperature(scene);
      };
      const auto direct = render(false);
      Assert::IsTrue(direct > AirTemperature + static_cast<Float>(30), L"in the sun", LINE_INFO());
      Assert::AreEqual(direct, render(true), static_cast<Float>(1.5), L"the same light", LINE_INFO());
    }

    TEST_METHOD(stoneFollowsTheAirLate) {
      // the air's daily wave of 10 kelvins to either side: at its warmest hour stone is colder, in the night warmer
      const auto render = [](const double hour, const HeatConduction &conduction) {
        Scene scene{};
        setUpEmpty(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.dailySwing = static_cast<Float>(10);
        surroundings.hour = static_cast<Float>(hour);
        scene.setHeatSurroundings(surroundings);
        auto seen = block();
        conduct(*seen, conduction);
        scene.getSceneObjects().push_back(std::move(seen));
        return wallTemperature(scene) - AirTemperature;
      };
      const auto afternoon = render(15, stone());
      const auto night = render(3, stone());
      Assert::IsTrue(afternoon < static_cast<Float>(-5) && afternoon > static_cast<Float>(-10), L"colder", LINE_INFO());
      Assert::AreEqual(-afternoon, night, static_cast<Float>(0.5), L"warmer", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), render(15, HeatConduction()), static_cast<Float>(0.05), L"at once", LINE_INFO());
    }

    TEST_METHOD(theAirTakesHeatOnTheWay) {
      // a hot wall 420 m away
      constexpr auto Kelvin = static_cast<Float>(400);
      const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto &scale = *sensor->getTemperatures();
      Scene scene{};
      setUpEmpty(scene);
      auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
      surroundings.waterVapour = static_cast<Float>(10);
      surroundings.unitsPerMeter = static_cast<Float>(0.01);
      scene.setHeatSurroundings(surroundings);
      auto hot = wall();
      heat(*hot, {One<Float>(), Zero<Float>(), One<Float>()}, Kelvin);
      scene.getSceneObjects().push_back(std::move(hot));
      alignas(YMM_ALIGNMENT) const auto lambdas = floatArray({8e3, 9e3, 1e4, 1.1e4, 1.2e4, 1.3e4, 1.35e4, 1.4e4});
      const auto passed = HeatContext(Float8{lambdas.data()}, surroundings).passedByAir(static_cast<Float>(4.2));
      Assert::IsTrue(passed < static_cast<Float>(0.9) && passed > static_cast<Float>(0.6), L"a part", LINE_INFO());
      const auto air = scale.signal(AirTemperature);
      const auto expected = scale.temperature(air + passed * (scale.signal(Kelvin) - air));
      Assert::AreEqual(expected, wallTemperature(scene), static_cast<Float>(0.2), L"looks colder", LINE_INFO());
    }

    TEST_METHOD(lightWarmsWhatAbsorbsIt) {
      // a black, a grey and a white wall in the light of 50000 lux: what each absorbs it loses to the air and by its
      // own radiation. Held at a temperature it keeps that
      constexpr auto Lux = static_cast<Float>(50000);
      for (const auto held : {false, true}) {
        for (const auto diffusion : floatArray({0.0, 0.6, 1.0})) {
          Scene scene{};
          setUpHeat(scene);
          auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
          surroundings.illuminance = Lux;
          scene.setHeatSurroundings(surroundings);
          scene.getLights().push_back(flatSun());
          auto lit = wall();
          lit->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(diffusion))));
          heat(*lit, {One<Float>(), Zero<Float>(), One<Float>()},
               held ? std::optional(static_cast<Float>(300)) : std::nullopt);
          scene.getSceneObjects().push_back(std::move(lit));
          const auto absorbed = (One<Float>() - diffusion) * Lux * wattsPerLux();
          const auto balance = wallBalance();
          const auto expected = held ? static_cast<Float>(300) : balance.temperature(absorbed);
          Assert::AreEqual(expected, wallTemperature(scene), static_cast<Float>(0.2), L"by its watts", LINE_INFO());
        }
      }
    }

    TEST_METHOD(aLampsPowerWarmsIt) {
      // (its power is per lux under which a white surface shows as white)
      constexpr auto Power = static_cast<Float>(400);
      constexpr auto Lux = static_cast<Float>(500);
      Scene scene{};
      setUpHeat(scene);
      auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
      surroundings.illuminance = Lux;
      scene.setHeatSurroundings(surroundings);
      auto lamp = wall();
      heat(*lamp, {One<Float>(), Zero<Float>(), One<Float>()}, std::nullopt);
      auto temperature = ObjectTemperature();
      temperature.power = Power / Lux;
      lamp->setTemperature(std::move(temperature));
      scene.getSceneObjects().push_back(std::move(lamp));
      const auto balance = wallBalance();
      Assert::AreEqual(
          balance.temperature(Power), wallTemperature(scene), static_cast<Float>(0.05), L"its watts", LINE_INFO()
      );
    }

    TEST_METHOD(warmSurroundingsWarmWhatIsNotHeld) {
      // a surface without a temperature among walls of 330 K, in air of 280 K. Without convection nothing but the
      // walls' heat radiation tells its temperature: it gets as warm as they are, whatever its emissivity, and can't be
      // told from them. The air takes a part of that
      constexpr auto Kelvin = static_cast<Float>(330);
      constexpr auto Half = static_cast<Float>(6);
      constexpr auto Thin = static_cast<Float>(0.001);
      const auto none = Zero<Float>();
      const std::array surfaces{
          HeatSurface{One<Float>(), none, One<Float>()},
          HeatSurface{static_cast<Float>(0.5), none, One<Float>()},
          HeatSurface{static_cast<Float>(0.9), static_cast<Float>(0.04), static_cast<Float>(0.5)}
      };
      const auto render = [&](const HeatSurface &surface, const Float buoyancy) {
        Scene scene{};
        setUpEmpty(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.buoyancy = buoyancy;
        scene.setHeatSurroundings(surroundings);
        auto seen = wall();
        heat(*seen, surface, std::nullopt);
        scene.getSceneObjects().push_back(std::move(seen));
        for (auto axis = Zero<ASizeT>(); axis < ASizeT{3}; ++axis) {
          for (const auto side : {-Half, Half}) {
            auto halfExtents = Float3(Half, Half, Half);
            halfExtents[axis] = Thin;
            auto center = Zero<Float3>();
            center[axis] = side;
            auto enclosing = panel(halfExtents, center, Zero<Float4>());
            heat(*enclosing, {One<Float>(), none, One<Float>()}, Kelvin);
            scene.getSceneObjects().push_back(std::move(enclosing));
          }
        }
        return wallTemperature(scene);
      };
      for (const auto &surface : surfaces) {
        Assert::AreEqual(
            Kelvin, render(surface, none), static_cast<Float>(0.6), L"as warm as the walls", LINE_INFO()
        );
      }
      const auto cooled = render(surfaces[0], One<Float>());
      Assert::IsTrue(
          cooled > AirTemperature + static_cast<Float>(25) && cooled < Kelvin - static_cast<Float>(10),
          L"between the walls and the air", LINE_INFO()
      );
    }

    // The enclosure of warmSurroundingsWarmWhatIsNotHeld with one wall of 330 K, the one behind the camera, and five
    // that nothing holds, without air: all of them get as warm as the one, as nothing else takes their heat. The wall
    // seen gets half of it by way of the others, over many bounces (with one, it reads 321 K, and 297 K where they emit 0.3), whatever they emit: what
    // they don't take up they reflect
    TEST_METHOD(heatGetsAroundByWayOfWhatIsNotHeld) {
      constexpr auto Kelvin = static_cast<Float>(330);
      constexpr auto Half = static_cast<Float>(6);
      constexpr auto Thin = static_cast<Float>(0.001);
      const auto none = Zero<Float>();
      const auto black = HeatSurface{One<Float>(), none, One<Float>()};
      for (const auto &surface : {black, HeatSurface{static_cast<Float>(0.3), none, One<Float>()}}) {
        Scene scene{};
        setUpEmpty(scene);
        auto surroundings = HeatSurroundings{AirTemperature, std::nullopt};
        surroundings.buoyancy = none;
        scene.setHeatSurroundings(surroundings);
        auto seen = wall();
        heat(*seen, surface, std::nullopt);
        scene.getSceneObjects().push_back(std::move(seen));
        for (auto axis = Zero<ASizeT>(); axis < ASizeT{3}; ++axis) {
          for (const auto side : {-Half, Half}) {
            auto halfExtents = Float3(Half, Half, Half);
            halfExtents[axis] = Thin;
            auto center = Zero<Float3>();
            center[axis] = side;
            auto enclosing = panel(halfExtents, center, Zero<Float4>());
            const auto held = axis == ASizeT{2} && side > none;
            heat(*enclosing, held ? black : surface, held ? std::optional(Kelvin) : std::nullopt);
            scene.getSceneObjects().push_back(std::move(enclosing));
          }
        }
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 64;
        parameters.glossySamples = 32;
        // (the test's threads have a small stack; of the paths one in a hundred is still on its way then: 0.2 K)
        parameters.maxTraceDepth = 24;
        parameters.heatBounces = 24;
        parameters.sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
        const auto temperature =
            parameters.sensor->getTemperatures()->temperature(y(renderWallCenter(scene, parameters, 5)));
        Assert::AreEqual(Kelvin, temperature, static_cast<Float>(2.5), L"as warm as the one wall", LINE_INFO());
      }
    }

    // A wall above a candle, in still air: where the plume passes it is warmer, by what the air gives it. A shelf
    // between the two takes the warm air in its place
    TEST_METHOD(warmAirWarmsWhatStandsInIt) {
      const auto render = [](const bool plume, const bool shelf) {
        Scene scene{};
        setUpHeat(scene);
        auto surroundings = scene.getHeatSurroundings();
        if (plume) {
          HeatPlume candle;
          candle.top = Float4(Zero<Float>(), NegativeOne<Float>(), static_cast<Float>(-0.9), One<Float>());
          candle.source = candle.top;
          candle.power = static_cast<Float>(40);
          surroundings.plumes = std::make_shared<const HeatPlumes>(
              std::span<const HeatPlume>(&candle, 1), surroundings.air, One<Float>()
          );
        }
        scene.setHeatSurroundings(surroundings);
        auto seen = wall();
        heat(*seen, {One<Float>(), Zero<Float>(), One<Float>()}, std::nullopt);
        scene.getSceneObjects().push_back(std::move(seen));
        if (shelf) {
          auto board = panel(
              Float3(Half<Float>(), static_cast<Float>(0.01), static_cast<Float>(0.2)),
              Float3(Zero<Float>(), -Half<Float>(), static_cast<Float>(-0.8)), Zero<Float4>()
          );
          heat(*board, {One<Float>(), Zero<Float>(), One<Float>()}, AirTemperature);
          scene.getSceneObjects().push_back(std::move(board));
        }
        return wallTemperature(scene);
      };
      Assert::AreEqual(AirTemperature, render(false, false), static_cast<Float>(0.05), L"the air's", LINE_INFO());
      const auto warmed = render(true, false);
      // (a metre above 40 W: 3 K on the axis, 2 K a tenth of a metre beside it, of which the wall's radiation gives
      // most back)
      Assert::IsTrue(
          warmed > AirTemperature + static_cast<Float>(0.2) && warmed < AirTemperature + static_cast<Float>(2),
          (L"warmed by the air: " + std::to_wstring(warmed - AirTemperature)).c_str(), LINE_INFO()
      );
      Assert::AreEqual(AirTemperature, render(true, true), static_cast<Float>(0.05), L"behind a shelf", LINE_INFO());
    }

    TEST_METHOD(fogTakesTheHeatsShareOfItsDepth) {
      // a hot wall behind fog of the air's temperature, whose droplets take half as much of heat as of light, or none
      constexpr auto Kelvin = static_cast<Float>(400);
      constexpr auto Distance = static_cast<Float>(3);
      const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto &scale = *sensor->getTemperatures();
      for (const auto share : floatArray({0.0, 0.5, 1.0})) {
        Scene scene{};
        setUpHeat(scene);
        auto hot = wall();
        heat(*hot, {One<Float>(), Zero<Float>(), One<Float>()}, Kelvin);
        scene.getSceneObjects().push_back(std::move(hot));
        FogVolume fog{};
        fog.distance = Distance;
        fog.heatShare = share;
        scene.setFog({&fog, One<ASizeT>()});
        // (the rays start at the camera's near plane)
        const auto passed = std::exp(-(static_cast<Float>(3.19) - WallZ) * share / Distance);
        const auto air = scale.signal(AirTemperature);
        const auto expected = scale.temperature(air + (scale.signal(Kelvin) - air) * passed);
        Assert::AreEqual(expected, wallTemperature(scene), static_cast<Float>(0.1), L"what it lets through",
                         LINE_INFO());
      }
    }

    TEST_METHOD(theSunsDiscIsHot) {
      // seen straight, and by smooth metal that mirrors it, but not by the reflections of matt surfaces: their light
      // warms them
      const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
      const auto &scale = *sensor->getTemperatures();
      const auto sunlit = [&](const bool towardsSun, const std::optional<Float> roughness) {
        Scene scene{};
        setUpHeat(scene);
        auto sun = flatSun();
        sun->direction = towardsSun ? -OneZ<Float4>() : OneZ<Float4>();
        sun->setAngularRadius(static_cast<Float>(0.2));
        sun->showsDisc = true;
        scene.getLights().push_back(std::move(sun));
        if (roughness) {
          auto metal = wall();
          heat(*metal, {Zero<Float>(), One<Float>(), *roughness}, AirTemperature);
          scene.getSceneObjects().push_back(std::move(metal));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 32;
        parameters.sensor = sensor;
        return y(renderWallCenter(scene, parameters, 3));
      };
      const auto disc = sunlit(true, std::nullopt);
      Assert::IsTrue(disc > static_cast<Float>(20) * scale.signal(static_cast<Float>(300)), L"the sun", LINE_INFO());
      Assert::AreEqual(disc, sunlit(false, Zero<Float>()), static_cast<Float>(0.01) * disc, L"mirrored", LINE_INFO());
      Assert::AreEqual(
          AirTemperature, scale.temperature(sunlit(false, One<Float>())), static_cast<Float>(0.1), L"not on a matt one",
          LINE_INFO()
      );
    }

    TEST_METHOD(heatPassesPolyethyleneAndNotGlass) {
      // a pane before a hot wall: film lets its heat through, glass shows its own temperature
      constexpr auto Kelvin = static_cast<Float>(350);
      const auto render = [Kelvin](const std::optional<Float> index) {
        Scene scene{};
        setUpHeat(scene);
        auto hot = wall();
        heat(*hot, {One<Float>(), Zero<Float>(), One<Float>()}, Kelvin);
        scene.getSceneObjects().push_back(std::move(hot));
        auto pane = clearPane();
        auto properties = HeatProperties();
        properties.emissivity = One<Float>();
        properties.refractionIndex = index;
        pane->setHeatProperties(properties);
        scene.getSceneObjects().push_back(std::move(pane));
        return wallTemperature(scene);
      };
      Assert::AreEqual(Kelvin, render(One<Float>()), static_cast<Float>(0.05), L"film", LINE_INFO());
      Assert::AreEqual(AirTemperature, render(std::nullopt), static_cast<Float>(0.05), L"glass", LINE_INFO());
      const auto germanium = render(static_cast<Float>(4));
      Assert::IsTrue(
          germanium > AirTemperature + static_cast<Float>(10) && germanium < Kelvin - static_cast<Float>(10),
          L"germanium reflects a part", LINE_INFO()
      );
    }

    TEST_METHOD(aPhotometricOpeningGlowsByItsProfile) {
      // the wall glows as the opening of a photometric light whose profile falls evenly from 1 along its axis to 0.5
      // at 90 degrees: seen along the axis its radiance, seen 45 degrees off it 0.75 of that over the cosine (the
      // pixel's rays lie up to half a degree beside -z, where that is up to 0.5 % more or less)
      const auto profile = std::make_shared<const PhotometricProfile>(
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 45 90\n0\n10 7.5 5\n")
      );
      const auto render = [&profile](const Float4 &axis) {
        Scene scene{};
        setUpEmpty(scene);
        auto emitter = wall();
        emitter->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(Half<Float4>())));
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Zero<Float>(), WallZ, One<Float>());
        light->emittance = Half<RGBS>();
        PhotometricLightGeometry photometric{};
        photometric.profile = profile;
        photometric.axis = axis;
        photometric.tangentU = normalize3(cross3(OneY<Float4>(), axis));
        photometric.tangentV = cross3(axis, photometric.tangentU);
        light->photometric = photometric;
        ShapeLightGeometry shape{};
        shape.kind = ShapeLightKind::Rectangle;
        shape.axis = axis;
        shape.tangentU = photometric.tangentU;
        shape.tangentV = photometric.tangentV;
        shape.radius = Two<Float>();
        shape.halfLength = Two<Float>();
        light->shape = shape;
        emitter->setLightEmitter(light.get());
        scene.getSceneObjects().push_back(std::move(emitter));
        scene.getLights().push_back(std::move(light));
        return rgbSum(renderWallCenter(scene, 0));
      };
      const auto along = render(OneZ<Float4>());
      Assert::AreEqual(static_cast<Float>(1.5), along, static_cast<Float>(0.02), L"its radiance", LINE_INFO());
      const auto off = render(normalize3(Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>())));
      Assert::AreEqual(
          static_cast<Float>(0.75) * std::sqrt(Two<Float>()) * along, off, static_cast<Float>(6e-3) * along,
          L"45 degrees off its axis", LINE_INFO()
      );
    }

    TEST_METHOD(whiteSurfaceUnderAUniformSkyShowsTheSkysRadiance) {
      // the diffuse rays replace the ambient light with what they find, here the background in every direction
      Scene scene{};
      setUpEmpty(scene, Half<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());

      const auto ambient = renderWallCenter(scene, 0);
      const auto sky = renderWallCenter(scene, 16);
      Assert::IsTrue(rgbSum(ambient) > static_cast<Float>(0.1), L"the ambient light without diffuse rays", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(2.5), rgbSum(sky) / rgbSum(ambient), static_cast<Float>(1e-3),
          L"the sky instead of the ambient light", LINE_INFO()
      );
    }

    // A pane as clear as nothing (no reflection, no absorption, the indices of a vacuum) in front of the wall, wide
    // enough for every direction the wall sees but the grazing ones
    static std::unique_ptr<SceneObject> clearPane() {
      auto pane = panel(
          Float3(static_cast<Float>(50), static_cast<Float>(50), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), -Half<Float>()), Zero<Float4>()
      );
      pane->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
      );
      return pane;
    }

    // A smooth dielectric of the refraction index that absorbs over the length, nothing else
    static std::unique_ptr<SceneObject> glass(
        std::unique_ptr<Form> form, const Float3 &halfExtents, const Float3 &center, const Float index,
        const Float absorptionLength = static_cast<Float>(1e6)
    ) {
      auto object = std::make_unique<SceneObject>("glass");
      object->setForm(std::move(form));
      object->scale(halfExtents);
      object->translate(center);
      const auto none = Zero<Float4>();
      object->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      object->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(absorptionLength)))
      );
      object->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
          RefractionIndices::refractionEta(RefractionIndices::Vacuum, index)
      ));
      return object;
    }

    // A panel of the wall's middle glowing white (1 wide: a ray that is sent far off its way misses it), seen
    // through what the scene gets: the centre pixel's green (Whitted: one ray)
    static Float throughToGlowingWall(const std::function<void(Scene &)> &add) {
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(panel(
          Float3(Half<Float>(), Half<Float>(), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), Zero<Float4>(), zeroW(One<Float4>())
      ));
      add(scene);
      RaytraceParameters parameters{};
      parameters.glossySamples = 0;
      parameters.areaLightRays = 0;
      parameters.maxTraceDepth = 8;
      return y(renderWallCenter(scene, parameters, 0));
    }

    TEST_METHOD(glassAroundGlassAbsorbsBehindTheInnerOneToo) {
      // A block of tinted air (an index of 1: no reflection, no bend) from z = -0.5 to 0.5 with an absorption length
      // of 0.5, and a clear ball of radius 0.2 in its middle: the ray is 0.6 deep in the block, and exp(-1.2) of the
      // light is left. (A ray that took the ball's back face for the way out into air lost what 0.7 take, 0.247,
      // and never was in the ball: with a ball as dark as the block around a clear one it is the other way round)
      const auto open = throughToGlowingWall([](Scene &) {});
      const auto half = Float3(Half<Float>());
      const auto ball = Float3(static_cast<Float>(0.2));
      const auto tinted = throughToGlowingWall([&](Scene &scene) {
        scene.getSceneObjects().push_back(glass(std::make_unique<Box>(), half, Zero<Float3>(), One<Float>(), Half<Float>()));
        scene.getSceneObjects().push_back(glass(std::make_unique<Sphere>(), ball, Zero<Float3>(), One<Float>()));
      });
      Assert::AreEqual(std::exp(-1.2), static_cast<double>(tinted / open), 0.01, L"the block around a ball", LINE_INFO());
      const auto core = throughToGlowingWall([&](Scene &scene) {
        scene.getSceneObjects().push_back(glass(std::make_unique<Box>(), half, Zero<Float3>(), One<Float>()));
        scene.getSceneObjects().push_back(
            glass(std::make_unique<Sphere>(), ball, Zero<Float3>(), One<Float>(), Half<Float>())
        );
      });
      Assert::AreEqual(std::exp(-0.8), static_cast<double>(core / open), 0.01, L"a dark ball in the block", LINE_INFO());
    }

    TEST_METHOD(glassWithinGlassRefractsByTheTwoIndices) {
      // A block of glass with a ball in it, which the ray meets 60 degrees off its normal (its centre 0.433 beside
      // the ray, its radius 0.5). A ball of the block's index is no surface: the light passes both straight, but for
      // what the block's two faces reflect, 4 % each. A bubble of air reflects all of it there (beyond 41.8 degrees
      // glass keeps its light in), out through the block's side and past the panel
      const auto open = throughToGlowingWall([](Scene &) {});
      const auto inBlock = [](const Float index, const Float beside) {
        return throughToGlowingWall([index, beside](Scene &scene) {
          scene.getSceneObjects().push_back(glass(
              std::make_unique<Box>(), Float3(One<Float>(), One<Float>(), static_cast<Float>(0.75)), Zero<Float3>(),
              RefractionIndices::Glass
          ));
          scene.getSceneObjects().push_back(glass(
              std::make_unique<Sphere>(), Float3(Half<Float>()), Float3(beside, Zero<Float>(), Zero<Float>()), index
          ));
        });
      };
      const auto beside = static_cast<Float>(0.433);
      Assert::AreEqual(0.96 * 0.96, static_cast<double>(inBlock(RefractionIndices::Glass, beside) / open), 0.01,
                       L"glass in glass", LINE_INFO());
      Assert::IsTrue(inBlock(RefractionIndices::Vacuum, beside) < static_cast<Float>(0.02) * open, L"a bubble",
                     LINE_INFO());
      // A ball of water met in its middle reflects by the two indices, ((1.5 - 1.333) / (1.5 + 1.333))^2 = 0.35 % at
      // each of its faces (2 % against air: 0.885 in all)
      Assert::AreEqual(0.96 * 0.96 * 0.9965 * 0.9965,
                       static_cast<double>(inBlock(RefractionIndices::Water, Zero<Float>()) / open), 0.005,
                       L"water in glass", LINE_INFO());
    }

    TEST_METHOD(aShadowRayThroughGlassInGlassTakesEachOnesAbsorption) {
      // A point light behind a ball of tinted air (radius 0.4, an absorption length of 0.5) with a clear ball of
      // radius 0.15 in its middle, on the way to the wall's centre: 0.5 of the chord absorb, exp(-1) of the light is
      // left (by the whole chord of 0.8: 0.202)
      const auto render = [](const bool balls) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Two<Float>(), One<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        if (balls) {
          const auto middle = Float3(Zero<Float>(), One<Float>(), Zero<Float>());
          scene.getSceneObjects().push_back(glass(
              std::make_unique<Sphere>(), Float3(static_cast<Float>(0.4)), middle, One<Float>(), Half<Float>()
          ));
          scene.getSceneObjects().push_back(
              glass(std::make_unique<Sphere>(), Float3(static_cast<Float>(0.15)), middle, One<Float>())
          );
        }
        return y(renderWallCenter(scene, RaytraceParameters{}, 0));
      };
      Assert::AreEqual(std::exp(-1.0), static_cast<double>(render(true) / render(false)), 0.01, L"both balls",
                       LINE_INFO());
    }

    TEST_METHOD(aClearPaneKeepsAnEnvironmentsLight) {
      // The wall under an environment light: its shadow rays and the wall's diffuse rays share the background's
      // light. The shadow rays pass a pane, and the diffuse rays that refract on through it find the background too:
      // they keep the share of their own direction, as the rays that find it straight (taken whole, the wall was
      // up to half brighter behind the pane).
      // (a white latitude-longitude image of radiance 1: the shader points to it)
      HDRImage image(Size2(8, 4));
      for (ASizeT index = 0; index < 32; ++index) {
        image[index] = zeroW(One<Float4>());
      }
      const auto render = [&image](const bool pane, const ASizeT diffuseSamples) {
        Scene scene{};
        scene.setBackgroundShader(
            std::make_unique<EnvironmentShader>(image, EnvironmentProjection::LatitudeLongitude)
        );
        scene.setAmbientLight(Zero<RGBS>());
        scene.getSceneObjects().push_back(wall());
        if (pane) {
          scene.getSceneObjects().push_back(clearPane());
        }
        RaytraceParameters parameters{};
        parameters.diffuseSamples = diffuseSamples;
        parameters.areaLightRays = 16;
        // the camera's ray and the diffuse rays cross both faces of the pane
        parameters.maxTraceDepth = 8;
        return y(renderWallCenter(scene, parameters, 3));
      };
      const auto open = render(false, 16);
      Assert::AreEqual(One<Float>(), open, static_cast<Float>(0.03), L"the environment's radiance", LINE_INFO());
      Assert::AreEqual(open, render(true, 16), static_cast<Float>(0.02) * open, L"behind the pane", LINE_INFO());
      // and by the shadow rays alone
      const auto shadowRays = render(false, 0);
      Assert::AreEqual(One<Float>(), shadowRays, static_cast<Float>(0.03), L"without diffuse rays", LINE_INFO());
      Assert::AreEqual(
          shadowRays, render(true, 0), static_cast<Float>(0.02) * shadowRays, L"without them behind the pane",
          LINE_INFO()
      );
    }

    TEST_METHOD(aColourLightsAsAnEnvironment) {
      // The wall under a background of radiance 1: as a plain colour only the diffuse rays find it, as an environment
      // light the shadow rays bring it alone, and both together count it once
      const auto render = [](const bool asLight, const ASizeT diffuseSamples) {
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        if (asLight) {
          scene.setBackgroundShader(std::make_unique<ColorEnvironmentShader>(
              std::make_unique<RGBBackgroundShader>(One<RGBS>()), zeroW(One<Float4>())
          ));
        }
        scene.getSceneObjects().push_back(wall());
        RaytraceParameters parameters{};
        parameters.diffuseSamples = diffuseSamples;
        parameters.areaLightRays = 16;
        return y(renderWallCenter(scene, parameters, 3));
      };
      Assert::AreEqual(Zero<Float>(), render(false, 0), L"a colour without diffuse rays", LINE_INFO());
      Assert::AreEqual(One<Float>(), render(false, 16), static_cast<Float>(0.03), L"a colour with them", LINE_INFO());
      Assert::AreEqual(One<Float>(), render(true, 0), static_cast<Float>(0.03), L"by the shadow rays", LINE_INFO());
      Assert::AreEqual(One<Float>(), render(true, 16), static_cast<Float>(0.03), L"by both", LINE_INFO());
    }

    // A portal of 1 x 1 in the plane z = 0 before the wall's center, facing the wall
    static EnvironmentPortal windowPortal() {
      return EnvironmentPortal(OneW<Float4>(), OneX<Float4>(), -OneY<Float4>(), Half<Float>(), Half<Float>());
    }

    // Black panels in the plane z = 0 around that square: the wall's center sees the background through it alone
    static void addWindowFrame(Scene &scene) {
      const auto extent = static_cast<Float>(50);
      const auto thin = static_cast<Float>(0.001);
      const auto side = (extent - Half<Float>()) * Half<Float>();
      const auto middle = (extent + Half<Float>()) * Half<Float>();
      const auto black = Zero<Float4>();
      const auto upright = Float3(side, extent, thin);
      const auto level = Float3(Half<Float>(), side, thin);
      auto& objects = scene.getSceneObjects();
      objects.push_back(panel(upright, Float3(-middle, Zero<Float>(), Zero<Float>()), black));
      objects.push_back(panel(upright, Float3(middle, Zero<Float>(), Zero<Float>()), black));
      objects.push_back(panel(level, Float3(Zero<Float>(), middle, Zero<Float>()), black));
      objects.push_back(panel(level, Float3(Zero<Float>(), -middle, Zero<Float>()), black));
    }

    TEST_METHOD(aPortalKeepsAnEnvironmentsLight) {
      // The wall under a white environment, with a portal before it in the open: half of the environment's shadow
      // rays go through the portal, each counts by the density of the mixture, and the wall's diffuse rays weigh the
      // background they find by that density too: the light is what it was, by the shadow rays alone and by both.
      // The mean of 16 sample patterns: in the open a portal costs noise (the shadow rays alone 4.5 % per pattern
      // for 0.6 % without it, with the diffuse rays 0.75 % for 0.25 %), since half of the samples go where a
      // fraction of the light comes from
      HDRImage image(Size2(8, 4));
      for (ASizeT index = 0; index < 32; ++index) {
        image[index] = zeroW(One<Float4>());
      }
      constexpr auto Seeds = 16;
      const auto render = [&image](const bool portal, const ASizeT diffuseSamples) {
        auto sum = Zero<Float>();
        for (auto seed = 0; seed < Seeds; ++seed) {
          Scene scene{};
          scene.setBackgroundShader(
              std::make_unique<EnvironmentShader>(image, EnvironmentProjection::LatitudeLongitude)
          );
          scene.setAmbientLight(Zero<RGBS>());
          scene.getSceneObjects().push_back(wall());
          if (portal) {
            const auto window = windowPortal();
            scene.setEnvironmentPortals(std::span(&window, 1));
          }
          RaytraceParameters parameters{};
          parameters.diffuseSamples = diffuseSamples;
          parameters.areaLightRays = 16;
          parameters.seedOffset = static_cast<UInt_32>(seed);
          sum += y(renderWallCenter(scene, parameters, 3));
        }
        return sum / static_cast<Float>(Seeds);
      };
      const auto open = render(false, 0);
      Assert::AreEqual(One<Float>(), open, static_cast<Float>(0.01), L"the environment's radiance", LINE_INFO());
      Assert::AreEqual(open, render(true, 0), static_cast<Float>(0.04) * open, L"with a portal", LINE_INFO());
      const auto gathered = render(false, 16);
      Assert::AreEqual(One<Float>(), gathered, static_cast<Float>(0.01), L"with diffuse rays", LINE_INFO());
      Assert::AreEqual(
          gathered, render(true, 16), static_cast<Float>(0.015) * gathered, L"with a portal and diffuse rays",
          LINE_INFO()
      );
    }

    TEST_METHOD(aPortalLowersTheNoiseBehindAWindow) {
      // The wall behind a window of 1 x 1 in a black screen, under a white environment: its center reflects the
      // window's form factor per pi (Lambert's formula). By the environment's brightness one shadow ray in 16 finds
      // the window; with a portal in it more than half of them do: the same light with a sixth of the noise between
      // the sample patterns (0.9 % per pattern for 5.4 %)
      HDRImage image(Size2(8, 4));
      for (ASizeT index = 0; index < 32; ++index) {
        image[index] = zeroW(One<Float4>());
      }
      constexpr auto Seeds = 8;
      const auto render = [&image](const bool portal, const ASizeT diffuseSamples, Float &deviation) {
        auto sum = Zero<Float>();
        auto squares = Zero<Float>();
        for (auto seed = 0; seed < Seeds; ++seed) {
          Scene scene{};
          scene.setBackgroundShader(
              std::make_unique<EnvironmentShader>(image, EnvironmentProjection::LatitudeLongitude)
          );
          scene.setAmbientLight(Zero<RGBS>());
          scene.getSceneObjects().push_back(wall());
          addWindowFrame(scene);
          if (portal) {
            const auto window = windowPortal();
            scene.setEnvironmentPortals(std::span(&window, 1));
          }
          RaytraceParameters parameters{};
          parameters.diffuseSamples = diffuseSamples;
          parameters.areaLightRays = 16;
          parameters.seedOffset = static_cast<UInt_32>(seed);
          const auto value = y(renderWallCenter(scene, parameters, 3));
          sum += value;
          squares += value * value;
        }
        const auto mean = sum / static_cast<Float>(Seeds);
        deviation = std::sqrt(std::max(squares / static_cast<Float>(Seeds) - mean * mean, Zero<Float>()));
        return mean;
      };
      LightInfo window{};
      window.position = OneW<Float4>();
      window.halfExtents = Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>());
      window.emittingFaces = LightInfo::faceBit(2, false);
      const auto expected =
          BoxLightFaces(window, Float4(Zero<Float>(), Zero<Float>(), WallZ, One<Float>()), OneZ<Float4>())
              .projectedSolidAngle
          / Pi<Float>();
      Assert::IsTrue(expected > static_cast<Float>(0.1), L"the window lights the wall", LINE_INFO());

      Float plainDeviation{};
      Float portalDeviation{};
      const auto plain = render(false, 0, plainDeviation);
      const auto through = render(true, 0, portalDeviation);
      Assert::AreEqual(expected, plain, static_cast<Float>(0.08) * expected, L"without a portal", LINE_INFO());
      Assert::AreEqual(expected, through, static_cast<Float>(0.015) * expected, L"through the portal", LINE_INFO());
      Assert::IsTrue(
          portalDeviation * static_cast<Float>(3) < plainDeviation, L"a third of the noise at most", LINE_INFO()
      );
      // and with the wall's diffuse rays, which share the window's light with the shadow rays
      Float bothDeviation{};
      const auto both = render(true, 16, bothDeviation);
      Assert::AreEqual(expected, both, static_cast<Float>(0.015) * expected, L"with diffuse rays", LINE_INFO());
    }

    TEST_METHOD(aPortalFollowsTheBrightnessSeenThroughIt) {
      // The wall behind the window, under a dim environment with a bright part of it straight behind the window (30
      // times the rest's radiance, 11 degrees across: no peak of the sampler's, which a sun's disc would be). The
      // portal's samples go by the brightness seen through it, most to the bright part: the wall keeps its light,
      // with a third of the noise between the sample patterns (1.3 % per pattern for 3.8 %)
      constexpr auto Width = 64;
      constexpr auto Height = 32;
      HDRImage image(Size2(Width, Height));
      for (ASizeT index = 0; index < Width * Height; ++index) {
        image[index] = zeroW(One<Float4>());
      }
      // the image's middle faces -z: the window, towards +z, lies where its left and right edges meet
      for (const ASizeT row : {Height / 2 - 1, Height / 2}) {
        for (const ASizeT column : {0, Width - 1}) {
          image[row * Width + column] = zeroW(Float4(static_cast<Float>(30)));
        }
      }
      constexpr auto Seeds = 8;
      const auto render = [&image](const bool portal, Float &deviation) {
        auto sum = Zero<Float>();
        auto squares = Zero<Float>();
        for (auto seed = 0; seed < Seeds; ++seed) {
          Scene scene{};
          scene.setBackgroundShader(
              std::make_unique<EnvironmentShader>(image, EnvironmentProjection::LatitudeLongitude)
          );
          scene.setAmbientLight(Zero<RGBS>());
          scene.getSceneObjects().push_back(wall());
          addWindowFrame(scene);
          if (portal) {
            const auto window = windowPortal();
            scene.setEnvironmentPortals(std::span(&window, 1));
            Assert::IsTrue(scene.getEnvironmentPortals().hasTables(), L"by the brightness", LINE_INFO());
          }
          RaytraceParameters parameters{};
          parameters.diffuseSamples = 0;
          parameters.areaLightRays = 16;
          parameters.seedOffset = static_cast<UInt_32>(seed);
          const auto value = y(renderWallCenter(scene, parameters, 3));
          sum += value;
          squares += value * value;
        }
        const auto mean = sum / static_cast<Float>(Seeds);
        deviation = std::sqrt(std::max(squares / static_cast<Float>(Seeds) - mean * mean, Zero<Float>()));
        return mean;
      };
      Float plainDeviation{};
      Float portalDeviation{};
      const auto plain = render(false, plainDeviation);
      const auto through = render(true, portalDeviation);
      Assert::IsTrue(plain > static_cast<Float>(0.3), L"the bright part lights the wall", LINE_INFO());
      Assert::AreEqual(plain, through, static_cast<Float>(0.03) * plain, L"the same light", LINE_INFO());
      Assert::IsTrue(
          portalDeviation * Two<Float>() < plainDeviation, L"half the noise at most", LINE_INFO()
      );
    }

    TEST_METHOD(aClearPaneKeepsADirectionalLightsDiscFromTheDiffuseRays) {
      // A directional light that shows its disc lights the wall by its shadow rays, which pass a pane: the wall's
      // diffuse rays skip the disc, and so do those that refract on through the pane (a disc of 30 degrees, which
      // they find)
      const auto render = [](const bool pane) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        if (pane) {
          scene.getSceneObjects().push_back(clearPane());
        }
        auto light = std::make_unique<LightInfo>();
        light->direction = OneZ<Float4>();
        light->emittance = One<RGBS>();
        light->setAngularRadius(Pi<Float>() / static_cast<Float>(6));
        light->showsDisc = true;
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 64;
        parameters.areaLightRays = 16;
        parameters.maxTraceDepth = 8;
        return y(renderWallCenter(scene, parameters, 3));
      };
      const auto open = render(false);
      Assert::IsTrue(open > static_cast<Float>(0.1), L"lit by the light", LINE_INFO());
      Assert::AreEqual(open, render(true), static_cast<Float>(0.01) * open, L"behind the pane", LINE_INFO());
    }

    // A light of radiance 1 beside the camera's view, facing the wall from the plane z = 0, with its emitter: a box
    // light, a square of 1 x 1 around x = 1, or a sphere light of the radius 0.3 there
    // The area lights of the tests behind a pane: a rectangle and a disc facing the wall, a sphere
    enum class PaneLight { Box, Sphere, Disc };

    static constexpr std::array PaneLights{PaneLight::Box, PaneLight::Sphere, PaneLight::Disc};

    [[nodiscard]] static const wchar_t *nameOf(const PaneLight kind) noexcept {
      return kind == PaneLight::Box ? L"a box light" : kind == PaneLight::Sphere ? L"a sphere light" : L"a disc light";
    }

    static void addLightBesideTheView(Scene &scene, const PaneLight kind) {
      const auto center = Float3(One<Float>(), Zero<Float>(), Zero<Float>());
      const auto radiance = zeroW(One<Float4>());
      auto light = std::make_unique<LightInfo>();
      light->position = convert<Float4>(center, One<Float>());
      std::unique_ptr<SceneObject> emitter;
      if (kind == PaneLight::Disc) {
        light->emittance = One<RGBS>();
        ShapeLightGeometry shape{};
        shape.kind = ShapeLightKind::Disc;
        shape.radius = Half<Float>();
        shape.axis = -OneZ<Float4>();
        shape.tangentU = OneX<Float4>();
        shape.tangentV = cross3(shape.axis, shape.tangentU);
        light->shape = shape;
        // the disc form lies in y = 0
        emitter = panel(Float3(One<Float>()), Float3(Zero<Float>()), Zero<Float4>(), radiance);
        emitter->setForm(std::make_unique<Disc>());
        emitter->scale(Float3(shape.radius));
        emitter->rotate(Float3(Half<Float>() * Pi<Float>(), Zero<Float>(), Zero<Float>()));
        emitter->translate(center);
      } else if (kind == PaneLight::Sphere) {
        // its intensity is its radiance times its cross-section
        const auto radius = static_cast<Float>(0.3);
        light->radius = radius;
        light->emittance = (Pi<Float>() * radius * radius) * One<RGBS>();
        emitter = panel(Float3(radius), center, Zero<Float4>(), radiance);
        emitter->setForm(std::make_unique<Sphere>());
      } else {
        light->emittance = One<RGBS>();
        light->halfExtents = Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>());
        light->emittingFaces = LightInfo::faceBit(2, false);
        emitter = panel(
            Float3(Half<Float>(), Half<Float>(), static_cast<Float>(0.0001)), center, Zero<Float4>(), radiance
        );
      }
      emitter->setLightEmitter(light.get());
      scene.getSceneObjects().push_back(std::move(emitter));
      scene.getLights().push_back(std::move(light));
    }

    TEST_METHOD(aClearPaneKeepsAnAreaLightsEmitterFromTheDiffuseRays) {
      // An area light lights the wall by its shadow rays, which pass a pane. The wall's diffuse rays that find the
      // light's emitter add nothing, and neither do those that refract on through the pane (counted whole, as they
      // were, the wall was about half brighter behind it).
      for (const auto kind : PaneLights) {
        const auto render = [kind](
                                const bool pane, const ASizeT diffuseSamples, const bool regularize = false,
                                const ASizeT causticPhotons = 0
                            ) {
          Scene scene{};
          setUpEmpty(scene);
          scene.getSceneObjects().push_back(wall());
          if (pane) {
            scene.getSceneObjects().push_back(clearPane());
          }
          addLightBesideTheView(scene, kind);
          RaytraceParameters parameters{};
          parameters.diffuseSamples = diffuseSamples;
          parameters.areaLightRays = 16;
          parameters.regularizePaths = regularize;
          parameters.causticPhotons = causticPhotons;
          // the diffuse rays cross both faces of the pane
          parameters.maxTraceDepth = 8;
          return y(renderWallCenter(scene, parameters, 3));
        };
        const auto name = nameOf(kind);
        const auto open = render(false, 0);
        Assert::IsTrue(open > static_cast<Float>(0.01), name, LINE_INFO());
        Assert::AreEqual(open, render(false, 64), static_cast<Float>(1e-4) * open, name, LINE_INFO());
        const auto behind = render(true, 0);
        Assert::AreEqual(open, behind, static_cast<Float>(0.02) * open, name, LINE_INFO());
        Assert::AreEqual(behind, render(true, 64), static_cast<Float>(1e-4) * behind, name, LINE_INFO());
        // and with the paths regularized, whose refractions stay glossy
        Assert::AreEqual(behind, render(true, 64, true), static_cast<Float>(1e-4) * behind, name, LINE_INFO());
        // a pane doesn't bend the light: photons, which bring what glass bends, bring none and take none
        Assert::AreEqual(behind, render(true, 64, false, 16384), static_cast<Float>(1e-4) * behind, name, LINE_INFO());
      }
    }

    // A box of glass that reflects by its indices and absorbs nothing
    static std::unique_ptr<SceneObject> glassBox(const Float3 &halfExtents, const Float3 &center) {
      auto pane = panel(halfExtents, center, Zero<Float4>());
      pane->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      pane->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
      );
      pane->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
          RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
      ));
      return pane;
    }

    // A pane of glass in front of the wall, 0.1 thick
    static std::unique_ptr<SceneObject> glassPane() {
      return glassBox(
          Float3(static_cast<Float>(50), static_cast<Float>(50), static_cast<Float>(0.05)),
          Float3(Zero<Float>(), Zero<Float>(), -Half<Float>())
      );
    }

    TEST_METHOD(aClearPaneKeepsAnAreaLightsHighlight) {
      // A rough wall takes an area light's highlight by shadow rays and glossy rays, weighed against each other: a
      // glossy ray that finds the light's emitter adds its part. Through a pane, which the shadow rays pass, the
      // glossy rays that refract on weigh the emitter the same way (they took it whole).
      for (const auto kind : PaneLights) {
        const auto render = [kind](
                                const int pane, const ASizeT glossySamples, const bool regularize = false,
                                const ASizeT causticPhotons = 0
                            ) {
          Scene scene{};
          setUpEmpty(scene);
          scene.getSceneObjects().push_back(glossyWall(Half<Float>(), Half<Float>(), Half<Float>()));
          if (pane == 1) {
            scene.getSceneObjects().push_back(clearPane());
          } else if (pane == 2) {
            scene.getSceneObjects().push_back(glassPane());
          }
          addLightBesideTheView(scene, kind);
          RaytraceParameters parameters{};
          parameters.areaLightRays = 16;
          parameters.glossySamples = glossySamples;
          parameters.maxTraceDepth = 8;
          parameters.regularizePaths = regularize;
          parameters.causticPhotons = causticPhotons;
          return y(renderWallCenter(scene, parameters, 15));
        };
        const auto name = nameOf(kind);
        const auto shadowRays = render(0, 0);
        Assert::IsTrue(shadowRays > static_cast<Float>(0.005), name, LINE_INFO());
        const auto open = render(0, 16);
        Assert::AreEqual(shadowRays, open, static_cast<Float>(0.03) * shadowRays, name, LINE_INFO());
        Assert::AreEqual(open, render(1, 16), static_cast<Float>(0.03) * open, name, LINE_INFO());
        // the paths regularized, whose refractions stay glossy: the same rays, the same weights
        Assert::AreEqual(render(1, 16), render(1, 16, true), static_cast<Float>(1e-4) * open, name, LINE_INFO());
        // Through glass, which bends the rays and sets them back side by side: the shadow rays pass it straight
        // with what its faces let through, and both strategies still agree (the light that the pane reflects
        // between its faces, a few thousandths, is the glossy rays' alone)
        const auto glassShadowRays = render(2, 0);
        Assert::IsTrue(glassShadowRays < static_cast<Float>(0.97) * shadowRays, name, LINE_INFO());
        Assert::IsTrue(glassShadowRays > static_cast<Float>(0.7) * shadowRays, name, LINE_INFO());
        Assert::AreEqual(
            glassShadowRays, render(2, 16), static_cast<Float>(0.03) * glassShadowRays, name, LINE_INFO()
        );
        // the pane's highlight stays the shadow rays' and the glossy rays' with photons too
        Assert::AreEqual(
            render(2, 16), render(2, 16, false, 16384), static_cast<Float>(0.01) * glassShadowRays, name, LINE_INFO()
        );
      }
    }

    // The wall's center under a sphere light of radiance 1 that shines through a clear glass ball halfway to it, both
    // shifted along y: by the light, its shadow rays and photons, or by the wall's diffuse rays that find the light's
    // emitter through the ball (the reference)
    enum class BallLight { ShadowRays, Photons, DiffuseRays };

    [[nodiscard]] static Float renderBehindBall(const BallLight by, const Float shift, const bool ball = true) {
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(wall());
      // on the line from the wall's center, which the camera sees past the ball
      const auto towardsLight = Float3(static_cast<Float>(0.6), Zero<Float>(), static_cast<Float>(0.8));
      const auto along = [&towardsLight, shift](const Float distance) {
        return Float3(Zero<Float>(), shift, WallZ) + towardsLight * Float3(distance);
      };
      if (ball) {
        auto glass = glassBox(Float3(static_cast<Float>(0.3)), along(static_cast<Float>(0.75)));
        glass->setForm(std::make_unique<Sphere>());
        scene.getSceneObjects().push_back(std::move(glass));
      }
      const auto radius = static_cast<Float>(0.25);
      const auto center = along(static_cast<Float>(1.9));
      auto emitter = panel(Float3(radius), center, Zero<Float4>(), zeroW(One<Float4>()));
      emitter->setForm(std::make_unique<Sphere>());
      RaytraceParameters parameters{};
      parameters.maxTraceDepth = 8;
      if (by == BallLight::DiffuseRays) {
        parameters.diffuseSamples = 1024;
      } else {
        auto light = std::make_unique<LightInfo>();
        light->position = convert<Float4>(center, One<Float>());
        light->radius = radius;
        light->emittance = (Pi<Float>() * radius * radius) * One<RGBS>();
        emitter->setLightEmitter(light.get());
        scene.getLights().push_back(std::move(light));
        parameters.areaLightRays = 16;
        parameters.causticPhotons = by == BallLight::Photons ? 262144 : 0;
      }
      scene.getSceneObjects().push_back(std::move(emitter));
      return y(renderWallCenter(scene, parameters, 15));
    }

    TEST_METHOD(aGlassBallFocusesALampsLight) {
      const auto open = renderBehindBall(BallLight::ShadowRays, Zero<Float>(), false);
      Assert::AreEqual(
          open, renderBehindBall(BallLight::DiffuseRays, Zero<Float>(), false), static_cast<Float>(0.03) * open,
          L"the reference without the ball", LINE_INFO()
      );
      // in the middle of the light's image, in the shadow around it, and beside the ball
      const auto focus = renderBehindBall(BallLight::Photons, Zero<Float>());
      const auto focusReference = renderBehindBall(BallLight::DiffuseRays, Zero<Float>());
      Assert::IsTrue(focusReference > static_cast<Float>(4) * open, L"a focus", LINE_INFO());
      Assert::AreEqual(focusReference, focus, static_cast<Float>(0.05) * focusReference, L"its light", LINE_INFO());
      const auto shadow = static_cast<Float>(0.35);
      const auto shadowReference = renderBehindBall(BallLight::DiffuseRays, shadow);
      Assert::IsTrue(shadowReference < static_cast<Float>(0.3) * open, L"a shadow", LINE_INFO());
      Assert::AreEqual(
          shadowReference, renderBehindBall(BallLight::Photons, shadow), static_cast<Float>(0.03) * open,
          L"around the focus", LINE_INFO()
      );
      Assert::IsTrue(
          renderBehindBall(BallLight::ShadowRays, shadow) > Half<Float>() * open,
          L"without photons the ball is as a pane", LINE_INFO()
      );
      Assert::AreEqual(
          renderBehindBall(BallLight::ShadowRays, One<Float>(), false),
          renderBehindBall(BallLight::Photons, One<Float>()), static_cast<Float>(0.03) * open, L"beside the ball",
          LINE_INFO()
      );
    }

    TEST_METHOD(aMirrorThrowsALampsLightOnTheWall) {
      // The plate beside the wall's center as a mirror: the light and, by photons, its image behind the plate light the
      // wall, as that image would without the plate
      const auto render = [](const bool mirror, const bool image, const ASizeT causticPhotons) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        if (mirror) {
          auto object = plate(Zero<Float4>());
          object->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          object->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          object->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
          scene.getSceneObjects().push_back(std::move(object));
        }
        const auto add = [&scene](const Float place) {
          auto light = std::make_unique<LightInfo>();
          light->position = Float4(place, Zero<Float>(), Zero<Float>(), One<Float>());
          light->radius = static_cast<Float>(0.2);
          light->emittance = One<RGBS>();
          scene.getLights().push_back(std::move(light));
        };
        const auto place = static_cast<Float>(-0.9);
        add(place);
        if (image) {
          add(Two<Float>() * PlateX - place);
        }
        RaytraceParameters parameters{};
        parameters.areaLightRays = 16;
        parameters.causticPhotons = causticPhotons;
        return y(renderWallCenter(scene, parameters, 3));
      };
      const auto alone = render(false, false, 0);
      const auto withImage = render(false, true, 0);
      Assert::IsTrue(withImage > static_cast<Float>(1.1) * alone, L"the image's light", LINE_INFO());
      Assert::AreEqual(alone, render(true, false, 0), static_cast<Float>(0.001) * alone, L"no photons", LINE_INFO());
      Assert::AreEqual(
          withImage - alone, render(true, false, 131072) - alone, static_cast<Float>(0.05) * (withImage - alone),
          L"by photons", LINE_INFO()
      );
    }

    TEST_METHOD(hitsOfDiffuseRaysKeepTheAmbientLight) {
      // One bounce: the plate's hits trace no diffuse rays and show the ambient light, so the wall's center reflects
      // the ambient light times the plate's form factor (the projected solid angle of its face over pi): the plate's
      // white reflects all of it.
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));

      LightInfo plateFace{};
      plateFace.position = Float4(PlateX, Zero<Float>(), static_cast<Float>(0.002), One<Float>());
      plateFace.halfExtents = Float4(Zero<Float>(), Two<Float>(), static_cast<Float>(0.999), Zero<Float>());
      plateFace.emittingFaces = LightInfo::faceBit(0, false);
      const auto formFactor =
          BoxLightFaces(plateFace, Float4(Zero<Float>(), Zero<Float>(), WallZ, One<Float>()), OneZ<Float4>())
              .projectedSolidAngle
          / Pi<Float>();

      const auto ambient = renderWallCenter(scene, 0);
      const auto bounced = renderWallCenter(scene, 64);
      Assert::IsTrue(
          formFactor > static_cast<Float>(0.1) && formFactor < Half<Float>(), L"the plate fills part of the hemisphere",
          LINE_INFO()
      );
      Assert::AreEqual(
          formFactor, rgbSum(bounced) / rgbSum(ambient), static_cast<Float>(0.02) * formFactor, L"one bounce",
          LINE_INFO()
      );
    }

    TEST_METHOD(irradianceRecordsGiveTheOneBounceOfTheirRays) {
      // the wall's center of hitsOfDiffuseRaysKeepTheAmbientLight from irradiance records (each sub-sample's own, at
      // its hit) instead of its diffuse rays: the same irradiance, from other rays
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));

      const auto traced = renderWallCenter(scene, 64);
      const auto cached = renderWallCenter(scene, 64, true);
      Assert::AreEqual(
          One<Float>(), rgbSum(cached) / rgbSum(traced), static_cast<Float>(0.02), L"the same irradiance", LINE_INFO()
      );
      Assert::AreNotEqual(rgbSum(traced), rgbSum(cached), L"from the records' rays", LINE_INFO());
    }

    TEST_METHOD(irradianceRecordsKeepALinesColour) {
      // a distant green laser along the wall lights the white plate evenly: the wall's center gets its light from the
      // plate (one bounce), from the irradiance records (each sub-sample's at its own wavelengths) as from its diffuse
      // rays, both in the line's colour. 256 diffuse rays: only the sub-sample whose band holds the line sees it, so
      // its rays alone estimate the bounce (with 64 they scatter by 6 %, the records by 2 %)
      const auto line = narrowBand(static_cast<Float>(532), Zero<Float>());
      const auto render = [&line](const bool irradianceCaching) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
        auto light = std::make_unique<LightInfo>(LightInfo::banded(line, One<Float>()));
        light->direction = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        return xyzOf(renderWallCenter(scene, 256, irradianceCaching));
      };

      const auto traced = render(false);
      const auto cached = render(true);
      Assert::IsTrue(y(traced) > static_cast<Float>(0.01), L"the plate's light reaches the wall", LINE_INFO());
      Assert::IsTrue(sameChromaticity(line->xyz(), traced, static_cast<Float>(0.01)), L"traced", LINE_INFO());
      Assert::IsTrue(sameChromaticity(line->xyz(), cached, static_cast<Float>(0.01)), L"cached", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), y(cached) / y(traced), static_cast<Float>(0.03), L"the same brightness", LINE_INFO()
      );
    }

    TEST_METHOD(aPreviewsIrradianceRecordsKeepALinesColour) {
      // the laser of irradianceRecordsKeepALinesColour in a preview (one sub-sample of 8 pixel contexts, whose tents
      // hold the line in 2 to 4 of them, denoised): each record keeps the irradiance at each of its sub-sample's
      // contexts, so the wall's pixels get the line where their contexts hold it, from the records as from their
      // diffuse rays (both within 0.005 of the line's xy, the records within 1 % of the rays' brightness). Shifted to
      // the other contexts' wavelengths 50 nm apart, the records smeared the line over its neighbours' wavelengths:
      // x +0.014, y -0.021 from the rays' and 5 % darker
      const auto line = narrowBand(static_cast<Float>(532), Zero<Float>());
      const auto render = [&line](const bool irradianceCaching) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
        auto light = std::make_unique<LightInfo>(LightInfo::banded(line, One<Float>()));
        light->direction = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 256;
        parameters.irradianceCaching = irradianceCaching;
        auto redSpread = Zero<Float>();
        return xyzOf(renderPanelMean(scene, parameters, 16, 1, true, redSpread));
      };

      const auto traced = render(false);
      const auto cached = render(true);
      Assert::IsTrue(y(traced) > static_cast<Float>(0.01), L"the plate's light reaches the wall", LINE_INFO());
      Assert::IsTrue(sameChromaticity(line->xyz(), traced, static_cast<Float>(0.01)), L"traced", LINE_INFO());
      Assert::IsTrue(sameChromaticity(line->xyz(), cached, static_cast<Float>(0.01)), L"cached", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), y(cached) / y(traced), static_cast<Float>(0.03), L"the same brightness", LINE_INFO()
      );
    }

    TEST_METHOD(aRenderKeepsTheRecordsOfTheOneBeforeItWhereItsRequestSaysSo) {
      // the wall and the plate under ambient light, four times from the same view: a render that keeps the records
      // of the one before it traces no diffuse rays for new ones; one that doesn't say so, or that comes with work
      // on the scene, starts anew
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(10);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      Camera camera{};
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(32)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      RaysObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.diffuseSamples = 16;
      parameters.irradianceCaching = true;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(32, 32);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.tileSize = 8;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      const auto render = [&](const bool keep, const bool withWork = false) {
        std::unique_lock lock(observer.mutex);
        parameters.keepIrradianceRecords = keep;
        if (withWork) {
          raytracer.enqueueWork([] {});
        }
        const auto run = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == run; });
        return observer.secondaryRays;
      };
      const auto first = render(false);
      const auto kept = render(true);
      const auto anew = render(false);
      const auto afterWork = render(true, true);
      const auto keptAgain = render(true);
      Assert::IsTrue(first > ASizeT{256}, L"records' rays", LINE_INFO());
      // a record takes 256 diffuse rays; the pixels the records don't cover fully trace their own either way
      Assert::IsTrue(kept + ASizeT{256} <= first, L"no new records", LINE_INFO());
      Assert::AreEqual(first, anew, L"anew", LINE_INFO());
      Assert::AreEqual(first, afterWork, L"anew after work", LINE_INFO());
      Assert::AreEqual(kept, keptAgain, L"kept again", LINE_INFO());
    }

    TEST_METHOD(aRenderCancelledBeforeItsRecordsLeavesNoneToKeep) {
      // the wall and the plate under ambient light with a mirror and a lamp: a render, then one of a changed scene (its
      // request doesn't keep the records) that is stopped at its photons, long before it has records of its own, then
      // one that keeps the records of the render before it: there are none of this scene
      Scene scene{};
      Camera camera{};
      RaysObserver observer{};
      auto parameters = mirrorRoom(scene, camera, observer);

      Raytracer raytracer{};
      const auto render = [&](const bool keep) {
        std::unique_lock lock(observer.mutex);
        parameters.keepIrradianceRecords = keep;
        const auto run = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == run; });
        return observer.secondaryRays;
      };
      const auto first = render(false);
      Assert::IsTrue(render(true) + ASizeT{256} <= first, L"kept where nothing changed", LINE_INFO());

      auto slow = parameters;
      slow.keepIrradianceRecords = false;
      slow.cancellable = true;
      slow.causticPhotons = ASizeT{1} << 24;
      waitForPhotons(raytracer, raytracer.trigger(slow));
      Assert::AreEqual(first, render(true), L"anew, as the changed scene's first", LINE_INFO());
    }

    TEST_METHOD(aRequestThatKeepsTheSceneLeavesTheRunningPhotonsToItself) {
      // a render of a changed scene is stopped at its many photons by a request that only moves the camera: that one
      // needs the same photons, which are finished for it, and doesn't send them again
      Scene scene{};
      Camera camera{};
      RaysObserver observer{};
      auto parameters = mirrorRoom(scene, camera, observer);
      parameters.causticPhotons = ASizeT{1} << 20;
      Raytracer raytracer{};
      const auto render = [&](const bool keep) {
        std::unique_lock lock(observer.mutex);
        parameters.keepIrradianceRecords = keep;
        const auto run = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == run; });
        return observer.secondaryRays;
      };
      const auto withPhotons = render(false);
      auto stopped = parameters;
      stopped.keepIrradianceRecords = false;
      stopped.cancellable = true;
      waitForPhotons(raytracer, raytracer.trigger(stopped));
      const auto withoutPhotons = render(true);
      Assert::IsTrue(withoutPhotons + (ASizeT{1} << 19) < withPhotons, L"not sent again", LINE_INFO());
      Assert::IsTrue(withoutPhotons > ASizeT{0}, L"with records of its own", LINE_INFO());
    }

    TEST_METHOD(aSlowRendersPhotonsStopForAChangedScene) {
      // 16 million photons take seconds. A newer request for a changed scene stops them where the render was expected
      // to be quick (it isn't cancellable, but slow by now), and where it follows a stopped one, whose first tiles
      // nothing stops (centerFirst): it goes on to these without its photons
      for (const auto cancellable : {false, true}) {
        Scene scene{};
        Camera camera{};
        RaysObserver observer{};
        auto parameters = mirrorRoom(scene, camera, observer);
        auto slow = parameters;
        slow.causticPhotons = ASizeT{1} << 24;
        slow.cancellable = cancellable;
        slow.cancellableAfter = 0.01;
        slow.centerFirst = true;
        Raytracer raytracer{};
        waitForPhotons(raytracer, raytracer.trigger(slow));
        waitForPhotons(raytracer, raytracer.trigger(slow));
        const auto start = std::chrono::steady_clock::now();
        std::unique_lock lock(observer.mutex);
        const auto last = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == last; });
        const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        Assert::IsTrue(seconds < 1.0, L"stopped at once", LINE_INFO());
      }
    }

    TEST_METHOD(aRendersViewIsTheCamerasWhenItWasAskedFor) {
      // the camera turns away as soon as the render is asked for: the UI moves it while a render waits and runs
      const auto render = [](const bool movesOn) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getLights().push_back(squareLight());
        scene.buildSceneGraph();
        constexpr auto FieldOfView = static_cast<Float>(10);
        const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
        Camera camera{};
        camera.setProjection(FieldOfView, Float2(static_cast<Float>(32)), zPlanes);
        camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));
        ImageObserver observer{};
        RaytraceParameters parameters{};
        parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
        parameters.sceneShader = &scene;
        parameters.cullingOrientation = -1;
        parameters.resolution = Size2(32, 32);
        parameters.perspectiveZPlanes = zPlanes;
        parameters.perspectiveFOV = FieldOfView;
        parameters.samplingFactor = One<Float>();
        parameters.observer = &observer;
        parameters.camera = &camera;

        Raytracer raytracer{};
        std::unique_lock lock(observer.mutex);
        // (the worker is busy until the camera has moved)
        std::mutex moving;
        std::unique_lock waits(moving);
        raytracer.enqueueWork([&moving] { std::lock_guard until(moving); });
        raytracer.trigger(parameters);
        if (movesOn) {
          camera.translate(Float3(static_cast<Float>(10), Zero<Float>(), Zero<Float>()));
        }
        waits.unlock();
        observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
        const auto *const pixels = observer.image->getData();
        return std::vector(pixels, pixels + 32 * 32);
      };
      const auto still = render(false);
      const auto moved = render(true);
      Assert::IsTrue(y(still[16 * 32 + 16]) > Zero<Float>(), L"lit", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < still.size(); ++i) {
        Assert::IsTrue(allTrue(still[i] == moved[i]), L"the same view", LINE_INFO());
      }
    }

    TEST_METHOD(theRoundsOfAdaptiveSamplingTakeTheIrradianceRecords) {
      // the wall and the plate under ambient light with two further rounds for every pixel: their diffuse light comes
      // from the first round's records, not from diffuse rays of their own, and is the same
      const auto render = [](const ASizeT rounds, ASizeT &secondaryRays) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 16;
        parameters.irradianceCaching = true;
        parameters.areaLightRays = 1;
        parameters.adaptiveRounds = rounds;
        parameters.adaptiveThreshold = Zero<Float>();
        ImageObserver observer{};
        (void)renderView(scene, parameters, 32, 1, observer);
        secondaryRays = observer.secondaryRays;
        return meanOf(*observer.image);
      };
      auto raysOfOne = Zero<ASizeT>();
      auto raysOfThree = Zero<ASizeT>();
      const auto one = render(0, raysOfOne);
      const auto three = render(2, raysOfThree);
      Assert::AreEqual(y(one), y(three), static_cast<Float>(0.02) * y(one), L"as bright", LINE_INFO());
      // 8192 hits more, which would trace up to 16 rays each; a few lie where the records don't reach
      Assert::IsTrue(raysOfThree < raysOfOne + ASizeT{1024}, L"by the same records", LINE_INFO());
    }

    TEST_METHOD(aRenderTakesTheBuffersOfOneThatNobodyHoldsAnyMore) {
      // the wall and the plate under ambient light, three times: the third render takes the first one's image, which
      // the observer let go of with the second, zeroed (a pixel is the sum of its sub-samples: the same image again)
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(10);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      Camera camera{};
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(32)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      RaysObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(32, 32);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 1;
      parameters.tileSize = 8;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      const auto render = [&] {
        std::unique_lock lock(observer.mutex);
        const auto run = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == run; });
        return observer.image.get();
      };
      const auto* const first = render();
      auto pixels = std::vector<Float4>(first->getData(), first->getData() + 32 * 32);
      const auto* const second = render();
      const auto* const third = render();
      Assert::IsTrue(second != first, L"the first one is held: a new image", LINE_INFO());
      Assert::IsTrue(third == first, L"the first one's image again", LINE_INFO());
      auto differing = Zero<ASizeT>();
      for (auto i = Zero<ASizeT>(); i < pixels.size(); ++i) {
        differing += static_cast<ASizeT>(anyTrue(pixels[i] != (*third)[i]));
      }
      Assert::AreEqual(Zero<ASizeT>(), differing, L"the same image", LINE_INFO());
      Assert::IsTrue(x(pixels[16 * 32 + 16]) > Zero<Float>(), L"lit", LINE_INFO());
    }

    TEST_METHOD(aRenderWithKeptRecordsLooksLikeOneFromScratch) {
      // the wall and the plate under ambient light, rendered, then after a step of the camera to the side once with
      // the records of the render before and once anew: the kept records' image is the new one's within the
      // interpolation's difference, by fewer diffuse rays
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), static_cast<Float>(0.2) * One<RGBS>());
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(20);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      Camera camera{};
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(32)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      RaysObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.diffuseSamples = 16;
      parameters.irradianceCaching = true;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(32, 32);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.tileSize = 8;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      const auto render = [&](const bool keep) {
        std::unique_lock lock(observer.mutex);
        parameters.keepIrradianceRecords = keep;
        const auto run = raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.run == run; });
        const auto* const pixels = observer.image->getData();
        return std::pair{observer.secondaryRays, std::vector(pixels, pixels + 32 * 32)};
      };
      render(false);
      camera.translate(Float3(static_cast<Float>(0.05), Zero<Float>(), Zero<Float>()));
      const auto [keptRays, kept] = render(true);
      const auto [anewRays, anew] = render(false);
      Assert::IsTrue(keptRays + ASizeT{256} <= anewRays, L"fewer diffuse rays", LINE_INFO());

      auto keptSum = Zero<Float>();
      auto anewSum = Zero<Float>();
      auto difference = Zero<Float>();
      for (auto i = Zero<ASizeT>(); i < kept.size(); ++i) {
        keptSum += y(kept[i]);
        anewSum += y(anew[i]);
        difference += vectorization::abs(y(kept[i]) - y(anew[i]));
      }
      Assert::IsTrue(anewSum > Zero<Float>(), L"lit", LINE_INFO());
      Assert::AreEqual(anewSum, keptSum, static_cast<Float>(0.02) * anewSum, L"mean", LINE_INFO());
      Assert::IsTrue(difference < static_cast<Float>(0.05) * anewSum, L"pixels", LINE_INFO());
    }

    TEST_METHOD(subSampleCountsAgreeOnSaturatedColours) {
      // The sub-samples' hero wavelengths stratify one wavelength step: 2 x 2, 3 x 3 and 4 x 4 sub-samples take 32 or
      // more wavelengths, and a saturated red comes out the same. Strata of the whole visible range gave 2 x 2 the 8
      // wavelengths of a single sub-sample, 10 % darker.
      const auto render = [](const ASizeT superSampling) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
            Float4(static_cast<Float>(0.9), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
        ));
        return renderWallCenter(scene, 0, false, superSampling);
      };
      const auto twoByTwo = render(1);
      const auto threeByThree = render(2);
      const auto fourByFour = render(3);
      Assert::AreEqual(x(fourByFour), x(twoByTwo), static_cast<Float>(0.01) * x(fourByFour), L"2 x 2", LINE_INFO());
      Assert::AreEqual(x(fourByFour), x(threeByThree), static_cast<Float>(0.01) * x(fourByFour), L"3 x 3", LINE_INFO());
    }

    TEST_METHOD(aDenoisedPreviewKeepsALinesLight) {
      // a green laser lights a white panel: in a preview, the tents of 2 to 4 of the 8 pixel contexts hold its line,
      // and the pixels of the others are dark. The denoiser's first pass compares the pixels without that dither
      // (ATrousDenoiser::contextGuide): the preview within 1.1 % of the light of 4 x 4 sub-samples; compared as they
      // were, the pixels of the line's contexts took more of the others' light than they took of theirs, 9.8 % less
      const auto line = narrowBand(static_cast<Float>(532), Zero<Float>());
      const auto render = [&line](const ASizeT superSampling) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), static_cast<Float>(0.8) * zeroW(One<Float4>())
        ));
        auto light = std::make_unique<LightInfo>(LightInfo::banded(line, One<Float>()));
        light->direction = Float4(Zero<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        scene.getLights().push_back(std::move(light));
        auto redSpread = Zero<Float>();
        return xyzOf(renderPanelMean(scene, 32, superSampling, true, redSpread));
      };
      const auto preview = render(0);
      const auto fourByFour = render(3);
      Assert::IsTrue(y(fourByFour) > static_cast<Float>(0.1), L"the laser lights the panel", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), y(preview) / y(fourByFour), static_cast<Float>(0.02), L"the same brightness", LINE_INFO()
      );
    }

    TEST_METHOD(aDenoisedPreviewForAOneChannelSensorShowsNoPatternUnderANarrowBand) {
      // a small white ball in the light of an 850 nm illuminator beside the camera, seen by an image intensifier: its
      // brightness goes smoothly over it. The denoiser doesn't even out what neighbouring pixels of round things see
      // apart: by tents that hold the band in half of a preview's pixel contexts, the ball had a pattern of pixels
      // (up to 30 % off their neighbours)
      const auto band = narrowBand(static_cast<Float>(850), static_cast<Float>(40));
      const auto render = [&band](const ASizeT superSampling, ImageObserver &observer) {
        Scene scene{};
        setUpEmpty(scene);
        auto ball = panel(
            Float3(static_cast<Float>(0.01)), Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
            static_cast<Float>(0.8) * zeroW(One<Float4>())
        );
        ball->setForm(std::make_unique<Sphere>());
        scene.getSceneObjects().push_back(std::move(ball));
        auto light = std::make_unique<LightInfo>(LightInfo::banded(band, One<Float>()));
        light->direction = OneZ<Float4>();
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.sensor = spectral::builtInSensor(spectral::Sensor::GalliumArsenideIntensifier);
        parameters.areaLightRays = 1;
        parameters.denoise = true;
        (void)renderView(scene, parameters, 24, superSampling, observer);
      };
      ImageObserver preview{};
      render(0, preview);
      ImageObserver full{};
      render(3, full);
      // the middle 8 x 8 pixels
      auto unlike = Zero<Float>();
      auto previews = Zero<Float>();
      auto fulls = Zero<Float>();
      for (auto row = ASizeT{8}; row < 16; ++row) {
        for (auto column = ASizeT{8}; column < 16; ++column) {
          const auto at = [row](const ImageObserver &observer, const ASizeT place) {
            return x(Float4(observer.image->getData() + row * 24 + place));
          };
          const auto value = at(preview, column);
          const auto beside = Half<Float>() * (at(preview, column - 1) + at(preview, column + 1));
          unlike = std::max(unlike, std::abs(value - beside) / value);
          previews += value;
          fulls += at(full, column);
        }
      }
      Assert::IsTrue(fulls > static_cast<Float>(6.4), L"lit", LINE_INFO());
      Assert::IsTrue(unlike < static_cast<Float>(0.02), L"as its neighbours", LINE_INFO());
      Assert::AreEqual(One<Float>(), previews / fulls, static_cast<Float>(0.02), L"as bright", LINE_INFO());
    }

    TEST_METHOD(denoisedPreviewPixelsVaryTheirWavelengths) {
      // A single sub-sample per pixel (the fast preview) takes one of 8 hero wavelengths per pixel where the denoiser
      // averages them, so that every 5 x 5 pixels take 64 wavelengths: the saturated red's mean comes out as from
      // 4 x 4 sub-samples. With the same 8 wavelengths in every pixel, it came out 6 % brighter in the Cornell box's
      // red wall. Undenoised, every pixel keeps the same 8 (their dither would show).
      const auto render = [](const ASizeT superSampling, const bool denoised, Float &redSpread) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
            Float4(static_cast<Float>(0.9), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
        ));
        return renderPanelMean(scene, 16, superSampling, denoised, redSpread);
      };
      auto spread = Zero<Float>();
      const auto single = render(0, true, spread);
      const auto fourByFour = render(3, true, spread);
      Assert::AreEqual(x(fourByFour), x(single), static_cast<Float>(0.005) * x(fourByFour), L"red", LINE_INFO());
      Assert::AreEqual(y(fourByFour), y(single), static_cast<Float>(0.02) * y(fourByFour), L"green", LINE_INFO());
      // for the spread
      (void)render(0, false, spread);
      Assert::AreEqual(Zero<Float>(), spread, L"undenoised: the same wavelengths", LINE_INFO());
    }

    TEST_METHOD(theTilesOfADenoisedPreviewShowNoPatternOfTheirWavelengths) {
      // the window shows a slow preview's tiles before the denoiser averages their pixels' wavelengths: a saturated red
      // came as a checker
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
      scene.getSceneObjects().push_back(panel(
          Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
      ));
      RaytraceParameters parameters{};
      parameters.areaLightRays = 1;
      parameters.denoise = true;
      parameters.tileSize = 8;
      parameters.cancellable = true;
      ImageObserver observer{};
      const auto progress = renderView(scene, parameters, 20, 0, observer);
      Assert::IsTrue(progress->image().get() != observer.image.get(), L"an image of their own", LINE_INFO());
      const auto finished = x(Float4(observer.image->getData() + 210));
      for (auto i = Zero<ASizeT>(); i < 400; ++i) {
        Assert::AreEqual(
            finished, x(Float4(progress->image()->getData() + i)), static_cast<Float>(0.03) * finished, L"red",
            LINE_INFO()
        );
      }

      // quick previews show no tiles, and undenoised ones have no pattern: their image itself
      parameters.cancellable = false;
      ImageObserver quick{};
      Assert::IsTrue(
          renderView(scene, parameters, 20, 0, quick)->image().get() == quick.image.get(), L"quick", LINE_INFO()
      );
      parameters.cancellable = true;
      parameters.denoise = false;
      ImageObserver undenoised{};
      Assert::IsTrue(
          renderView(scene, parameters, 20, 0, undenoised)->image().get() == undenoised.image.get(), L"undenoised",
          LINE_INFO()
      );
    }

    TEST_METHOD(theSpectraOfAFlatBackgroundAreFlatAndKeepItsLuminance) {
      // a background of a flat spectrum (a measured table of 0.5 as a light): every bin of every pixel 0.5, the
      // image's luminance 0.5, and the layout's conversion of the bins gives that luminance; its chromaticity differs
      // from the renderer's 8 wavelengths per sub-sample by the bins' error alone
      Scene scene{};
      setUpEmpty(scene);
      constexpr auto table = floatArray({0.5, 0.5});
      const auto flat = scene.addColorSpectrum(
          std::make_shared<const spectral::CumulativeSpectrum>(
              spectral::CumulativeSpectrum::measured(spectral::LAMBDA_MIN, spectral::LAMBDA_RANGE, table)
          ),
          true
      );
      scene.setBackgroundShader(std::make_unique<ColorSpectrumBackgroundShader>(flat, One<Float>()));
      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.spectralOutput = true;
      (void)renderView(scene, parameters, 4, 2, observer);
      Assert::IsNotNull(observer.spectralImage.get(), L"the render keeps its spectra", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < 16; ++i) {
        const auto bins = (*observer.spectralImage)[i];
        for (auto bin = Zero<ASizeT>(); bin < 8; ++bin) {
          Assert::AreEqual(Half<Float>(), bins[bin], static_cast<Float>(1e-5), L"flat", LINE_INFO());
        }
        Assert::AreEqual(
            Half<Float>(), y(xyzOf((*observer.image)[i])), static_cast<Float>(1e-5), L"the image's luminance",
            LINE_INFO()
        );
      }
      const auto error = binningError(*observer.image, *observer.spectralImage);
      logBinningError(L"flat background, 3 x 3", error);
      Assert::AreEqual(Zero<Float>(), error.pixelLuminance, static_cast<Float>(1e-5), L"the same luminance", LINE_INFO());
      Assert::IsTrue(error.pixelChromaticity < static_cast<Float>(0.002), L"about the same chromaticity", LINE_INFO());
    }

    TEST_METHOD(theSpectraKeepAFlatLightsColourThroughTheAdaptiveRounds) {
      // white surfaces under a light of a flat spectrum (a measured table of 1), diffuse rays and adaptive rounds:
      // every pixel's bins are flat and give its luminance and chromaticity, whatever rounds it took
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(wall());
      scene.getSceneObjects().push_back(plate(zeroW(One<Float4>())));
      constexpr auto table = floatArray({1.0, 1.0});
      auto light = std::make_unique<LightInfo>(LightInfo::banded(
          std::make_shared<const spectral::CumulativeSpectrum>(
              spectral::CumulativeSpectrum::measured(spectral::LAMBDA_MIN, spectral::LAMBDA_RANGE, table)
          ),
          One<Float>()
      ));
      light->position = Float4(static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>(), One<Float>());
      scene.getLights().push_back(std::move(light));
      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.diffuseSamples = 2;
      parameters.adaptiveRounds = 3;
      parameters.adaptiveThreshold = static_cast<Float>(0.0001);
      parameters.spectralOutput = true;
      renderView(scene, parameters, 8, 1, observer);
      Assert::IsTrue(observer.primaryRays > static_cast<ASizeT>(8 * 8 * 4), L"adaptive rounds", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < 64; ++i) {
        const auto bins = (*observer.spectralImage)[i];
        Assert::IsTrue(y(xyzOf((*observer.image)[i])) > Zero<Float>(), L"lit", LINE_INFO());
        // the bins' smallest and largest value (the same in every lane)
        const auto lowest = minv(bins)[0];
        const auto highest = maxv(bins)[0];
        Assert::AreEqual(lowest, highest, static_cast<Float>(1e-5) * highest, L"flat", LINE_INFO());
      }
      const auto error = binningError(*observer.image, *observer.spectralImage);
      logBinningError(L"flat light, 2 x 2 and rounds", error);
      Assert::AreEqual(Zero<Float>(), error.pixelLuminance, static_cast<Float>(1e-5), L"the same luminance", LINE_INFO());
      Assert::IsTrue(error.pixelChromaticity < static_cast<Float>(0.002), L"about the same chromaticity", LINE_INFO());
    }

    TEST_METHOD(theSpectraGiveSaturatedColoursWithinTheErrorOf50nmBins) {
      // a saturated red and a blue wall half under white light and diffuse rays, 2 x 2 sub-samples and adaptive
      // rounds: the bins' colours, converted as the spectral layout does (each bin constant), differ from the image's,
      // which the renderer integrates at its exact wavelengths. Within a bin, the red's reflectance rises where y-bar
      // falls (580 to 630 nm): the product of their means overestimates the integral of their product. Measured: the
      // mean colour's luminance +13 %, its chromaticity 0.020 off; pixels up to 0.32 and 0.048 (the blue's, whose
      // luminance is low)
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
      scene.getSceneObjects().push_back(panel(
          Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
          Float3(Two<Float>() - static_cast<Float>(0.005), Zero<Float>(), NegativeOne<Float>()),
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
      ));
      scene.getSceneObjects().push_back(panel(
          Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
          Float3(static_cast<Float>(-2.005), Zero<Float>(), NegativeOne<Float>()),
          Float4(static_cast<Float>(0.05), static_cast<Float>(0.1), static_cast<Float>(0.9), Zero<Float>())
      ));
      scene.getSceneObjects().push_back(plate(OneX<Float4>()));
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>(), One<Float>());
      light->emittance = One<RGBS>();
      scene.getLights().push_back(std::move(light));
      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.diffuseSamples = 2;
      parameters.adaptiveRounds = 3;
      parameters.adaptiveThreshold = static_cast<Float>(0.0001);
      parameters.spectralOutput = true;
      renderView(scene, parameters, 8, 1, observer);
      Assert::IsTrue(observer.primaryRays > static_cast<ASizeT>(8 * 8 * 4), L"adaptive rounds", LINE_INFO());
      const auto error = binningError(*observer.image, *observer.spectralImage);
      logBinningError(L"red and blue, 2 x 2 and rounds", error);
      Assert::IsTrue(error.meanLuminance < static_cast<Float>(0.15), L"luminance", LINE_INFO());
      Assert::IsTrue(error.meanChromaticity < static_cast<Float>(0.025), L"chromaticity", LINE_INFO());
    }

    TEST_METHOD(aDenoisedPreviewsSpectraGiveItsColourWithinTheBinsError) {
      // one sub-sample per pixel at the wavelengths of its pixel context, denoised: the bins, filtered with the
      // colours' weights, give the denoised image's colour within the bins' error (the red's mean +7.1 % and 0.024)
      Scene scene{};
      setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
      scene.getSceneObjects().push_back(panel(
          Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()),
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>())
      ));
      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.areaLightRays = 1;
      parameters.denoise = true;
      parameters.spectralOutput = true;
      renderView(scene, parameters, 16, 0, observer);
      const auto error = binningError(*observer.image, *observer.spectralImage);
      logBinningError(L"red, denoised preview", error);
      Assert::IsTrue(error.meanLuminance < static_cast<Float>(0.1), L"luminance", LINE_INFO());
      Assert::IsTrue(error.meanChromaticity < static_cast<Float>(0.03), L"chromaticity", LINE_INFO());
    }

    TEST_METHOD(theImageStaysTheSameWithItsSpectra) {
      // the spectra are kept beside the image: its bytes don't change, in a denoised preview and with adaptive rounds
      const auto render = [](const ASizeT superSampling, const bool spectra) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), One<RGBS>());
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(OneX<Float4>()));
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        ImageObserver observer{};
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 2;
        parameters.adaptiveRounds = 3;
        parameters.adaptiveThreshold = static_cast<Float>(0.0001);
        parameters.denoise = superSampling == 0;
        parameters.spectralOutput = spectra;
        renderView(scene, parameters, 8, superSampling, observer);
        Assert::AreEqual(spectra, observer.spectralImage != nullptr, L"spectra only when asked", LINE_INFO());
        return observer.image;
      };
      for (const auto superSampling : {ASizeT{0}, ASizeT{1}}) {
        const auto plain = render(superSampling, false);
        const auto withSpectra = render(superSampling, true);
        for (auto i = Zero<ASizeT>(); i < 64; ++i) {
          Assert::IsTrue(allTrue((*plain)[i] == (*withSpectra)[i]), L"the same pixels", LINE_INFO());
        }
      }
    }

    TEST_METHOD(colourBleedsFromARedPlateOntoTheWhiteWall) {
      // a white light at (-0.2, 0, 0) lights the wall's center and the red plate beside it (the pipeline shows the
      // flat spectrum of white light as a warm white: red over green is above 1 already)
      const auto render = [](const ASizeT diffuseSamples) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(wall());
        scene.getSceneObjects().push_back(plate(OneX<Float4>()));
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        return renderWallCenter(scene, diffuseSamples);
      };

      const auto direct = render(0);
      const auto bled = render(64);
      Assert::IsTrue(
          x(bled) / y(bled) > static_cast<Float>(1.1) * x(direct) / y(direct), L"redder with diffuse rays", LINE_INFO()
      );
      Assert::AreEqual(
          y(direct), y(bled), static_cast<Float>(0.02) * y(direct), L"the red plate adds no green", LINE_INFO()
      );
    }

    // A thick slab in the wall's place, its front at z = -1: of the diffusion (a grey) and the mean free paths of
    // subsurface scattering, half as wide as given (x)
    static std::unique_ptr<SceneObject> scatteringSlab(
        const Float diffusion, const Float4 &meanFreePaths, const Float halfWidth = Two<Float>()
    ) {
      auto object = panel(
          Float3(halfWidth, Two<Float>(), One<Float>()), Float3(Zero<Float>(), Zero<Float>(), -Two<Float>()),
          Float4(diffusion, diffusion, diffusion, Zero<Float>())
      );
      object->setSubsurfaceShader(std::make_unique<Resources::ConstMaterialShader>(meanFreePaths));
      return object;
    }

    // Renders the slab's center under a white directional light of irradiance 1 from straight ahead, with up to the
    // subsurface samples; beside (other objects next to the slab)
    static Float4 renderSlabCenter(
        std::unique_ptr<SceneObject> slab, const ASizeT subsurfaceSamples,
        std::vector<std::unique_ptr<SceneObject>> beside = {}, const ASizeT superSampling = 3
    ) {
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(std::move(slab));
      for (auto &object : beside) {
        scene.getSceneObjects().push_back(std::move(object));
      }
      auto light = std::make_unique<LightInfo>();
      light->direction = OneZ<Float4>();
      light->emittance = One<RGBS>();
      scene.getLights().push_back(std::move(light));
      RaytraceParameters parameters{};
      parameters.subsurfaceSamples = subsurfaceSamples;
      return renderWallCenter(scene, parameters, superSampling);
    }

    TEST_METHOD(aFlatSlabUnderUniformLightReflectsItsAlbedoWithSubsurfaceScattering) {
      // the profile integrates to 1: whatever the mean free path, the slab reflects what Lambert's diffusion does
      const auto lambert = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>()), 16);
      Assert::IsTrue(y(lambert) > static_cast<Float>(0.1), L"lit", LINE_INFO());
      for (const auto meanFreePath : floatArray({0.002, 0.02})) {
        const auto scattered = renderSlabCenter(
            scatteringSlab(Half<Float>(), Float4(meanFreePath, meanFreePath, meanFreePath, Zero<Float>())), 16
        );
        Assert::AreEqual(x(lambert), x(scattered), static_cast<Float>(0.01) * x(lambert), L"red", LINE_INFO());
        Assert::AreEqual(y(lambert), y(scattered), static_cast<Float>(0.01) * y(lambert), L"green", LINE_INFO());
        Assert::AreEqual(z(lambert), z(scattered), static_cast<Float>(0.01) * z(lambert), L"blue", LINE_INFO());
      }
    }

    TEST_METHOD(meanFreePathsPerChannelKeepTheAlbedoOfAFlatSlab) {
      // the wavelengths' profiles differ in width and share the points of their mean profile: each is weighed over
      // its own weights' sum
      const auto lambert = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>()), 16);
      const auto scattered = renderSlabCenter(
          scatteringSlab(
              Half<Float>(), Float4(static_cast<Float>(0.04), static_cast<Float>(0.02), static_cast<Float>(0.01),
                                    Zero<Float>())
          ),
          16
      );
      Assert::AreEqual(x(lambert), x(scattered), static_cast<Float>(0.001) * x(lambert), L"red", LINE_INFO());
      Assert::AreEqual(y(lambert), y(scattered), static_cast<Float>(0.001) * y(lambert), L"green", LINE_INFO());
      Assert::AreEqual(z(lambert), z(scattered), static_cast<Float>(0.001) * z(lambert), L"blue", LINE_INFO());
    }

    TEST_METHOD(aSmallObjectKeepsItsLightWithSubsurfaceScattering) {
      // a narrow slab whose profile reaches far beyond it: evenly lit, it reflects what Lambert's diffusion does (the
      // weights' sum is that of the surface there is)
      const auto paths = Float4(static_cast<Float>(0.05), static_cast<Float>(0.05), static_cast<Float>(0.05),
                                Zero<Float>());
      const auto halfWidth = static_cast<Float>(0.05);
      const auto lambert = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>(), halfWidth), 16);
      const auto scattered = renderSlabCenter(scatteringSlab(Half<Float>(), paths, halfWidth), 16);
      Assert::IsTrue(y(scattered) > static_cast<Float>(0.5) * y(lambert), L"lit", LINE_INFO());
      Assert::IsTrue(y(scattered) <= static_cast<Float>(1.001) * y(lambert), L"no more than the light", LINE_INFO());
    }

    TEST_METHOD(noSubsurfaceSamplesGiveLambertsResult) {
      const auto paths = Float4(static_cast<Float>(0.02), static_cast<Float>(0.02), static_cast<Float>(0.02),
                                Zero<Float>());
      const auto lambert = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>()), 0);
      const auto off = renderSlabCenter(scatteringSlab(Half<Float>(), paths), 0);
      Assert::IsTrue(allTrue3(lambert == off), L"0 samples: Lambert's diffusion", LINE_INFO());
      const auto noDistance = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>()), 16);
      Assert::IsTrue(allTrue3(lambert == noDistance), L"no mean free path: Lambert's diffusion", LINE_INFO());
    }

    TEST_METHOD(subsurfaceProbeRaysStayInTheirObject) {
      // a narrow slab between two matte ones, flush with it, and a point light close to the right one's front, which
      // gets many times the slab's light: the profile reaches there, but the slab gathers its own light only
      const auto render = [](const Float meanFreePath) {
        const auto halfWidth = static_cast<Float>(0.05);
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(scatteringSlab(
            Half<Float>(), Float4(meanFreePath, meanFreePath, meanFreePath, Zero<Float>()), halfWidth
        ));
        for (const auto side : {NegativeOne<Float>(), One<Float>()}) {
          scene.getSceneObjects().push_back(panel(
              Float3(One<Float>(), Two<Float>(), One<Float>()),
              Float3(side * (One<Float>() + halfWidth), Zero<Float>(), -Two<Float>()), zeroW(One<Float4>())
          ));
        }
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(0.6), Zero<Float>(), static_cast<Float>(-0.8), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.subsurfaceSamples = 16;
        return renderWallCenter(scene, parameters, 3);
      };
      const auto lambert = render(Zero<Float>());
      const auto scattered = render(static_cast<Float>(0.1));
      Assert::IsTrue(y(lambert) > Zero<Float>(), L"lit", LINE_INFO());
      Assert::IsTrue(y(scattered) > static_cast<Float>(0.3) * y(lambert), L"its own light", LINE_INFO());
      Assert::IsTrue(y(scattered) < static_cast<Float>(1.3) * y(lambert), L"no light from the neighbours", LINE_INFO());
    }

    TEST_METHOD(aFlatSlabReflectsItsAlbedoWithARandomWalk) {
      // the walks' light is weighed over their throughputs' sum: evenly lit, the slab reflects what Lambert's diffusion
      // does, whatever the medium
      const auto lambert = renderSlabCenter(scatteringSlab(Half<Float>(), Zero<Float4>()), 16);
      for (const auto anisotropy : floatArray({0, 0.6})) {
        auto slab = scatteringSlab(
            Half<Float>(), Float4(static_cast<Float>(0.02), static_cast<Float>(0.02), static_cast<Float>(0.02),
                                  Zero<Float>())
        );
        slab->setSubsurfaceMethod(SubsurfaceMethod::RandomWalk);
        slab->setSubsurfaceAnisotropy(anisotropy);
        const auto walked = renderSlabCenter(std::move(slab), 16);
        Assert::AreEqual(x(lambert), x(walked), static_cast<Float>(0.001) * x(lambert), L"red", LINE_INFO());
        Assert::AreEqual(y(lambert), y(walked), static_cast<Float>(0.001) * y(lambert), L"green", LINE_INFO());
        Assert::AreEqual(z(lambert), z(walked), static_cast<Float>(0.001) * z(lambert), L"blue", LINE_INFO());
      }
    }

    // A thin plate in the wall's place, its front at z = -1 and 0.04 thick, under a white directional light of
    // irradiance 1 from behind (fromBehind) or from the viewer's side; the plate's center as the camera sees it
    static Float4 renderThinPlateCenter(
        const bool fromBehind, const ASizeT subsurfaceSamples,
        const std::function<void(SceneObject &)> &material = {}
    ) {
      const auto halfDepth = static_cast<Float>(0.02);
      auto plate = panel(
          Float3(Two<Float>(), Two<Float>(), halfDepth), Float3(Zero<Float>(), Zero<Float>(), -One<Float>() - halfDepth),
          Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>())
      );
      if (material) {
        material(*plate);
      }
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(std::move(plate));
      auto light = std::make_unique<LightInfo>();
      light->direction = fromBehind ? -OneZ<Float4>() : OneZ<Float4>();
      light->emittance = One<RGBS>();
      scene.getLights().push_back(std::move(light));
      RaytraceParameters parameters{};
      parameters.subsurfaceSamples = subsurfaceSamples;
      return renderWallCenter(scene, parameters, 3);
    }

    TEST_METHOD(aRandomWalkLetsLightThroughAThinPlate) {
      // lit from behind, a matte plate and the profile's (which gathers on the lit side of the surface it finds) are
      // told apart from the walk, which crosses the plate: mean free paths as long as the plate is thick
      const auto paths = Float4(static_cast<Float>(0.04), static_cast<Float>(0.04), static_cast<Float>(0.04),
                                Zero<Float>());
      const auto frontLit = renderThinPlateCenter(false, 16);
      const auto matte = renderThinPlateCenter(true, 16);
      Assert::AreEqual(Zero<Float>(), y(matte), L"a matte plate is dark from behind", LINE_INFO());
      const auto walked = renderThinPlateCenter(true, 1024, [&](SceneObject &plate) {
        plate.setSubsurfaceShader(std::make_unique<Resources::ConstMaterialShader>(paths));
        plate.setSubsurfaceMethod(SubsurfaceMethod::RandomWalk);
      });
      Assert::IsTrue(y(walked) > static_cast<Float>(0.05) * y(frontLit), L"light through the plate", LINE_INFO());
      Assert::IsTrue(y(walked) < y(frontLit), L"less than from the front", LINE_INFO());
      // and what passes isn't reflected: lit from the front, the thin plate reflects less than a thick one
      const auto reflected = renderThinPlateCenter(false, 1024, [&](SceneObject &plate) {
        plate.setSubsurfaceShader(std::make_unique<Resources::ConstMaterialShader>(paths));
        plate.setSubsurfaceMethod(SubsurfaceMethod::RandomWalk);
      });
      Assert::IsTrue(y(reflected) < static_cast<Float>(0.95) * y(frontLit), L"some of it passes", LINE_INFO());
      Assert::AreEqual(
          y(frontLit), y(reflected) + y(walked), static_cast<Float>(0.05) * y(frontLit),
          L"reflected and passed share the albedo's light", LINE_INFO()
      );
    }

    TEST_METHOD(aThinTranslucentSurfaceSendsItsShareThrough) {
      const auto translucency = Float4(static_cast<Float>(0.4), static_cast<Float>(0.4), static_cast<Float>(0.4),
                                       Zero<Float>());
      const auto translucent = [&](SceneObject &plate) {
        plate.setTranslucencyShader(std::make_unique<Resources::ConstMaterialShader>(translucency));
      };
      const auto lambert = renderThinPlateCenter(false, 0);
      Assert::IsTrue(y(lambert) > static_cast<Float>(0.1), L"lit", LINE_INFO());
      // lit from behind: the translucency's share of what a matte plate reflects of the same light
      const auto through = renderThinPlateCenter(true, 0, translucent);
      Assert::AreEqual(
          static_cast<Float>(0.4) * y(lambert), y(through), static_cast<Float>(0.01) * y(lambert), L"passed",
          LINE_INFO()
      );
      // lit from the front: the rest
      const auto reflected = renderThinPlateCenter(false, 0, translucent);
      Assert::AreEqual(
          static_cast<Float>(0.6) * y(lambert), y(reflected), static_cast<Float>(0.01) * y(lambert), L"reflected",
          LINE_INFO()
      );
    }

    TEST_METHOD(aTranslucentPlateGathersTheSkyBehindIt) {
      // under a white sky and no lights, a matte plate reflects its diffusion of the sky its diffuse rays find; a
      // translucent one the rest of its share of it and passes its share of the sky behind it, which the far side's
      // diffuse rays gather: together the same
      const auto render = [](const Float share, const ASizeT diffuseSamples) {
        const auto halfDepth = static_cast<Float>(0.02);
        auto plate = panel(
            Float3(Two<Float>(), Two<Float>(), halfDepth),
            Float3(Zero<Float>(), Zero<Float>(), -One<Float>() - halfDepth),
            Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>())
        );
        if (share > Zero<Float>()) {
          plate->setTranslucencyShader(
              std::make_unique<Resources::ConstMaterialShader>(Float4(share, share, share, Zero<Float>()))
          );
        }
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        scene.getSceneObjects().push_back(std::move(plate));
        return renderWallCenter(scene, diffuseSamples);
      };
      const auto matte = render(Zero<Float>(), 64);
      Assert::IsTrue(y(matte) > static_cast<Float>(0.1), L"lit by the sky", LINE_INFO());
      const auto translucent = render(static_cast<Float>(0.4), 64);
      Assert::AreEqual(
          y(matte), y(translucent), static_cast<Float>(0.02) * y(matte), L"both sides' sky", LINE_INFO()
      );
      // without diffuse rays neither side gathers the sky
      Assert::AreEqual(Zero<Float>(), y(render(static_cast<Float>(0.4), 0)), L"no rays, no sky", LINE_INFO());
    }

    TEST_METHOD(aGlossyTranslucentPlateIsNoBrighterThanItsWhiteSurrounding) {
      // a leaf with a sheen under an even white sky: what its gloss mirrors, its near side reflects and its far side
      // lets through is at most the sky, as the base is coupled to the gloss on both sides; and with a base that
      // takes up nothing it is all of it
      const auto render = [](const Float diffusion, const Float share, const Float roughness) {
        const auto halfDepth = static_cast<Float>(0.02);
        auto plate = panel(
            Float3(Two<Float>(), Two<Float>(), halfDepth),
            Float3(Zero<Float>(), Zero<Float>(), -One<Float>() - halfDepth),
            Float4(diffusion, diffusion, diffusion, Zero<Float>())
        );
        const auto sheen = static_cast<Float>(0.04);
        plate->setTranslucencyShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(share, share, share, Zero<Float>()))
        );
        plate->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
        plate->setSpecularShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(sheen, sheen, sheen, Zero<Float>()))
        );
        plate->setRoughnessShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(roughness, roughness, roughness, Zero<Float>()))
        );
        Scene scene{};
        setUpEmpty(scene, One<RGBS>());
        scene.getSceneObjects().push_back(std::move(plate));
        RaytraceParameters parameters{};
        parameters.diffuseSamples = 256;
        parameters.glossySamples = 64;
        return renderWallCenter(scene, parameters, 3);
      };
      for (const auto roughness : floatArray({0.1, 0.4, 0.8})) {
        for (const auto share : floatArray({0, 0.5, 0.9})) {
          const auto white = render(One<Float>(), share, roughness);
          Assert::AreEqual(One<Float>(), y(white), static_cast<Float>(0.02), L"all of the sky", LINE_INFO());
          const auto leaf = render(static_cast<Float>(0.9), share, roughness);
          Assert::IsTrue(y(leaf) < y(white), L"less than the sky", LINE_INFO());
          Assert::IsTrue(y(leaf) > static_cast<Float>(0.85), L"most of it", LINE_INFO());
        }
      }
    }

    TEST_METHOD(aSurfaceWithoutThicknessIsTranslucentToo) {
      // a disc has no far surface: its own back takes the light
      const auto render = [](const bool fromBehind, const Float share) {
        // the disc of y = 0 turned to face the camera
        auto disc = panel(
            Float3(Two<Float>(), Two<Float>(), Two<Float>()), Float3(Zero<Float>(), Zero<Float>(), -One<Float>()),
            Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>())
        );
        disc->setForm(std::make_unique<Disc>());
        disc->rotate(Float3(static_cast<Float>(90), Zero<Float>(), Zero<Float>()));
        if (share > Zero<Float>()) {
          disc->setTranslucencyShader(
              std::make_unique<Resources::ConstMaterialShader>(Float4(share, share, share, Zero<Float>()))
          );
        }
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(std::move(disc));
        auto light = std::make_unique<LightInfo>();
        light->direction = fromBehind ? -OneZ<Float4>() : OneZ<Float4>();
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        return renderWallCenter(scene, RaytraceParameters{}, 3);
      };
      const auto lambert = render(false, Zero<Float>());
      Assert::IsTrue(y(lambert) > static_cast<Float>(0.1), L"lit", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(render(true, Zero<Float>())), L"matte: dark from behind", LINE_INFO());
      Assert::AreEqual(
          Half<Float>() * y(lambert), y(render(true, Half<Float>())), static_cast<Float>(0.01) * y(lambert),
          L"half of the light passes", LINE_INFO()
      );
    }

    TEST_METHOD(objectsOfAScatteringGroupShareTheirLight) {
      // subsurfaceProbeRaysStayInTheirObject's slabs, as pieces of one medium: the narrow slab gets the light that
      // enters its brightly lit neighbour
      const auto render = [](const bool grouped) {
        const auto halfWidth = static_cast<Float>(0.05);
        const auto paths = Float4(static_cast<Float>(0.1), static_cast<Float>(0.1), static_cast<Float>(0.1),
                                  Zero<Float>());
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(scatteringSlab(Half<Float>(), paths, halfWidth));
        for (const auto side : {NegativeOne<Float>(), One<Float>()}) {
          auto neighbour = panel(
              Float3(One<Float>(), Two<Float>(), One<Float>()),
              Float3(side * (One<Float>() + halfWidth), Zero<Float>(), -Two<Float>()),
              Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>())
          );
          neighbour->setSubsurfaceShader(std::make_unique<Resources::ConstMaterialShader>(paths));
          scene.getSceneObjects().push_back(std::move(neighbour));
        }
        if (grouped) {
          auto group = std::make_shared<ObjectShader::ScatteringGroup>();
          for (const auto &object : scene.getSceneObjects()) {
            group->push_back({object.get(), Zero<UInt_32>()});
          }
          for (const auto &object : scene.getSceneObjects()) {
            object->setScatteringGroup(group);
          }
        }
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(0.6), Zero<Float>(), static_cast<Float>(-0.8), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.subsurfaceSamples = 16;
        return renderWallCenter(scene, parameters, 3);
      };
      const auto alone = render(false);
      const auto shared = render(true);
      Assert::IsTrue(y(alone) > Zero<Float>(), L"lit", LINE_INFO());
      // a quarter more (1.32 with Smits' grey paths, 6 % longer than their RGB)
      Assert::IsTrue(y(shared) > static_cast<Float>(1.2) * y(alone), L"the neighbour's light", LINE_INFO());
    }

    TEST_METHOD(aCSGOperandOfAnotherMaterialKeepsItsLight) {
      // objectsOfAScatteringGroupShareTheirLight's narrow slab and its brightly lit neighbour as one CSG form: of one
      // material the slab gets the neighbour's light, of two it doesn't (where the other material begins inside the
      // form, the medium ends)
      const auto render = [](const bool twoMaterials, const SubsurfaceMethod method) {
        const auto halfWidth = static_cast<Float>(0.05);
        const auto paths = Float4(static_cast<Float>(0.1), static_cast<Float>(0.1), static_cast<Float>(0.1),
                                  Zero<Float>());
        const auto grey = Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>());
        TransformInfo slab;
        slab.scale = Float3(halfWidth, Two<Float>(), One<Float>());
        slab.translation = Float3(Zero<Float>(), Zero<Float>(), -Two<Float>());
        TransformInfo beside;
        beside.scale = Float3(One<Float>(), Two<Float>(), One<Float>());
        beside.translation = Float3(One<Float>() + halfWidth, Zero<Float>(), -Two<Float>());
        auto neighbour = CSGOperand(std::make_unique<Box>(), beside);
        if (twoMaterials) {
          neighbour.setMaterial(One<UInt_32>());
        }
        auto object = panel(One<Float3>(), Zero<Float3>(), grey);
        object->setForm(std::make_unique<CSGNode>(
            CSGOperation::Union, CSGOperand(std::make_unique<Box>(), slab), std::move(neighbour)
        ));
        object->setSubsurfaceShader(std::make_unique<Resources::ConstMaterialShader>(paths));
        object->setSubsurfaceMethod(method);
        if (twoMaterials) {
          const auto none = Zero<Float4>();
          ObjectShader::Material other;
          other.diffusion = std::make_unique<Resources::ConstMaterialShader>(grey);
          other.reflectance = std::make_unique<Resources::ConstMaterialShader>(none);
          other.specular = std::make_unique<Resources::ConstMaterialShader>(none);
          other.roughness = std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>()));
          other.emittance = std::make_unique<Resources::ConstMaterialShader>(none);
          other.transmittance = std::make_unique<Resources::ConstMaterialShader>(none);
          other.refractionEta = std::make_unique<Resources::ConstMaterialShader>(
              RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
          );
          other.subsurface = std::make_unique<Resources::ConstMaterialShader>(paths);
          other.subsurfaceMethod = method;
          std::vector<ObjectShader::Material> operands;
          operands.push_back(std::move(other));
          object->setOperandMaterials(std::move(operands));
        }
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(std::move(object));
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(0.6), Zero<Float>(), static_cast<Float>(-0.8), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        RaytraceParameters parameters{};
        parameters.subsurfaceSamples = 16;
        return renderWallCenter(scene, parameters, 3);
      };
      for (const auto method : {SubsurfaceMethod::Profile, SubsurfaceMethod::RandomWalk}) {
        const auto one = render(false, method);
        const auto two = render(true, method);
        Assert::IsTrue(y(two) > Zero<Float>(), L"lit", LINE_INFO());
        Assert::IsTrue(y(one) > static_cast<Float>(1.3) * y(two), L"the neighbour's light", LINE_INFO());
      }
    }

    TEST_METHOD(aNewerRequestStopsACancellableRender) {
      // 512 x 512 pixels of 16 sub-samples with 64 shadow rays each take seconds; the second request comes while
      // its first tiles are traced
      const auto runs = renderTwice(512, true);
      Assert::AreEqual(size_t{1}, runs.size(), L"only the second render is delivered", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, runs[0], L"the second run", LINE_INFO());
    }

    TEST_METHOD(aNewerRequestStopsARenderThatHasBecomeSlow) {
      // the same render, not cancellable but for having taken longer than a hundredth of a second
      Scene scene{};
      Camera camera{};
      RunObserver observer{};
      auto parameters = slowRender(scene, camera, observer, 512, false);
      parameters.cancellableAfter = 0.01;
      Raytracer raytracer{};
      waitForTiles(raytracer, raytracer.trigger(parameters));
      parameters.resolution = Size2(8, 8);
      std::unique_lock lock(observer.mutex);
      const auto last = raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return !observer.runs.empty() && observer.runs.back() == last; });
      Assert::AreEqual(size_t{1}, observer.runs.size(), L"only the second render is delivered", LINE_INFO());
    }

    TEST_METHOD(aRenderAfterACancelledOneRendersTheMiddleBeforeItStops) {
      // three requests in a row, each stopping the one before it: the second renders a quarter of its tiles first
      // (the first tiles of the spiral), then stops for the third
      auto tiles = Zero<Size2>();
      const auto runs = renderTwice(512, true, true, &tiles);
      Assert::AreEqual(size_t{1}, runs.size(), L"only the last render is delivered", LINE_INFO());
      Assert::AreEqual(ASizeT{3}, runs[0], L"the third run", LINE_INFO());
      Assert::IsTrue(x(tiles) >= (y(tiles) + 3) / 4, L"at least a quarter of the second run's tiles", LINE_INFO());
      Assert::IsTrue(x(tiles) < y(tiles), L"not all of them", LINE_INFO());
    }

    TEST_METHOD(stopEndsARunningRenderAtItsNextTile) {
      // a render that isn't cancellable, 2048 x 2048 pixels (a minute): stop(), the app closing, ends it at its next
      // tile, without delivering it, where it waited for the render's end
      Scene scene{};
      Camera camera{};
      RunObserver observer{};
      const auto parameters = slowRender(scene, camera, observer, 2048, false);
      Raytracer raytracer{};
      waitForTiles(raytracer, raytracer.trigger(parameters));
      const auto start = std::chrono::steady_clock::now();
      raytracer.stop();
      const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      Assert::IsTrue(seconds < 1.0, L"stopped at once", LINE_INFO());
      std::lock_guard lock(observer.mutex);
      Assert::IsTrue(observer.runs.empty(), L"nothing delivered", LINE_INFO());
    }

    TEST_METHOD(aRenderThatIsNotCancellableFinishesBeforeTheNewerOne) {
      const auto runs = renderTwice(32, false);
      Assert::AreEqual(size_t{2}, runs.size(), L"both renders are delivered", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, runs[0], L"the first run", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, runs[1], L"the second run", LINE_INFO());
    }

    TEST_METHOD(passIndexMapNamesTheObjectThatEachPixelSees) {
      // a square of half size 0.1 on the wall's plane fills the middle of a 10 degree view from z = 3.2 (its half
      // height there is 0.37), nothing behind it: an 8 x 8 image of 2 x 2 sub-samples per pixel
      Scene scene{};
      setUpEmpty(scene);
      auto square = panel(
          Float3(static_cast<Float>(0.1), static_cast<Float>(0.1), static_cast<Float>(0.001)),
          Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), zeroW(One<Float4>())
      );
      square->setPassIndex(5);
      scene.getSceneObjects().push_back(std::move(square));
      scene.buildSceneGraph();

      constexpr auto FieldOfView = static_cast<Float>(10);
      const auto zPlanes = Float2(static_cast<Float>(0.01), static_cast<Float>(10));
      Camera camera{};
      camera.setProjection(FieldOfView, Float2(static_cast<Float>(8)), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(8, 8);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 1;
      parameters.observer = &observer;
      parameters.camera = &camera;

      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });

      const auto &map = *observer.passIndexMap;
      Assert::AreEqual(ASizeT{8}, static_cast<ASizeT>(x(map.getResolution())), L"the image's width", LINE_INFO());
      Assert::AreEqual(ASizeT{8}, static_cast<ASizeT>(y(map.getResolution())), L"the image's height", LINE_INFO());
      for (const auto column : {ASizeT{3}, ASizeT{4}}) {
        for (const auto row : {ASizeT{3}, ASizeT{4}}) {
          Assert::AreEqual(UInt_32{5}, map.at(column, row), L"the square in the middle", LINE_INFO());
        }
      }
      for (const auto corner : {ASizeT{0}, ASizeT{7}}) {
        Assert::AreEqual(UInt_32{0}, map.at(corner, ASizeT{0}), L"nothing at the bottom corners", LINE_INFO());
        Assert::AreEqual(UInt_32{0}, map.at(corner, ASizeT{7}), L"nothing at the top corners", LINE_INFO());
      }
      Assert::AreEqual(UInt_32{0}, map.at(ASizeT{8}, ASizeT{0}), L"0 outside the map", LINE_INFO());
    }

    // A glowing wall whose checkerboard has many squares per pixel: filtered, each pixel shows about
    // the squares' mean; at the rays' points, one square or the other
    TEST_METHOD(texturesAreFilteredOverThePixels) {
      HDRImage checker{Size2{2, 2}};
      checker[0] = checker[3] = zeroW(One<Float4>());
      checker[1] = checker[2] = Zero<Float4>();
      checker.buildMipLevels();
      const auto render = [&](const bool filtered, Float &spread) {
        Scene scene{};
        setUpEmpty(scene);
        auto emitter = wall();
        emitter->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setEmittanceShader(std::make_unique<HDRImageShader>(checker));
        // about 14 squares per sub-sample (the view is 3 cm wide), no whole number of them
        emitter->scaleTexture(Float2(static_cast<Float>(31170), static_cast<Float>(27330)));
        Assert::IsTrue(emitter->samplesImages(), L"the material's image", LINE_INFO());
        scene.getSceneObjects().push_back(std::move(emitter));
        Assert::IsTrue(scene.samplesImages(), L"the scene's image", LINE_INFO());
        RaytraceParameters parameters{};
        Assert::IsFalse(parameters.textureFiltering, L"off by default", LINE_INFO());
        parameters.textureFiltering = filtered;
        return renderPanelMean(scene, parameters, 16, 1, false, spread);
      };
      Float aliased{};
      (void)render(false, aliased);
      Assert::IsTrue(aliased > static_cast<Float>(0.2), L"at the rays' points", LINE_INFO());
      Float even{};
      const auto mean = render(true, even);
      Assert::IsTrue(even < static_cast<Float>(0.02), L"filtered", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x(mean), static_cast<Float>(0.01), L"the squares' mean", LINE_INFO());
    }

    // Two leaves one behind the other in the wall's place, both facing the camera: a square of half size 1 each, whose
    // cutouts repeat 6931 times along u and 7127 along v: 3 times per sub-sample in renderPanelMean's view.
    // The object is a thousandth as deep as wide (a millimetre between the leaves), which mustn't change what the rays
    // cover of them. Glowing, nothing else
    static std::unique_ptr<SceneObject> glowingLeaves(const std::shared_ptr<const CutoutMask> &mask,
                                                      const Float4 &emittance) {
      TempFile file{".obj"};
      std::ofstream{file.path} << "v -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\n"
                                  "v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\n"
                                  "vt 0 0\nvt 6931 0\nvt 6931 7127\nvt 0 7127\nvn 0 0 1\nusemtl leaf\n"
                                  "f 1/1/1 2/2/1 3/3/1 4/4/1\nf 5/1/1 6/2/1 7/3/1 8/4/1\n";
      auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      mesh->setCutout(1, mask);
      auto object = wall();
      object->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(emittance));
      object->setForm(std::move(mesh));
      // the facets' shared edge off the view's middle
      object->translate(Float3(static_cast<Float>(0.3), Zero<Float>(), Zero<Float>()));
      return object;
    }

    // A checker of 2 x 2 texels: half of a leaf is there
    static std::shared_ptr<const CutoutMask> halfThere() {
      return std::make_shared<const CutoutMask>(
          2, 2, std::vector<UInt_8>{UInt_8{255}, UInt_8{0}, UInt_8{0}, UInt_8{255}}
      );
    }

    // Leaves smaller than a pixel: filtered, each pixel shows them by the share they cover, and what lies behind them
    // by the rest; at the rays' points, a leaf or what lies behind it
    TEST_METHOD(cutoutsAreFilteredOverThePixels) {
      const auto render = [](const Float4 &emittance, const RGBS &background, const bool filtered, Float &spread) {
        Scene scene{};
        setUpEmpty(scene, background);
        scene.getSceneObjects().push_back(glowingLeaves(halfThere(), emittance));
        Assert::IsTrue(scene.samplesImages(), L"the leaves' cutouts are images", LINE_INFO());
        RaytraceParameters parameters{};
        parameters.textureFiltering = filtered;
        return renderPanelMean(scene, parameters, 16, 1, false, spread);
      };
      const auto white = zeroW(One<Float4>());
      Float spread{};
      (void)render(white, Zero<RGBS>(), false, spread);
      Assert::IsTrue(spread > static_cast<Float>(0.2), L"at the rays' points", LINE_INFO());

      // a half of the first leaf, a half of the second one through the rest, both of the same mesh
      const auto glowing = render(white, Zero<RGBS>(), true, spread);
      Assert::IsTrue(spread < static_cast<Float>(0.02), L"filtered", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75), x(glowing), static_cast<Float>(0.01), L"the leaves", LINE_INFO());
      // a quarter of the ray gets through both
      const auto behind = render(Zero<Float4>(), One<RGBS>(), true, spread);
      Assert::AreEqual(static_cast<Float>(0.25), x(behind), static_cast<Float>(0.01), L"what is behind", LINE_INFO());
      // the shares add up to the whole (white is within 0.2 % of 1 at the pixel's four hero wavelengths)
      const auto even = render(white, One<RGBS>(), true, spread);
      Assert::AreEqual(One<Float>(), x(even), static_cast<Float>(3e-3), L"as bright as what is behind", LINE_INFO());
      Assert::IsTrue(spread < static_cast<Float>(1e-3), L"everywhere", LINE_INFO());
    }

    // Each surface that a ray finds behind a leaf that covers it in part counts as a secondary ray, and an object is
    // picked where it covers half of the ray
    TEST_METHOD(raysGoOnBehindCutouts) {
      const auto render = [](const int texelsThere, ImageObserver &observer, const bool withWall = true) {
        std::vector<UInt_8> opacities(4, UInt_8{0});
        std::fill_n(opacities.begin(), texelsThere, UInt_8{255});
        Scene scene{};
        setUpEmpty(scene);
        auto leaves = glowingLeaves(std::make_shared<const CutoutMask>(2, 2, opacities), zeroW(One<Float4>()));
        leaves->setPassIndex(5);
        // in front of the wall, one leaf behind the other
        leaves->translate(Float3(Zero<Float>(), Zero<Float>(), One<Float>()));
        scene.getSceneObjects().push_back(std::move(leaves));
        if (withWall) {
          auto back = wall();
          back->setPassIndex(7);
          scene.getSceneObjects().push_back(std::move(back));
        }
        RaytraceParameters parameters{};
        parameters.textureFiltering = true;
        renderView(scene, parameters, 8, 0, observer);
      };
      ImageObserver whole{};
      render(4, whole);
      Assert::AreEqual(Zero<ASizeT>(), whole.secondaryRays, L"nothing cut out", LINE_INFO());
      Assert::AreEqual(UInt_32{5}, whole.passIndexMap->at(ASizeT{4}, ASizeT{4}), L"the leaves", LINE_INFO());
      ImageObserver open{};
      render(0, open);
      Assert::AreEqual(Zero<ASizeT>(), open.secondaryRays, L"everything cut out", LINE_INFO());
      Assert::AreEqual(UInt_32{7}, open.passIndexMap->at(ASizeT{4}, ASizeT{4}), L"the wall", LINE_INFO());
      // the second leaf and the wall, by one ray each
      ImageObserver most{};
      render(3, most);
      Assert::AreEqual(Two<ASizeT>() * most.primaryRays, most.secondaryRays, L"3 of 4 texels", LINE_INFO());
      Assert::AreEqual(UInt_32{5}, most.passIndexMap->at(ASizeT{4}, ASizeT{4}), L"the leaves", LINE_INFO());
      ImageObserver few{};
      render(1, few);
      Assert::AreEqual(Two<ASizeT>() * few.primaryRays, few.secondaryRays, L"1 of 4 texels", LINE_INFO());
      Assert::AreEqual(UInt_32{7}, few.passIndexMap->at(ASizeT{4}, ASizeT{4}), L"the wall behind", LINE_INFO());
      // most of the pixel is the background's, which no hit tells
      ImageObserver alone{};
      render(1, alone, false);
      Assert::AreEqual(Zero<UInt_32>(), alone.passIndexMap->at(ASizeT{4}, ASizeT{4}), L"the background", LINE_INFO());
    }

    // The mean of a view's pixels
    static Float4 meanOf(const HDRImage &image) {
      const auto pixels = x(image.getResolution()) * y(image.getResolution());
      auto sum = Zero<Float4>();
      for (auto i = Zero<ASizeT>(); i < pixels; ++i) {
        sum += image[i];
      }
      return sum / Float4(static_cast<Float>(pixels));
    }

    // A black fog takes the light of what lies behind it by its distance (Beer and Lambert), also along the rays that
    // go on behind leaves that cover a part of them
    TEST_METHOD(aBlackFogDimsWhatLiesBehindIt) {
      const auto render = [](const bool foggy, const bool leavesInFront, const bool denoised) {
        Scene scene{};
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), Zero<Float4>(), zeroW(One<Float4>())
        ));
        if (leavesInFront) {
          const std::vector<UInt_8> opacities{255, 0, 0, 0};
          auto leaves = glowingLeaves(std::make_shared<const CutoutMask>(2, 2, opacities), Zero<Float4>());
          leaves->translate(Float3(Zero<Float>(), Zero<Float>(), One<Float>()));
          scene.getSceneObjects().push_back(std::move(leaves));
        }
        if (foggy) {
          FogVolume smoke;
          smoke.distance = static_cast<Float>(4);
          smoke.albedo = Zero<Float4>();
          scene.setFog({{smoke}});
        }
        ImageObserver observer{};
        RaytraceParameters parameters{};
        parameters.textureFiltering = true;
        parameters.areaLightRays = 1;
        parameters.denoise = denoised;
        renderView(scene, parameters, 8, 0, observer);
        return y(meanOf(*observer.image));
      };
      // from the camera's near plane at z = 3.19 to the wall
      const auto expected = std::exp((WallZ - static_cast<Float>(3.19)) / static_cast<Float>(4));
      for (const auto leaves : {false, true}) {
        for (const auto denoised : {false, true}) {
          Assert::AreEqual(
              expected, render(true, leaves, denoised) / render(false, leaves, denoised), static_cast<Float>(0.004),
              leaves ? L"behind leaves" : L"the wall", LINE_INFO()
          );
        }
      }
    }

    // A denoised frame keeps the light that the fog scatters apart from the image and filters it on its own: the same
    // light as on top of each ray's, in the image and its spectra, with further rounds and behind leaves too
    TEST_METHOD(aDenoisedFrameKeepsTheFogsLight) {
      const auto render = [](
          const bool foggy, const bool denoised, const ASizeT superSampling, const bool leavesInFront
      ) {
        Scene scene{};
        setUpEmpty(scene, Zero<RGBS>(), RGBS(Half<Float>(), Half<Float>(), Half<Float>()));
        scene.getSceneObjects().push_back(wall());
        if (leavesInFront) {
          const std::vector<UInt_8> opacities{255, 0, 0, 0};
          auto leaves = glowingLeaves(std::make_shared<const CutoutMask>(2, 2, opacities), Zero<Float4>());
          leaves->translate(Float3(Zero<Float>(), Zero<Float>(), One<Float>()));
          scene.getSceneObjects().push_back(std::move(leaves));
        }
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Half<Float>(), Zero<Float>(), Half<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        scene.getLights().push_back(std::move(light));
        FogVolume mist;
        mist.distance = static_cast<Float>(5);
        mist.anisotropy = static_cast<Float>(0.3);
        if (foggy) {
          scene.setFog({{mist}});
        }
        ImageObserver observer{};
        RaytraceParameters parameters{};
        parameters.textureFiltering = true;
        parameters.areaLightRays = 1;
        parameters.fogSamples = 16;
        parameters.denoise = denoised;
        parameters.spectralOutput = true;
        parameters.adaptiveRounds = 2;
        parameters.adaptiveThreshold = static_cast<Float>(0.00001);
        renderView(scene, parameters, 16, superSampling, observer);
        return std::pair(meanOf(*observer.image), meanOf(*observer.spectralImage->colours()));
      };
      const auto tolerance = static_cast<Float>(0.01);
      for (const auto superSampling : {ASizeT{0}, ASizeT{1}}) {
        for (const auto leaves : {false, true}) {
          // per the same without fog: a denoised pixel's wavelengths, dithered over its neighbours', and an
          // undenoised one's are different quadratures of D65's spectrum, a percent apart
          const auto [clearTogether, clearTogetherSpectra] = render(false, false, superSampling, leaves);
          const auto [clearApart, clearApartSpectra] = render(false, true, superSampling, leaves);
          const auto [together, togetherSpectra] = render(true, false, superSampling, leaves);
          const auto [apart, apartSpectra] = render(true, true, superSampling, leaves);
          const auto one = OneW<Float4>();
          const auto shareTogether = zeroW(together / (clearTogether + one));
          const auto shareApart = zeroW(apart / (clearApart + one));
          Assert::IsTrue(y(shareTogether) > static_cast<Float>(0.05), L"there is light", LINE_INFO());
          Assert::IsTrue(
              allTrue(abs(shareTogether - shareApart) <= Float4(tolerance * y(shareTogether))),
              (std::to_wstring(y(shareTogether)) + L" and " + std::to_wstring(y(shareApart))).c_str(), LINE_INFO()
          );
          Assert::AreEqual(
              y(togetherSpectra) / y(clearTogetherSpectra), y(apartSpectra) / y(clearApartSpectra),
              tolerance * y(shareTogether), L"the spectra's", LINE_INFO()
          );
        }
      }
    }

    // The air of a sky before a black wall, in a scene whose unit is a long way: its light, less of it where a roof
    // covers a half of the way, none under a roof and none a room's size away
    TEST_METHOD(theSkysAirShowsBeforeFarSurfaces) {
      const auto render = [](const double unitsPerMeter, const double roof) {
        Scene scene{};
        scene.setBackgroundShader(std::make_unique<SkyShader>(
            static_cast<Float>(0.6), Half<Float>(), static_cast<Float>(3), zeroW(Float4(static_cast<Float>(0.2))),
            One<Float>()
        ));
        auto surroundings = scene.getHeatSurroundings();
        surroundings.unitsPerMeter = static_cast<Float>(unitsPerMeter);
        scene.setHeatSurroundings(surroundings);
        scene.getSceneObjects().push_back(panel(
            Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.001)),
            Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>()), Zero<Float4>()
        ));
        if (roof > 0.0) {
          scene.getSceneObjects().push_back(panel(
              Float3(Two<Float>(), static_cast<Float>(0.01), static_cast<Float>(0.5 * roof)),
              Float3(Zero<Float>(), One<Float>(), static_cast<Float>(0.5 * roof - 1.0)), Zero<Float4>()
          ));
        }
        RaytraceParameters parameters{};
        parameters.glossySamples = 0;
        parameters.diffuseSamples = 0;
        return y(renderWallCenter(scene, parameters, 7));
      };
      const auto open = render(0.004, 0.0);
      Assert::IsTrue(open > static_cast<Float>(0.005), L"800 m of air", LINE_INFO());
      Assert::AreEqual(
          Half<Float>() * open, render(0.004, 2.1), static_cast<Float>(0.15) * open, L"a half in the shade", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), render(0.004, 6.0), L"a tunnel", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), render(1.0, 0.0), L"a room", LINE_INFO());
      Assert::IsTrue(render(0.0002, 0.0) > static_cast<Float>(5) * open, L"16 km of air", LINE_INFO());
    }

    // What lies nearer hides what is behind it, whatever they are: fog on the ground under a closed cover of clouds
    // doesn't show from above them, before a surface and before the background's ground, and hides them from below
    TEST_METHOD(fogAndCloudsLieInTheirOrder) {
      const auto render = [](const bool fromAbove, const bool foggy, const bool surface) {
        sky::CloudLayerParameters cover;
        cover.kind = sky::CloudKind::Stratocumulus;
        cover.cover = One<Float>();
        cover.height = static_cast<Float>(1000);
        cover.thickness = static_cast<Float>(800);
        cover.distance = static_cast<Float>(15);
        const auto noises = std::make_shared<const sky::CloudNoises>(One<UInt_32>());
        Scene scene{};
        auto surroundings = scene.getHeatSurroundings();
        // (a unit is a kilometre)
        surroundings.unitsPerMeter = static_cast<Float>(0.001);
        scene.setHeatSurroundings(surroundings);
        scene.setBackgroundShader(std::make_unique<CloudedSkyShader>(
            std::make_unique<const SkyShader>(
                static_cast<Float>(0.6), Half<Float>(), static_cast<Float>(3), zeroW(Float4(static_cast<Float>(0.2))),
                One<Float>()
            ),
            std::vector{std::make_shared<const sky::CloudLayer>(cover, noises)}, surroundings.unitsPerMeter
        ));
        if (surface) {
          scene.getSceneObjects().push_back(panel(
              Float3(static_cast<Float>(100), static_cast<Float>(0.001), static_cast<Float>(100)),
              Float3(Zero<Float>(), static_cast<Float>(fromAbove ? 0.01 : 3.0), Zero<Float>()), Zero<Float4>()
          ));
        }
        if (foggy) {
          // red light of the ambient alone, dense, and thin above the first 100 m
          scene.setAmbientLight(RGBS(static_cast<Float>(3), Zero<Float>(), Zero<Float>()));
          FogVolume mist;
          mist.distance = static_cast<Float>(0.02);
          mist.falloffHeight = static_cast<Float>(0.03);
          scene.setFog({{mist}});
        }
        // straight down from 3 km, or straight up out of the fog: the camera's axes in the world as the rows
        const auto side = fromAbove ? One<Float>() : NegativeOne<Float>();
        const auto height = static_cast<Float>(fromAbove ? 3.0 : 0.02);
        Camera camera{};
        camera.setViewMatrix(MFloat4x4(
            OneX<Float4>(), OneZ<Float4>() * Float4(-side), Float4(Zero<Float>(), side, Zero<Float>(), -side * height),
            OneW<Float4>()
        ));
        RaytraceParameters parameters{};
        parameters.glossySamples = 0;
        parameters.diffuseSamples = 0;
        return renderCenter(scene, camera, parameters, 7);
      };
      for (const auto surface : {false, true}) {
        const auto clear = render(true, false, surface);
        const auto foggy = render(true, true, surface);
        Assert::IsTrue(y(clear) > static_cast<Float>(0.05), L"the clouds", LINE_INFO());
        Assert::IsTrue(
            allTrue(abs(foggy - clear) < Float4(static_cast<Float>(0.03) * y(clear))),
            (L"they hide the fog: " + std::to_wstring(x(foggy)) + L" " + std::to_wstring(y(foggy)) + L" for "
             + std::to_wstring(x(clear)) + L" " + std::to_wstring(y(clear))).c_str(),
            LINE_INFO()
        );
        const auto below = render(false, true, surface);
        Assert::IsTrue(x(below) > static_cast<Float>(5) * max(y(below), z(below)), L"it hides them", LINE_INFO());
      }
    }

    // The tiles that a UI shows while a denoised frame is still being traced have the fog's light, as those of a frame
    // that isn't denoised: not the fog's shade alone until the denoiser is through
    TEST_METHOD(theTilesOfARunningFrameHaveTheFogsLight) {
      // the mean of the first tile of the spiral in a render that is stopped after a few tiles
      const auto stopped = [](const bool denoised) {
        Scene scene{};
        Camera camera{};
        RunObserver observer{};
        auto parameters = slowRender(scene, camera, observer, 2048, false);
        scene.getSceneObjects().clear();
        scene.buildSceneGraph();
        FogVolume mist;
        mist.distance = static_cast<Float>(5);
        scene.setFog({{mist}});
        parameters.fogSamples = 64;
        parameters.denoise = denoised;
        Raytracer raytracer{};
        const auto progress = waitForTiles(raytracer, raytracer.trigger(parameters));
        const auto &tiles = progress->tiles();
        const auto tile = tiles.spiralTile(0);
        // (on a busy machine, other threads' tiles may be done before the first)
        while (progress->tileRenders(tile) == 0) {
          std::this_thread::yield();
        }
        raytracer.stop();
        Assert::IsTrue(progress->tilesRendered() < static_cast<ASizeT>(tiles.count()), L"on its way", LINE_INFO());
        const auto start = tiles.startOf(tile);
        const auto extent = tiles.extentOf(start);
        auto sum = Zero<Float4>();
        for (auto row = y(start); row < y(start) + y(extent); ++row) {
          for (auto column = x(start); column < x(start) + x(extent); ++column) {
            sum += Float4(progress->image()->getData() + row * parameters.resolution[0] + column);
          }
        }
        return rgbSum(sum) / static_cast<Float>(x(extent) * y(extent));
      };
      const auto together = stopped(false);
      const auto apart = stopped(true);
      Assert::IsTrue(together > static_cast<Float>(0.01), L"there is light", LINE_INFO());
      Assert::AreEqual(together, apart, static_cast<Float>(0.03) * together, L"the fog's light", LINE_INFO());
    }

    TEST_METHOD(onlyScenesWithImagesAreFiltered) {
      Scene scene{};
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(wall());
      Assert::IsFalse(scene.samplesImages(), L"constant channels", LINE_INFO());
      HDRImage image{};
      scene.setBackgroundShader(std::make_unique<EnvironmentShader>(image));
      Assert::IsTrue(scene.samplesImages(), L"the background's image", LINE_INFO());
    }

    // A background that shows another one's light, but doesn't tell of its stars
    struct UntoldStars final : SceneShader::BackgroundShader {
      SpaceShader stars;

      explicit UntoldStars(const sky::PlacedStars &placed) noexcept : stars(sky::Heavens(placed)) {}

      spectral::Spectrum sample(const SceneShader &sceneShader, const BackgroundQuery &query) const noexcept override {
        return stars.sample(sceneShader, query);
      }

      [[nodiscard]] bool samplesImage() const noexcept override { return true; }
    };

    // The luminances of a 64 x 64 preview of 20 degrees towards -z
    [[nodiscard]] static std::vector<Float> previewLuminances(
        Scene &scene, const bool denoised, const std::shared_ptr<const spectral::SensorResponse> &sensor = nullptr
    ) {
      scene.buildSceneGraph();
      constexpr auto FieldOfView = static_cast<Float>(20);
      constexpr auto Resolution = ASizeT{64};
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(FieldOfView, Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));
      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 6;
      parameters.areaLightRays = 1;
      parameters.denoise = denoised;
      parameters.textureFiltering = true;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(Resolution, Resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = FieldOfView;
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 0;
      parameters.sensor = sensor;
      parameters.observer = &observer;
      parameters.camera = &camera;
      Raytracer raytracer{};
      std::unique_lock lock(observer.mutex);
      raytracer.trigger(parameters);
      observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
      std::vector<Float> luminances;
      for (auto pixel = Zero<ASizeT>(); pixel < Resolution * Resolution; ++pixel) {
        luminances.push_back(y(xyzOf(Float4(observer.image->getData() + pixel))));
      }
      return luminances;
    }

    // Its luminances through a clear pane, stars behind it
    [[nodiscard]] static std::vector<Float> starsBehindAPane(const bool told, const bool denoised) {
      Scene scene{};
      setUpEmpty(scene);
      auto pane = std::make_unique<SceneObject>("pane");
      pane->setForm(std::make_unique<Box>());
      pane->scale(Float3(Two<Float>(), Two<Float>(), static_cast<Float>(0.01)));
      pane->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
      pane->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
      pane->setTransmittanceShader(
          std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
      );
      pane->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
          RefractionIndices::refractionEta(RefractionIndices::Vacuum, static_cast<Float>(1.5))
      ));
      scene.getSceneObjects().push_back(std::move(pane));
      const sky::PlacedStars stars(
          std::make_shared<const sky::StarField>(4, Zero<Float>()), Identity<MFloat4x4>(), static_cast<Float>(1e6)
      );
      if (told) {
        scene.setBackgroundShader(std::make_unique<SpaceShader>(sky::Heavens(stars)));
      } else {
        scene.setBackgroundShader(std::make_unique<UntoldStars>(stars));
      }
      return previewLuminances(scene, denoised);
    }

    TEST_METHOD(starsBehindGlassStayInADenoisedPreview) {
      // the pane's guides are the same at every pixel, so a star was the bright outlier that the denoiser spreads
      const auto plain = starsBehindAPane(true, false);
      const auto kept = starsBehindAPane(true, true);
      const auto spread = starsBehindAPane(false, true);
      const auto star = static_cast<ASizeT>(std::ranges::max_element(plain) - plain.begin());
      Assert::IsTrue(plain[star] > static_cast<Float>(0.05), L"a star in the view", LINE_INFO());
      Assert::IsTrue(kept[star] > static_cast<Float>(0.8) * plain[star], L"it stays", LINE_INFO());
      Assert::IsTrue(spread[star] < Half<Float>() * plain[star], L"spread where untold", LINE_INFO());
    }

    TEST_METHOD(aMirroredSunStaysInADenoisedPreview) {
      // the sun in a mirror (and as the thermal camera sees it), smaller than a pixel: one ray meets it, thousands of
      // times as bright as the sky beside it, and the denoiser made a blot of a hundred white pixels of that
      const auto thermal = spectral::builtInSensor(spectral::Sensor::Thermal);
      for (const auto &sensor : {std::shared_ptr<const spectral::SensorResponse>(), thermal}) {
        const auto brightPixels = [&sensor](const bool denoised) {
          Scene scene{};
          if (sensor) {
            setUpHeat(scene);
          } else {
            setUpEmpty(scene, Half<RGBS>());
          }
          auto mirror = wall();
          mirror->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
          mirror->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          mirror->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
          mirror->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
          if (sensor) {
            heat(*mirror, {Zero<Float>(), One<Float>(), Zero<Float>()}, AirTemperature);
          }
          scene.getSceneObjects().push_back(std::move(mirror));
          auto sun = flatSun();
          // the middle of a pixel beside the view's
          const auto aside = std::tan(Pi<Float>() / static_cast<Float>(18)) / static_cast<Float>(64);
          sun->direction = normalize3(Float4(aside, aside, One<Float>(), Zero<Float>()));
          sun->setAngularRadius(static_cast<Float>(0.0035));
          sun->showsDisc = true;
          scene.getLights().push_back(std::move(sun));
          const auto luminances = previewLuminances(scene, denoised, sensor);
          const auto sky = luminances.front();
          return std::ranges::count_if(luminances, [sky](const Float l) { return l > Two<Float>() * sky; });
        };
        const auto name = sensor ? L"heat" : L"light";
        const auto plain = brightPixels(false);
        Assert::IsTrue(plain > 0 && plain <= 4, name, LINE_INFO());
        Assert::AreEqual(plain, brightPixels(true), name, LINE_INFO());
      }
    }

    // The diameter in pixels of the blur that a lens of the blades gives the edge of a glowing panel, which covers
    // the left half of the view: an image of 256 pixels over 20 degrees from (0, 0, 3.2), the lens focused at the
    // focus distance, the panel at the depth. The blurred edge across the image is the share of the opening's area
    // that lies on one side of a line (its shape as the points of a fine grid): the diameter that fits the image's
    // columns best. expected: what the thin lens formula gives
    static double blurOfAnEdge(
        const UInt_32 blades, const double focusDistance, const double depth, const double fNumber, double &expected
    ) {
      constexpr auto Resolution = ASizeT{256};
      constexpr auto FieldOfView = 20.0;
      constexpr auto SensorWidth = 0.036;
      Scene scene;
      setUpEmpty(scene);
      scene.getSceneObjects().push_back(panel(
          Float3(static_cast<Float>(4), static_cast<Float>(8), static_cast<Float>(0.001)),
          Float3(static_cast<Float>(-4), Zero<Float>(), static_cast<Float>(3.2 - depth - 0.001)), Zero<Float4>(),
          zeroW(One<Float4>())
      ));
      scene.buildSceneGraph();
      const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
      Camera camera{};
      camera.setProjection(static_cast<Float>(FieldOfView), Two<Float2>(), zPlanes);
      camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

      ImageObserver observer{};
      RaytraceParameters parameters{};
      parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
      parameters.maxTraceDepth = 4;
      parameters.sceneShader = &scene;
      parameters.cullingOrientation = -1;
      parameters.resolution = Size2(Resolution, Resolution);
      parameters.perspectiveZPlanes = zPlanes;
      parameters.perspectiveFOV = static_cast<Float>(FieldOfView);
      parameters.samplingFactor = One<Float>();
      parameters.superSamplingFactor = 3;
      parameters.lens.fNumber = static_cast<Float>(fNumber);
      parameters.lens.focusDistance = static_cast<Float>(focusDistance);
      parameters.lens.sensorWidth = static_cast<Float>(SensorWidth);
      parameters.lens.blades = blades;
      parameters.observer = &observer;
      parameters.camera = &camera;
      Raytracer raytracer{};
      {
        std::unique_lock lock(observer.mutex);
        raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
      }

      // the thin lens formula: the sensor behind the lens where the image is as wide as it, the focal length that
      // focuses the focus distance there, the opening by the f-number, and the circle of confusion on the sensor
      const auto sensorDistance = 0.5 * SensorWidth / std::tan(0.5 * FieldOfView * 3.14159265358979 / 180.0);
      const auto focalLength = sensorDistance * focusDistance / (sensorDistance + focusDistance);
      const auto opening = focalLength / fNumber;
      expected = opening * focalLength * std::abs(depth - focusDistance) / (depth * (focusDistance - focalLength))
          / SensorWidth * static_cast<double>(Resolution);

      // the columns' means
      auto columns = std::vector<double>(Resolution);
      for (auto row = Zero<ASizeT>(); row < Resolution; ++row) {
        for (auto column = Zero<ASizeT>(); column < Resolution; ++column) {
          columns[column] += static_cast<double>(y(Float4(observer.image->getData() + row * Resolution + column)))
              / static_cast<double>(Resolution);
        }
      }
      const auto bright = std::max(columns.front(), columns.back());
      Assert::IsTrue(bright > 0.5, L"the panel shows", LINE_INFO());
      Assert::IsTrue(std::min(columns.front(), columns.back()) < 1e-3, L"the other side is dark", LINE_INFO());

      // the opening's points along x, sorted: the share left of a line is a count
      const auto shape = shading::ApertureShape(blades);
      constexpr auto Grid = 400;
      auto along = std::vector<double>();
      along.reserve(Grid * Grid);
      for (auto i = 0; i < Grid; ++i) {
        for (auto j = 0; j < Grid; ++j) {
          along.push_back(static_cast<double>(x(shape.point(Float4(
              (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(Grid),
              (static_cast<Float>(j) + Half<Float>()) / static_cast<Float>(Grid), Zero<Float>(), Zero<Float>()
          )))));
        }
      }
      std::ranges::sort(along);
      const auto shareLeftOf = [&](const double line) {
        return static_cast<double>(std::ranges::lower_bound(along, line) - along.begin())
            / static_cast<double>(along.size());
      };
      const auto errorOf = [&](const double diameter) {
        auto error = 0.0;
        for (auto column = Zero<ASizeT>(); column < Resolution; ++column) {
          const auto offset = static_cast<double>(column) + 0.5 - 0.5 * static_cast<double>(Resolution);
          const auto share = shareLeftOf(2.0 * offset / diameter);
          const auto model = bright * (columns.front() > columns.back() ? 1.0 - share : share);
          error += (columns[column] - model) * (columns[column] - model);
        }
        return error;
      };
      auto best = 1.0;
      auto least = std::numeric_limits<double>::max();
      for (auto diameter = 1.0; diameter < 200.0; diameter += 0.05) {
        if (const auto error = errorOf(diameter); error < least) {
          least = error;
          best = diameter;
        }
      }
      return best;
    }

    TEST_METHOD(aPointOutOfFocusBlursToTheThinLensFormulasDiameter) {
      struct Case {
        UInt_32 blades;
        double focusDistance;
        double depth;
        double fNumber;
      };
      // behind the focus and before it, a round opening and the blades' polygons (an even number of them: the
      // blur of what lies behind the focus is the opening upside down)
      for (const auto &[blades, focusDistance, depth, fNumber] :
           {Case{0u, 2.0, 4.0, 0.3}, Case{0u, 4.0, 2.0, 0.6}, Case{6u, 2.0, 4.0, 0.3}, Case{4u, 3.0, 5.0, 0.2},
            Case{8u, 4.0, 2.5, 0.5}}) {
        auto expected = 0.0;
        const auto blur = blurOfAnEdge(blades, focusDistance, depth, fNumber, expected);
        Logger::WriteMessage(
            (L"blades " + std::to_wstring(blades) + L": blur " + std::to_wstring(blur) + L" pixels, the formula's "
             + std::to_wstring(expected) + L"\n")
                .c_str()
        );
        Assert::IsTrue(expected > 10.0, L"a blur of many pixels", LINE_INFO());
        Assert::AreEqual(expected, blur, 0.02 * expected, L"within 2 %", LINE_INFO());
      }
    }

    TEST_METHOD(aLensKeepsWhatIsInFocusSharp) {
      // the panel's edge in the plane in focus: as sharp as the pinhole's
      auto expected = 0.0;
      Assert::IsTrue(blurOfAnEdge(0u, 2.0, 2.0, 0.3, expected) < 1.5, L"sharp", LINE_INFO());
      Assert::AreEqual(0.0, expected, 1e-9, L"no blur by the formula", LINE_INFO());
    }
    // What a camera of 256 pixels over 20 degrees from (0, 0, 3.2) sees of a glowing panel over the left half of its
    // view, 2 away (pass index 5), with the parameters as they are changed
    struct PanelView {
      static constexpr auto Resolution = ASizeT{256};
      std::vector<Float4, AlignedAllocator<Float4>> pixels;
      std::vector<UInt_32> passIndices;

      template <typename Change> explicit PanelView(const Change &change) {
        Scene scene;
        setUpEmpty(scene);
        scene.getSceneObjects().push_back(panel(
            Float3(static_cast<Float>(4), static_cast<Float>(8), static_cast<Float>(0.001)),
            Float3(static_cast<Float>(-4), Zero<Float>(), static_cast<Float>(3.2 - 2.0 - 0.001)), Zero<Float4>(),
            zeroW(One<Float4>())
        ));
        scene.getSceneObjects().back()->setPassIndex(5);
        scene.buildSceneGraph();
        const auto zPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
        Camera camera{};
        camera.setProjection(static_cast<Float>(20), Two<Float2>(), zPlanes);
        camera.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));

        ImageObserver observer{};
        RaytraceParameters parameters{};
        parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
        parameters.maxTraceDepth = 4;
        parameters.sceneShader = &scene;
        parameters.cullingOrientation = -1;
        parameters.resolution = Size2(Resolution, Resolution);
        parameters.perspectiveZPlanes = zPlanes;
        parameters.perspectiveFOV = static_cast<Float>(20);
        parameters.samplingFactor = One<Float>();
        parameters.observer = &observer;
        parameters.camera = &camera;
        change(parameters);
        Raytracer raytracer{};
        std::unique_lock lock(observer.mutex);
        raytracer.trigger(parameters);
        observer.rendered.wait(lock, [&] { return observer.image != nullptr; });
        pixels.assign(observer.image->getData(), observer.image->getData() + Resolution * Resolution);
        for (auto row = Zero<ASizeT>(); row < Resolution; ++row) {
          for (auto column = Zero<ASizeT>(); column < Resolution; ++column) {
            passIndices.push_back(observer.passIndexMap->at(column, row));
          }
        }
      }

      // The mean of a column's luminance, so many columns right of the panel's edge
      [[nodiscard]] double beside(const int columns) const {
        auto sum = 0.0;
        const auto column = static_cast<ASizeT>(static_cast<int>(Resolution / 2) + columns);
        for (auto row = Zero<ASizeT>(); row < Resolution; ++row) {
          sum += static_cast<double>(y(pixels[row * Resolution + column]));
        }
        return sum / static_cast<double>(Resolution);
      }

      [[nodiscard]] double light() const {
        auto sum = 0.0;
        for (const auto &pixel : pixels) {
          sum += static_cast<double>(y(pixel));
        }
        return sum;
      }

      // How far that column's pixels lie from its mean: its rows show the same, so its noise
      [[nodiscard]] double noiseBeside(const int columns) const {
        const auto mean = beside(columns);
        auto sum = 0.0;
        const auto column = static_cast<ASizeT>(static_cast<int>(Resolution / 2) + columns);
        for (auto row = Zero<ASizeT>(); row < Resolution; ++row) {
          const auto off = static_cast<double>(y(pixels[row * Resolution + column])) - mean;
          sum += off * off;
        }
        return std::sqrt(sum / static_cast<double>(Resolution));
      }
    };

    // A lens far open, focused 2 before the panel: the edge blurs over some 60 pixels
    static void openLens(RaytraceParameters &parameters) {
      parameters.lens.fNumber = static_cast<Float>(0.3);
      parameters.lens.focusDistance = static_cast<Float>(4);
      parameters.lens.sensorWidth = static_cast<Float>(0.036);
      parameters.lens.blades = 6;
    }

    // Outlines and picking go by the pinhole's ray through each pixel's middle, whatever the lens blurs
    TEST_METHOD(aLensLeavesThePassIndexMapThePinholes) {
      const auto pinhole = PanelView([](RaytraceParameters &parameters) { parameters.superSamplingFactor = 3; });
      for (const auto superSampling : {ASizeT{3}, ASizeT{0}}) {
        const auto lens = PanelView([superSampling](RaytraceParameters &parameters) {
          parameters.superSamplingFactor = superSampling;
          parameters.dofPrimaryRays = 8;
          openLens(parameters);
        });
        Assert::IsTrue(lens.beside(10) > 0.1 && lens.beside(-10) < 0.9, L"the edge is blurred", LINE_INFO());
        Assert::IsTrue(lens.passIndices == pinhole.passIndices, L"the pinhole's objects", LINE_INFO());
        Assert::AreEqual(UInt_32{5}, lens.passIndices[PanelView::Resolution * 100 + 100], L"the panel", LINE_INFO());
        Assert::AreEqual(UInt_32{0}, lens.passIndices[PanelView::Resolution * 100 + 156], L"nothing", LINE_INFO());
      }
    }

    // A preview takes as many primary rays as the setting allows, by the blur: none, and it is the pinhole's image
    TEST_METHOD(withoutDofPrimaryRaysTheImageIsThePinholes) {
      const auto pinhole = PanelView([](RaytraceParameters &) {});
      const auto without = PanelView([](RaytraceParameters &parameters) {
        parameters.dofPrimaryRays = 0;
        openLens(parameters);
      });
      Assert::AreEqual(
          0, std::memcmp(pinhole.pixels.data(), without.pixels.data(), pinhole.pixels.size() * sizeof(Float4)),
          L"the same bytes", LINE_INFO()
      );
      const auto blurred = PanelView([](RaytraceParameters &parameters) {
        parameters.dofPrimaryRays = 8;
        openLens(parameters);
      });
      Assert::IsTrue(pinhole.beside(10) < 1e-3, L"the pinhole's edge is sharp", LINE_INFO());
      // (30 pixels of blur to each side: a third of the way, about a sixth of the light)
      Assert::AreEqual(0.17, blurred.beside(10), 0.1, L"the lens's is not", LINE_INFO());
      Assert::AreEqual(pinhole.light(), blurred.light(), pinhole.light() * 0.02, L"the same light", LINE_INFO());
    }

    // The sub-samples are the anti-aliasing, the blur's primary rays a setting of their own, in a full render as in a
    // preview: more of them take the blur's noise, none make the image the pinhole's
    TEST_METHOD(aFullRendersBlurTakesItsPrimaryRaysToo) {
      const auto rendered = [](const ASizeT dofPrimaryRays, const bool lens) {
        return PanelView([dofPrimaryRays, lens](RaytraceParameters &parameters) {
          parameters.superSamplingFactor = 2;
          parameters.dofPrimaryRays = dofPrimaryRays;
          if (lens) {
            openLens(parameters);
          }
        });
      };
      const auto pinhole = rendered(1, false);
      const auto without = rendered(0, true);
      Assert::AreEqual(
          0, std::memcmp(pinhole.pixels.data(), without.pixels.data(), pinhole.pixels.size() * sizeof(Float4)),
          L"none: the pinhole's bytes", LINE_INFO()
      );
      const auto few = rendered(1, true);
      const auto many = rendered(64, true);
      Assert::AreEqual(few.light(), many.light(), few.light() * 0.02, L"the same light", LINE_INFO());
      Assert::AreEqual(few.beside(10), many.beside(10), 0.03, L"the same blur", LINE_INFO());
      Assert::IsTrue(few.noiseBeside(10) > 0.01, L"a round over the sub-samples leaves noise", LINE_INFO());
      Assert::IsTrue(many.noiseBeside(10) < 0.7 * few.noiseBeside(10), L"more rays take it", LINE_INFO());
    }

    // The opening's edge bends the light: what is far brighter than the rest of the image spreads a little of it,
    // and the image keeps its light
    TEST_METHOD(theOpeningsEdgeSpreadsTheLightOfWhatIsBright) {
      const auto stopped = [](const bool diffracts) {
        return [diffracts](RaytraceParameters &parameters) {
          parameters.superSamplingFactor = 3;
          parameters.lens.fNumber = static_cast<Float>(8);
          parameters.lens.focusDistance = static_cast<Float>(2);
          parameters.lens.sensorWidth = static_cast<Float>(0.036);
          parameters.lens.diffracts = diffracts;
        };
      };
      const auto plain = PanelView(stopped(false));
      const auto bent = PanelView(stopped(true));
      Assert::IsTrue(plain.beside(2) < 1e-6, L"dark beside the panel", LINE_INFO());
      Assert::IsTrue(bent.beside(2) > 1e-4 && bent.beside(2) < 1e-2, L"a little light there", LINE_INFO());
      Assert::IsTrue(bent.beside(-2) < plain.beside(-2), L"taken from the panel", LINE_INFO());
      Assert::AreEqual(plain.light(), bent.light(), plain.light() * 1e-3, L"the image's light", LINE_INFO());
    }
  };
}
