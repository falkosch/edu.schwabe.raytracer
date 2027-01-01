#include "raytracing/common/SpectralImage.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/save_exr.h"
#include "raytracing/shading/spectral/SensorResponse.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    SpectralImage::SpectralImage() noexcept : resolution(Zero<Size2>())
    {
    }

    SpectralImage::SpectralImage(
        const Size2& resolutionIn, std::shared_ptr<const spectral::SensorResponse> sensorIn
    )
        : resolution(resolutionIn), data(x(resolutionIn) * y(resolutionIn), Zero<Float8>()),
          sensor(std::move(sensorIn))
    {
    }

    void SpectralImage::setSensor(std::shared_ptr<const spectral::SensorResponse> sensorIn) noexcept
    {
        sensor = std::move(sensorIn);
    }

    spectral::WavelengthRange SpectralImage::getRange() const noexcept
    {
        return sensor ? sensor->getRange() : spectral::WavelengthRange();
    }

    const Size2& SpectralImage::getResolution() const noexcept
    {
        return resolution;
    }

    Float8& SpectralImage::operator[](const ASizeT index) noexcept
    {
        return data[index];
    }

    const Float8& SpectralImage::operator[](const ASizeT index) const noexcept
    {
        return data[index];
    }

    SpectralImage::Pixels& SpectralImage::pixels() noexcept
    {
        return data;
    }

    const SpectralImage::Pixels& SpectralImage::pixels() const noexcept
    {
        return data;
    }

    Float SpectralImage::binCenter(const ASizeT bin) const noexcept
    {
        const auto range = getRange();
        return range.first + (static_cast<Float>(bin) + Half<Float>()) * range.step();
    }

    spectral::SignalContext SpectralImage::getSignal() const noexcept
    {
        return sensor ? sensor->binnedSignal() : spectral::SignalContext::ofObserver(spectral::makeBinnedXYZContext());
    }

    std::unique_ptr<HDRImage> SpectralImage::colours() const
    {
        auto image = std::make_unique<HDRImage>(resolution);
        const auto signal = getSignal();
        const auto count = static_cast<int>(data.size());
#pragma omp parallel for
        for (int i = 0; i < count; ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            (*image)[index] = zeroW(signal.displayOf(spectral::Spectrum{data[index]}).value);
        }
        return image;
    }

    bool SpectralImage::saveAsEXR(const HDRImage& rgb, const std::string& filename) const
    {
        return saveSpectralEXR(*this, rgb, filename);
    }
}
