#include "raytracing/common/SpectralImage.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/save_exr.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    SpectralImage::SpectralImage() noexcept : resolution(Zero<Size2>())
    {
    }

    SpectralImage::SpectralImage(const Size2& resolutionIn)
        : resolution(resolutionIn), data(x(resolutionIn) * y(resolutionIn), Zero<Float8>())
    {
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

    Float SpectralImage::binCenter(const ASizeT bin) noexcept
    {
        return spectral::LAMBDA_MIN + (static_cast<Float>(bin) + Half<Float>()) * spectral::DELTA_LAMBDA;
    }

    std::unique_ptr<HDRImage> SpectralImage::colours() const
    {
        auto image = std::make_unique<HDRImage>(resolution);
        const auto context = spectral::makeBinnedXYZContext();
        const auto count = static_cast<int>(data.size());
#pragma omp parallel for
        for (int i = 0; i < count; ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            const auto xyz = spectral::spectrumToXYZ(spectral::Spectrum{data[index]}, context);
            (*image)[index] = zeroW(spectral::xyzToDisplayRGB(xyz).value);
        }
        return image;
    }

    bool SpectralImage::saveAsEXR(const HDRImage& rgb, const std::string& filename) const
    {
        return saveSpectralEXR(*this, rgb, filename);
    }
}
