#pragma once

#include "DisplayMode.h"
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

        // what the window shows of the renders and Save As saves
        DisplayMode displayMode{DisplayMode::Image};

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

        // the last render's outputs, all four kept: a display mode shows its own without another render
        std::shared_ptr<const HDRImage> renderedImage;

        std::shared_ptr<const HDRImage> renderedTimingMap;

        std::shared_ptr<const HDRImage> renderedDepthMap;

        std::shared_ptr<const SpectralImage> renderedSpectra;

        // the shown output as displayed (the image and the spectra's colours exposed and view-transformed, the maps as
        // they are), what the window's texture holds
        std::shared_ptr<const HDRImage> outputHDR;

        // the shown output before the exposure and the view transform (for the image, the render's sRGB-linear image;
        // for the spectral image, its bins' colours): what the HDR formats save
        std::shared_ptr<const HDRImage> outputSceneLinear;

        std::unique_ptr<const Bitmap> output;

        // the file the first image is saved to scene-referred besides ray-traced.png (--save-hdr), empty for none
        std::string firstImageHDRFile;

        // the file the first image's spectra are saved to besides ray-traced.png (--save-spectral), empty for none
        std::string firstImageSpectralFile;

        bool keepIrradianceRecords{true};

        ASizeT cameraMoves{};


        Raytracer* raytracer;

        virtual void reshape(const Size2& newSize);

        // Makes outputHDR, outputSceneLinear and output the display mode's output of the last render
        void showRenderedOutput();

        // Called when the shown output changed without a render (setDisplayMode): the window repaints
        virtual void outputChanged();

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

        // saves the first image's spectra to this OpenEXR file, 8 bins of 50 nm in the spectral layout of Fichet et al.
        // beside its sRGB-linear R, G and B (SpectralImage::saveAsEXR)
        void setFirstImageSpectralFile(const std::string& filename);

        void notifyUpdate(const RaytraceConfiguration& configuration) override;

        [[nodiscard]] DisplayMode getDisplayMode() const noexcept;

        // Shows the mode's output of the last render, without rendering again
        void setDisplayMode(DisplayMode mode);

        // Saves what the display mode shows (Save As), at the render's resolution (a fast preview's: the window's
        // aspect ratio within the preview size, previewResolution): the image, the timing map or the depth map by the
        // file's extension (saveImageFile: PNG and BMP as displayed, PFM, Radiance HDR and OpenEXR in exrPixelType
        // before the exposure and the view transform); the spectral image as an OpenEXR file of 32-bit floats only
        // (its bins beside the render's sRGB-linear image, SpectralImage::saveAsEXR). Whether it saved
        [[nodiscard]] bool saveShownOutput(const std::string& filename, EXRPixelType exrPixelType) const;
    };
}
