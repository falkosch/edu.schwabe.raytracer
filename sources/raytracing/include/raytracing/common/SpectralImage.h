#pragma once

#include <vectorization.h>

#include <memory>
#include <string>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage;

    namespace spectral
    {
        class SensorResponse;
        struct SignalContext;
        struct WavelengthRange;
    }

    // A render's spectral radiance per pixel in 8 bins of 50 nm, laid out like the image (the bottom row first): lane k
    // is the mean of the pixel's sub-samples' wavelength k, which lies in [380 + 50 k, 430 + 50 k) nm whatever the
    // hero wavelength (the strata divide the first step, spectral::DELTA_LAMBDA), so the lanes are the bins' means
    // whatever the number of sub-samples and rounds. In the spectra's own units: a flat spectrum of 1 has luminance 1,
    // the RGB image's white. A sensor's render (RaytraceParameters::sensor) has bins of an eighth of its range.
    class SpectralImage
    {
    public:
        using Pixels = std::vector<Float8, AlignedAllocator<Float8>>;

        SpectralImage() noexcept;

        explicit SpectralImage(
            const Size2& resolution, std::shared_ptr<const spectral::SensorResponse> sensor = nullptr
        );

        // What saw the spectra: a sensor, or (null) the observer
        void setSensor(std::shared_ptr<const spectral::SensorResponse> sensor) noexcept;

        // The wavelengths of the bins, of an eighth each
        [[nodiscard]] spectral::WavelengthRange getRange() const noexcept;

        [[nodiscard]] const Size2& getResolution() const noexcept;

        [[nodiscard]] Float8& operator[](ASizeT index) noexcept;

        [[nodiscard]] const Float8& operator[](ASizeT index) const noexcept;

        [[nodiscard]] Pixels& pixels() noexcept;

        [[nodiscard]] const Pixels& pixels() const noexcept;

        // The middle of bin k's wavelengths in nm
        [[nodiscard]] Float binCenter(ASizeT bin) const noexcept;

        // What takes the bins to the image's colours: the sensor's, or the observer's of bins constant over their 50 nm
        [[nodiscard]] spectral::SignalContext getSignal() const noexcept;

        // The bins' colours, sRGB-linear as the render's image: each bin constant over its 50 nm, as the spectral
        // OpenEXR layout converts a file (spectral::makeBinnedXYZContext), or as the sensor shows them. They differ
        // from the image by the binning's error: a flat spectrum not at all, saturated colours by a few percent
        [[nodiscard]] std::unique_ptr<HDRImage> colours() const;

        // Saves the bins as an OpenEXR file in the layout of Fichet, Pacanowski and Wilkie 2021 (saveSpectralEXR):
        // spectral radiance channels S0.405nm to S0.755nm (a sensor's by the middles of its bins) beside rgb's R, G and
        // B (the same render's sRGB-linear image), 32-bit floats
        [[nodiscard]] bool saveAsEXR(const HDRImage& rgb, const std::string& filename) const;

    private:
        Size2 resolution;

        Pixels data;

        std::shared_ptr<const spectral::SensorResponse> sensor;
    };
}
