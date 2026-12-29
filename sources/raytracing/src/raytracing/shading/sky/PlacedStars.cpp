#include "raytracing/shading/sky/PlacedStars.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

namespace raytracer::sky
{
    PlacedStars::PlacedStars(
        std::shared_ptr<const StarField> fieldIn, const MFloat4x4& orientation, const Float brightnessIn
    ) noexcept
        : field(std::move(fieldIn)), toField(transpose(orientation)), brightness(brightnessIn)
    {
    }

    Float8 PlacedStars::radiance(const BackgroundQuery& query) const noexcept
    {
        const auto direction = toField * query.direction;
        const auto& wavelengths = query.spectralContext.wavelengths;
        const auto light = query.gathersLight ? field->glow(direction, wavelengths)
                                              : field->radiance(direction, query.spread, wavelengths);
        return light * Float8(brightness);
    }

    Float PlacedStars::glowLuminance(const Float4& direction) const noexcept
    {
        return field->glowLuminance(toField * direction) * brightness;
    }

    Float PlacedStars::meanLuminance() const noexcept
    {
        return field->meanLuminance() * brightness;
    }

    Float4 PlacedStars::meanRGB() const noexcept
    {
        return field->meanRGB() * Float4(brightness);
    }

    const std::shared_ptr<const StarField>& PlacedStars::getField() const noexcept
    {
        return field;
    }
}
