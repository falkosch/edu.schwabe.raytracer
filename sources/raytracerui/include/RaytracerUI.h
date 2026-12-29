#pragma once

#include "DisplayMode.h"
#include "RenderDurations.h"

#include <raytracing.h>
#include <raytracing/shading/color/Palette.h>
#include <raytracing/shading/color/TemperatureSpan.h>
#include <raytracing/shading/device/DeviceLook.h>

#include <atomic>
#include <memory>
#include <optional>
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

        // How a render's output shows
        struct DisplaySettings
        {
            DisplayMode mode{DisplayMode::Image};

            // in stops: the image is scaled by 2^exposure before the view transform
            Float exposure{};

            // the colours of an image that a sensor of one channel saw
            color::Palette palette{color::Palette::WhiteHot};

            // whether the image is scaled to the display's brightness first (color::automaticGain)
            bool automaticGain{};

            // the temperatures that a thermal camera's image shows between the palette's ends; none: the image's own
            // (color::automaticSpan)
            std::optional<color::TemperatureSpan> temperatures;

            // what the device around a sensor of one channel adds to its image (deviceImage); none: nothing
            std::optional<DeviceLook> device;

            [[nodiscard]] bool operator==(const DisplaySettings& other) const noexcept = default;
        };

        // A render's output as the settings show it
        struct ShownOutput
        {
            DisplaySettings settings;

            // the render's image: the render it is of (kept, so that no later render's image is the same one)
            std::shared_ptr<const HDRImage> image;

            // before the exposure and the view transform, and as displayed
            std::shared_ptr<const HDRImage> sceneLinear;

            std::shared_ptr<const HDRImage> displayed;

            // the automatic gain that the image was scaled by besides the exposure, 1 without
            Float gain{One<Float>()};

            // the temperatures that a thermal camera's image shows, none for the others
            std::optional<color::TemperatureSpan> temperatures{};
        };

        // what the window shows of the renders and Save As saves (the worker reads it for prepareOutput)
        std::atomic<DisplayMode> displayMode{DisplayMode::Image};

        bool disableFastPreview;

        ASizeT frameCount;

        // exposure of the displayed image in stops: the HDR image is scaled by 2^exposure before the view transform
        // (the worker reads it for prepareOutput)
        std::atomic<Float> exposure{};

        // the scene's display settings (DisplaySettings, the worker reads them for prepareOutput)
        std::atomic<color::Palette> palette{color::Palette::WhiteHot};

        std::atomic<bool> automaticGain{};

        std::atomic<std::optional<color::TemperatureSpan>> temperatureSpan{};

        std::atomic<std::optional<DeviceLook>> deviceLook{};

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

        // what saw it (null: the observer)
        std::shared_ptr<const spectral::SensorResponse> renderedSensor;

        // its run: the noise that its device adds goes by it, so that each frame has its own and a repaint the same
        ASizeT renderedRunId{};

        // the gain of the image shown last, which a running render's tiles take (its own is known when it is done)
        std::optional<Float> shownGain;

        // the temperatures that it shows, a thermal camera's
        std::optional<color::TemperatureSpan> shownTemperatures;

        // the shown output as displayed (the image and the spectra's colours exposed and view-transformed, the maps as
        // they are), what the window's texture holds
        std::shared_ptr<const HDRImage> outputHDR;

        // the shown output before the exposure and the view transform (for the image, the render's sRGB-linear image;
        // for the spectral image, its bins' colours): what the HDR formats save
        std::shared_ptr<const HDRImage> outputSceneLinear;

        // the shown output as displayed in 8 bits, built when it is asked for (shownBitmap): the saved PNG and BMP
        // files and the GDI window read it, the OpenGL window doesn't
        mutable std::unique_ptr<const Bitmap> output;

        // the display images of the outputs prepared before (worker thread only): prepareOutput takes one that
        // nobody else holds any more instead of new memory, as the raytracer does for its outputs
        mutable std::vector<std::shared_ptr<HDRImage>> displayImages;

        static constexpr ASizeT MaxDisplayImages = 4;

        static constexpr ASizeT MaxRecycledPixels = 1024 * 1024;

        // a render's output prepared by the worker (prepareOutput), which showRenderedOutput takes where it is the
        // last render's at the display mode and exposure of now
        std::optional<ShownOutput> preparedOutput;

        // the file the first image is saved to scene-referred besides ray-traced.png (--save-hdr), empty for none
        std::string firstImageHDRFile;

        // the file the first image's spectra are saved to besides ray-traced.png (--save-spectral), empty for none
        std::string firstImageSpectralFile;

        bool firstImageSaved{false};

        bool keepIrradianceRecords{true};

        ASizeT cameraMoves{};


        Raytracer* raytracer;

        virtual void reshape(const Size2& newSize);

        // Makes outputHDR and outputSceneLinear the display mode's output of the last render
        void showRenderedOutput();

        // The shown output as displayed in 8 bits; null without an output
        [[nodiscard]] const Bitmap* shownBitmap() const;

        [[nodiscard]] DisplaySettings displaySettings() const noexcept;

        // The palette for an image that the sensor saw (null: the observer): none for more than one channel
        [[nodiscard]] static std::optional<color::Palette>
        paletteFor(const spectral::SensorResponse* sensor, color::Palette palette) noexcept;

        // A row of an image that the sensor saw as displayed: a thermal camera's by the temperatures, else exposed,
        // scaled by the gain and view-transformed, in the palette where the sensor has one channel
        static void showPixels(
            const Float4* sceneLinear, Float4* displayed, ASizeT count, const DisplaySettings& settings,
            const spectral::SensorResponse* sensor, Float gain,
            const std::optional<color::TemperatureSpan>& temperatures
        ) noexcept;

        // The apparent temperature (kelvins) at a pixel of the last render: none but for a thermal camera's
        [[nodiscard]] std::optional<Float> temperatureAt(const Size2& pixel) const noexcept;

        // What the display mode shows of a render's outputs: the image and the spectra's colours exposed and
        // view-transformed, in the palette where the sensor has one channel (into displayImage, where it is given and
        // of their resolution), the image as the device has it with the noise of the run, the maps as they are
        [[nodiscard]] static ShownOutput shownOutputOf(
            const DisplaySettings& settings, const spectral::SensorResponse* sensor, ASizeT runId,
            const std::shared_ptr<const HDRImage>& image, const std::shared_ptr<const HDRImage>& timingMap,
            const std::shared_ptr<const HDRImage>& depthMap, const std::shared_ptr<const SpectralImage>& spectra,
            std::shared_ptr<HDRImage> displayImage = nullptr
        );

        // A finished render's output as the window shows it now, for the worker thread to compute before it hands
        // the render to the UI thread (as preparedOutput): there the view transform runs on the render's own
        // threads. On the UI thread it ran on a second team of threads, which then stood in the next render's way:
        // a Whitted preview's frames took 23 ms for 17 (.backlog/DONE/rendering-frame-output-costs.md)
        [[nodiscard]] ShownOutput prepareOutput(const RaytraceConfiguration& configuration) const;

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

        // What sees the scene in the next renders (null: the observer)
        void setSensor(std::shared_ptr<const spectral::SensorResponse> sensor) noexcept;

        // How the image shows: the colours of a sensor of one channel, and whether it is scaled to the display's
        // brightness (color::automaticGain, before the exposure), or for a thermal camera the temperatures between the
        // palette's ends (none: the image's own). The next render's image, and with showDisplaySettings the last one's
        void setSensorDisplay(
            color::Palette palette, bool automaticGain, const std::optional<color::TemperatureSpan>& temperatures = {}
        ) noexcept;

        // What the device around the sensor adds to the image (none: nothing), as setSensorDisplay's
        void setDeviceLook(const std::optional<DeviceLook>& look) noexcept;

        // Shows the last render by the display settings of now, without rendering again
        void showDisplaySettings();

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

        // Whether the first image is rendered and all its files are written
        [[nodiscard]] bool savedFirstImage() const noexcept;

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
