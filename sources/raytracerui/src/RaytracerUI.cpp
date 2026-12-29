#include "RaytracerUI.h"
#include "stdafx.h"

#include "image_file_format.h"
#include "preview_resolution.h"
#include "save_image_file.h"

#include <logging.h>
#include <raytracing/shading/color/automatic_gain.h>
#include <raytracing/shading/color/automatic_span.h>
#include <raytracing/shading/color/show_signal.h>
#include <raytracing/shading/color/show_temperatures.h>
#include <raytracing/shading/device/device_image.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>

#include <cmath>
#include <string>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    namespace
    {
        // A full render's photons per one of a preview's (RaytraceBaseParameters::causticPhotons): it is larger and
        // isn't denoised, and its caustics get sharper. 8 took up to a tenth more time for hardly less noise
        constexpr ASizeT FullRenderPhotons = 4;
    }

    RaytracerUI::RaytracerUI(
        Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize
    ) noexcept
        : parameters(parameters), screenSize(One<Size2>()), fastPreviewSize(fastPreviewSize), disableFastPreview(),
          frameCount(), raytracer(&raytracer)
    {
        this->parameters.observer = this;
        // every render keeps its spectra, so that the spectral image display mode shows them without another render
        this->parameters.spectralOutput = true;
        // the maps as measured: the one a display mode shows is scaled then (shownOutputOf)
        this->parameters.rawMaps = true;
    }

    RaytracerUI::~RaytracerUI() = default;

    void RaytracerUI::reshape(const Size2& newSize)
    {
        Log.info([w = x(newSize), h = y(newSize)]
        {
            return "Resizing output to " + std::to_string(w) + "x" + std::to_string(h);
        });
        screenSize = newSize;
        parameters.camera->setProjection(
            parameters.perspectiveFOV, convert<Float2>(newSize), parameters.perspectiveZPlanes
        );
        // the scene stays: the render keeps the irradiance records
        triggerCameraPreview();
    }

    void RaytracerUI::triggerRaytracing(const bool fastPreview)
    {
        const auto clampedScreenSize = max(screenSize, One<Size2>());
        if (fastPreview && !disableFastPreview)
        {
            parameters.resolution = previewResolution(clampedScreenSize, fastPreviewSize);
        }
        else
        {
            parameters.resolution = clampedScreenSize;
        }

        // a render whose kind was slow lately shows its tiles while it runs, and a newer request stops it: the view
        // doesn't wait for an image nobody looks at any more. Quick renders finish and show, so that the view follows
        // a camera move
        parameters.cancellable = renderDurations.expectsSlowRender(!fastPreview);
        // one that turns out slow is stopped as well (the first one with millions of photons)
        parameters.cancellableAfter = RenderDurations::SlowRenderSeconds;
        // while the camera moves (requests in a row), each preview shows the middle of the view before the next one
        // stops it; a full render stops at once
        parameters.centerFirst = fastPreview;
        if (fastPreview)
        {
            lastRunId = raytracer->trigger(parameters);
        }
        else
        {
            auto fullRender = parameters;
            fullRender.superSamplingFactor = max(parameters.superSamplingFactor, fullRenderSuperSamplingFactor);
            fullRender.denoise = fullRenderDenoise;
            // every hit's area lights take all their shadow rays
            fullRender.areaLightFirstRays = Zero<ASizeT>();
            // and its caustics more photons
            fullRender.causticPhotons = parameters.causticPhotons * FullRenderPhotons;
            lastRunId = raytracer->trigger(fullRender);
            lastFullRenderRunId = lastRunId;
            fullRenderRunIds.push_back(lastRunId);
        }
    }

    void RaytracerUI::triggerCameraPreview()
    {
        parameters.keepIrradianceRecords = keepIrradianceRecords;
        triggerRaytracing(true);
        parameters.keepIrradianceRecords = false;
    }

    void RaytracerUI::setKeepIrradianceRecords(const bool value) noexcept
    {
        keepIrradianceRecords = value;
    }

    void RaytracerUI::setCameraMoves(const ASizeT count) noexcept
    {
        cameraMoves = count;
    }

    void RaytracerUI::setExposure(const Float stops) noexcept
    {
        exposure = stops;
    }

    void RaytracerUI::setSensor(std::shared_ptr<const spectral::SensorResponse> sensor) noexcept
    {
        parameters.sensor = std::move(sensor);
        // (its images have another brightness)
        shownGain.reset();
        shownTemperatures.reset();
    }

    void RaytracerUI::setSensorDisplay(
        const color::Palette paletteIn, const bool automaticGainIn,
        const std::optional<color::TemperatureSpan>& temperatures
    ) noexcept
    {
        palette = paletteIn;
        automaticGain = automaticGainIn;
        temperatureSpan = temperatures;
        // (a running render's tiles take the image's own anew)
        shownTemperatures.reset();
    }

    void RaytracerUI::setDeviceLook(const std::optional<DeviceLook>& look) noexcept
    {
        deviceLook = look;
    }

    void RaytracerUI::showDisplaySettings()
    {
        showRenderedOutput();
        outputChanged();
    }

    RaytracerUI::DisplaySettings RaytracerUI::displaySettings() const noexcept
    {
        return {
            displayMode.load(), exposure.load(), palette.load(), automaticGain.load(), temperatureSpan.load(),
            deviceLook.load()
        };
    }

    std::optional<color::Palette> RaytracerUI::paletteFor(
        const spectral::SensorResponse* const sensor, const color::Palette palette
    ) noexcept
    {
        return sensor && sensor->getChannelCount() == One<ASizeT>() ? std::optional(palette) : std::nullopt;
    }

    void RaytracerUI::showPixels(
        const Float4* const sceneLinear, Float4* const displayed, const ASizeT count, const DisplaySettings& settings,
        const spectral::SensorResponse* const sensor, const Float gain,
        const std::optional<color::TemperatureSpan>& temperatures
    ) noexcept
    {
        if (temperatures && sensor && sensor->getTemperatures())
        {
            color::showTemperatures(
                sceneLinear, displayed, count, *sensor->getTemperatures(), *temperatures, settings.palette
            );
            return;
        }
        color::showSignal(
            sceneLinear, displayed, count, std::exp2(settings.exposure) * gain, paletteFor(sensor, settings.palette)
        );
    }

    std::optional<Float> RaytracerUI::temperatureAt(const Size2& pixel) const noexcept
    {
        const auto* const temperatures = renderedSensor ? renderedSensor->getTemperatures() : nullptr;
        if (!temperatures || !renderedImage)
        {
            return std::nullopt;
        }
        const auto resolution = renderedImage->getResolution();
        if (x(pixel) >= x(resolution) || y(pixel) >= y(resolution))
        {
            return std::nullopt;
        }
        return temperatures->temperature(y(renderedImage->getData()[y(pixel) * x(resolution) + x(pixel)]));
    }

    void RaytracerUI::setFullRenderSuperSamplingFactor(const ASizeT factor) noexcept
    {
        fullRenderSuperSamplingFactor = factor;
    }

    void RaytracerUI::setFullRenderDenoise(const bool denoise) noexcept
    {
        fullRenderDenoise = denoise;
    }

    void RaytracerUI::setFullFirstRender()
    {
        triggerRaytracing(false);
        firstImageRunId = lastFullRenderRunId;
    }

    void RaytracerUI::setFirstImageHDRFile(const std::string& filename)
    {
        firstImageHDRFile = filename;
    }

    bool RaytracerUI::savedFirstImage() const noexcept
    {
        return firstImageSaved;
    }

    void RaytracerUI::setFirstImageSpectralFile(const std::string& filename)
    {
        firstImageSpectralFile = filename;
    }

    void RaytracerUI::notifyUpdate(const RaytraceConfiguration& configuration)
    {
        // fast previews requested before the full render of the first image
        if (configuration.runId < firstImageRunId)
        {
            return;
        }

        lastStatistics = configuration.statistics;
        lastRenderDuration = configuration.durationSeconds;
        // the kind of the render (requests that a later one replaced before they ran never come)
        const auto fullRender = std::erase(fullRenderRunIds, configuration.runId) > 0;
        std::erase_if(fullRenderRunIds, [&configuration](const ASizeT id) { return id < configuration.runId; });
        renderDurations.add(fullRender, configuration.durationSeconds);

        const auto& s = configuration.statistics;
        Log.info([pr = s.primaryRays, mr = s.missedPrimaryRays]
        {
            return "primaryRays " + std::to_string(pr) + "/" + std::to_string(mr);
        });
        Log.info([sr = s.secondaryRays, mr = s.missedSecondaryRays]
        {
            return "secondaryRays " + std::to_string(sr) + "/" + std::to_string(mr);
        });
        Log.info([sr = s.shadowRays, mr = s.missedShadowRays]
        {
            return "shadowRays " + std::to_string(sr) + "/" + std::to_string(mr);
        });
        Log.info([osr = s.objectShadowRays, omr = s.objectMissedShadowRays]
        {
            return "objectShadowRays " + std::to_string(osr) + "/" + std::to_string(omr);
        });
        Log.info([kv = s.kdTreeNodesVisited, rom = s.sceneRootOverlapMisses]
        {
            return "kdTree nodesVisited=" + std::to_string(kv) + " rootOverlapMisses=" + std::to_string(rom);
        });

        renderedImage = configuration.image;
        renderedTimingMap = configuration.timingMap;
        renderedDepthMap = configuration.depthMap;
        renderedSpectra = configuration.spectralImage;
        renderedSensor = configuration.sensor;
        renderedRunId = configuration.runId;
        showRenderedOutput();

        ++frameCount;
        if (frameCount == One<ASizeT>() + cameraMoves)
        {
            Log.info([] { return "Saving ray-traced image ..."; });
            const auto* const bitmap = shownBitmap();
            const auto res = bitmap && bitmap->saveAsPNG("ray-traced.png");
            Log.info([res] { return "ray-traced.png saved: " + std::to_string(res); });
            firstImageSaved = res;
            if (!firstImageHDRFile.empty())
            {
                // scene-referred, for comparisons in float: no exposure, 32-bit floats also in OpenEXR
                const auto saved = bitmap && outputSceneLinear
                    && saveImageFile(firstImageHDRFile, *outputSceneLinear, *bitmap, EXRPixelType::Float);
                Log.info([fn = firstImageHDRFile, saved] { return fn + " saved: " + std::to_string(saved); });
                firstImageSaved = firstImageSaved && saved;
            }
            if (!firstImageSpectralFile.empty())
            {
                const auto saved = renderedSpectra && renderedImage
                    && renderedSpectra->saveAsEXR(*renderedImage, firstImageSpectralFile);
                Log.info([fn = firstImageSpectralFile, saved] { return fn + " saved: " + std::to_string(saved); });
                firstImageSaved = firstImageSaved && saved;
            }
        }
    }

    void RaytracerUI::showRenderedOutput()
    {
        const auto settings = displaySettings();
        auto prepared = std::move(preparedOutput);
        preparedOutput.reset();
        auto shown = prepared && prepared->settings == settings && prepared->image == renderedImage
            ? std::move(*prepared)
            : shownOutputOf(
                settings, renderedSensor.get(), renderedRunId, renderedImage, renderedTimingMap, renderedDepthMap,
                renderedSpectra
            );
        if (shown.sceneLinear)
        {
            shownGain = shown.gain;
            shownTemperatures = shown.temperatures;
        }
        outputSceneLinear = std::move(shown.sceneLinear);
        outputHDR = std::move(shown.displayed);
        output.reset();
    }

    const Bitmap* RaytracerUI::shownBitmap() const
    {
        if (!output && outputHDR)
        {
            output = std::make_unique<Bitmap>(*outputHDR);
        }
        return output.get();
    }

    RaytracerUI::ShownOutput RaytracerUI::shownOutputOf(
        const DisplaySettings& settings, const spectral::SensorResponse* const sensor, const ASizeT runId,
        const std::shared_ptr<const HDRImage>& image, const std::shared_ptr<const HDRImage>& timingMap,
        const std::shared_ptr<const HDRImage>& depthMap, const std::shared_ptr<const SpectralImage>& spectra,
        std::shared_ptr<HDRImage> displayImage
    )
    {
        const auto mode = settings.mode;
        auto shown = ShownOutput{settings, image, nullptr, nullptr};
        switch (mode)
        {
        case DisplayMode::Image: shown.sceneLinear = image; break;
        case DisplayMode::TimingMap: shown.sceneLinear = timingMap; break;
        case DisplayMode::DepthMap: shown.sceneLinear = depthMap; break;
        case DisplayMode::SpectralImage:
            shown.sceneLinear = spectra ? std::shared_ptr<const HDRImage>(spectra->colours()) : nullptr;
            break;
        }
        shown.displayed = shown.sceneLinear;
        if (!shown.sceneLinear)
        {
            return shown;
        }

        const auto resolution = shown.sceneLinear->getResolution();
        const auto count = static_cast<int>(x(resolution) * y(resolution));
        if (!displayImage || x(displayImage->getResolution()) != x(resolution)
            || y(displayImage->getResolution()) != y(resolution))
        {
            displayImage = std::make_shared<HDRImage>(resolution);
        }
        // the image and the spectra's colours exposed and view-transformed, a map scaled to [0, 1] per channel (the
        // renders' maps are as measured, RaytraceParameters::rawMaps), shown and saved as that
        if (mode == DisplayMode::TimingMap || mode == DisplayMode::DepthMap)
        {
            std::copy_n(shown.sceneLinear->getData(), static_cast<size_t>(count), displayImage->getData());
            displayImage->normalizeEachChannel();
            shown.sceneLinear = displayImage;
            shown.displayed = std::move(displayImage);
        }
        else
        {
            // (the device's image where the displayed one comes; the scene-linear one stays the sensor's)
            const auto* sceneLinear = shown.sceneLinear->getData();
            if (settings.device && mode == DisplayMode::Image && sensor && sensor->getChannelCount() == One<ASizeT>())
            {
                deviceImage(
                    sceneLinear, displayImage->getData(), resolution, *settings.device, static_cast<UInt_32>(runId)
                );
                sceneLinear = displayImage->getData();
            }
            if (const auto* const temperatures = sensor ? sensor->getTemperatures() : nullptr)
            {
                shown.temperatures = settings.temperatures
                    ? *settings.temperatures
                    : color::automaticSpan(sceneLinear, static_cast<ASizeT>(count), *temperatures);
            }
            else if (settings.automaticGain)
            {
                shown.gain = color::automaticGain(sceneLinear, static_cast<ASizeT>(count));
            }
            // AgX already encodes for the display: no sRGB encoding on top. In chunks to the next free thread: the
            // threads aren't alike (the efficiency cores)
            constexpr auto ChunkPixels = 1024;
            const auto chunks = (count + ChunkPixels - 1) / ChunkPixels;
#pragma omp parallel for schedule(dynamic, 1)
            for (int chunk = 0; chunk < chunks; ++chunk)
            {
                const auto first = chunk * ChunkPixels;
                const auto last = std::min(count, first + ChunkPixels);
                showPixels(
                    sceneLinear + first, displayImage->getData() + first,
                    static_cast<ASizeT>(last - first), settings, sensor, shown.gain, shown.temperatures
                );
            }
            shown.displayed = std::move(displayImage);
        }

        return shown;
    }

    RaytracerUI::ShownOutput RaytracerUI::prepareOutput(const RaytraceConfiguration& configuration) const
    {
        // a display image of the renders before that nobody shows any more, or a new one in their place
        auto displayImage = std::shared_ptr<HDRImage>();
        if (configuration.image)
        {
            const auto resolution = configuration.image->getResolution();
            std::erase_if(displayImages, [&resolution](const std::shared_ptr<HDRImage>& kept)
            {
                return x(kept->getResolution()) != x(resolution) || y(kept->getResolution()) != y(resolution);
            });
            const auto free = std::ranges::find_if(displayImages, [](const std::shared_ptr<HDRImage>& kept)
            {
                return kept.use_count() == 1;
            });
            if (free != displayImages.end())
            {
                displayImage = *free;
            }
            else if (x(resolution) * y(resolution) <= MaxRecycledPixels && displayImages.size() < MaxDisplayImages)
            {
                displayImage = displayImages.emplace_back(std::make_shared<HDRImage>(resolution));
            }
        }
        return shownOutputOf(
            displaySettings(), configuration.sensor.get(), configuration.runId, configuration.image,
            configuration.timingMap, configuration.depthMap, configuration.spectralImage, std::move(displayImage)
        );
    }

    void RaytracerUI::outputChanged()
    {
    }

    DisplayMode RaytracerUI::getDisplayMode() const noexcept
    {
        return displayMode;
    }

    void RaytracerUI::setDisplayMode(const DisplayMode mode)
    {
        displayMode = mode;
        showDisplaySettings();
    }

    bool RaytracerUI::saveShownOutput(const std::string& filename, const EXRPixelType exrPixelType) const
    {
        if (displayMode != DisplayMode::SpectralImage)
        {
            const auto* const bitmap = shownBitmap();
            return bitmap && outputSceneLinear && saveImageFile(filename, *outputSceneLinear, *bitmap, exrPixelType);
        }
        // the bins need channels of their own: OpenEXR, 32-bit floats as the spectral layout's reader takes them
        if (imageFileFormat(filename) != ImageFileFormat::OpenEXR)
        {
            Log.error([filename] { return "Not saving " + filename + ": the spectral image saves as .exr only"; });
            return false;
        }
        return renderedSpectra && renderedImage && renderedSpectra->saveAsEXR(*renderedImage, filename);
    }
}
