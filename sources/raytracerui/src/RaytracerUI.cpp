#include "RaytracerUI.h"
#include "stdafx.h"

#include "save_image_file.h"

#include <logging.h>
#include <raytracing/shading/color/primaries.h>
#include <raytracing/shading/color/view_transform.h>

#include <cmath>
#include <string>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    RaytracerUI::RaytracerUI(
        Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize
    ) noexcept
        : parameters(parameters), screenSize(One<Size2>()), fastPreviewSize(fastPreviewSize), showMapIndex(),
          disableFastPreview(), frameCount(), raytracer(&raytracer)
    {
        this->parameters.observer = this;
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
            parameters.resolution = min(fastPreviewSize, clampedScreenSize);
        }
        else
        {
            parameters.resolution = clampedScreenSize;
        }

        // a render whose kind was slow lately shows its tiles while it runs, and a newer request stops it: the view
        // doesn't wait for an image nobody looks at any more. Quick renders finish and show, so that the view follows
        // a camera move
        parameters.cancellable = renderDurations.expectsSlowRender(!fastPreview);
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

        outputHDR = selectOutputImage(configuration);
        outputSceneLinear = outputHDR;

        if (showMapIndex == 0 && outputHDR)
        {
            const auto resolution = outputHDR->getResolution();
            const auto count = static_cast<int>(x(resolution) * y(resolution));
            const auto displayImage = std::make_shared<HDRImage>(resolution);
            const auto exposureScale = Float4(std::exp2(exposure));
            // AgX already encodes for the display: no sRGB encoding on top
#pragma omp parallel for
            for (int i = 0; i < count; ++i)
            {
                displayImage->getData()[i] = color::agx((*outputHDR)[static_cast<ASizeT>(i)] * exposureScale);
            }
            outputHDR = displayImage;
        }

        output = std::make_unique<Bitmap>(*outputHDR);

        ++frameCount;
        if (frameCount == One<ASizeT>() + cameraMoves)
        {
            Log.info([] { return "Saving ray-traced image ..."; });
            const auto res = output->saveAsPNG("ray-traced.png");
            Log.info([res] { return "ray-traced.png saved: " + std::to_string(res); });
            if (!firstImageHDRFile.empty())
            {
                // scene-referred, for comparisons in float: no exposure, 32-bit floats also in OpenEXR
                const auto saved = saveImageFile(firstImageHDRFile, *outputSceneLinear, *output, EXRPixelType::Float);
                Log.info([fn = firstImageHDRFile, saved] { return fn + " saved: " + std::to_string(saved); });
            }
        }
    }

    std::shared_ptr<const HDRImage> RaytracerUI::selectOutputImage(const RaytraceConfiguration& configuration) const
    {
        const std::array outputs{configuration.image, configuration.timingMap, configuration.depthMap};
        return outputs.at(this->showMapIndex);
    }
}
