#pragma once

#include "../BackgroundQuery.h"
#include "StarField.h"

#include <memory>

namespace raytracer::sky
{
    using namespace vectorization;

    // A star field as a scene shows it: turned and brightened. Skies that differ in these two alone share the field
    class PlacedStars
    {
        std::shared_ptr<const StarField> field;
        // a world direction in the field's frame
        MFloat4x4 toField;
        Float brightness;

    public:
        // orientation: the axes of the field's frame in the world (a rotation, its columns the axes); brightness: the
        // factor of the light, 1 as bright as beside a sky of brightness 1 (SkyShader)
        PlacedStars(std::shared_ptr<const StarField> field, const MFloat4x4& orientation, Float brightness) noexcept;

        // The radiance in the query's direction: the stars, or for a ray that gathers light their glow
        [[nodiscard]] Float8 radiance(const BackgroundQuery& query) const noexcept;

        // The luminance of the glow in the world direction
        [[nodiscard]] Float glowLuminance(const Float4& direction) const noexcept;

        // The luminance averaged over all directions, and its linear sRGB
        [[nodiscard]] Float meanLuminance() const noexcept;
        [[nodiscard]] Float4 meanRGB() const noexcept;

        [[nodiscard]] const std::shared_ptr<const StarField>& getField() const noexcept;
    };
}
