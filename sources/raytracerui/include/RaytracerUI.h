#pragma once

#include "RenderDurations.h"

#include <raytracing.h>

#include <memory>
#include <string>
#include <vector>

namespace raytracerui
{
    using namespace vectorization;
    using namespace raytracer;

    class RaytracerUI : public RaytraceObserver
    {
    protected:
        RaytraceParameters parameters;

        Size2 screenSize;

        Size2 fastPreviewSize;

        ASizeT showMapIndex;

        bool disableFastPreview;

        ASizeT frameCount;

        // exposure of the displayed image in stops: the HDR image is scaled by 2^exposure before the view transform
        Float exposure{};

        // the least super-sampling factor of a full render (Enter), against the aliasing of one sample per pixel
        ASizeT fullRenderSuperSamplingFactor{};

        // whether full renders are denoised too (parameters.denoise is the fast previews')
        bool fullRenderDenoise{};

        // the run of the full render that is the first image (setFullFirstRender), 0 without; earlier runs are ignored
        ASizeT firstImageRunId{};

        ASizeT lastFullRenderRunId{};

        // the full renders requested and not done yet (the other runs are fast previews)
        std::vector<ASizeT> fullRenderRunIds;

        // the render times of the last fast previews and full renders: a kind that was slow shows its tiles
        RenderDurations renderDurations;

        // the run requested last
        ASizeT lastRunId{};

        StatisticsCookie lastStatistics;

        Float_64 lastRenderDuration{};

        std::shared_ptr<const HDRImage> outputHDR;

        // the shown map before the exposure and the view transform (for the image, the render's sRGB-linear image):
        // what the HDR formats save
        std::shared_ptr<const HDRImage> outputSceneLinear;

        std::unique_ptr<const Bitmap> output;

        // the file the first image is saved to scene-referred besides ray-traced.png (--save-hdr), empty for none
        std::string firstImageHDRFile;

        bool keepIrradianceRecords{true};

        ASizeT cameraMoves{};


        Raytracer* raytracer;

        virtual void reshape(const Size2& newSize);

    public:
        RaytracerUI(Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize) noexcept;

        ~RaytracerUI() override;

        virtual void triggerRaytracing(bool fastPreview);

        // A fast preview after nothing but a move of the camera: it keeps the irradiance records of the render before
        // it (RaytraceParameters::keepIrradianceRecords)
        void triggerCameraPreview();

        // Whether the previews after camera moves keep the irradiance records (--keep-records)
        void setKeepIrradianceRecords(bool value) noexcept;

        // The previews after the first image, each after a step of the camera to the side, that --exit-after-render
        // renders before it exits (--camera-moves); the last one is the image saved
        void setCameraMoves(ASizeT count) noexcept;

        void setExposure(Float stops) noexcept;

        void setFullRenderSuperSamplingFactor(ASizeT factor) noexcept;

        void setFullRenderDenoise(bool denoise) noexcept;

        // makes a full render the first image (saved as ray-traced.png), instead of the first fast preview
        void setFullFirstRender();

        // saves the first image also scene-referred to this file, as PFM, Radiance HDR or OpenEXR of 32-bit floats by
        // its extension (saveImageFile)
        void setFirstImageHDRFile(const std::string& filename);

        void notifyUpdate(const RaytraceConfiguration& configuration) override;

        [[nodiscard]] std::shared_ptr<const HDRImage>
        selectOutputImage(const RaytraceConfiguration& configuration) const;
    };
}
