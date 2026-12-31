#pragma once

#include "GradientShader.h"
#include "NormalShader.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // Bumps as a normal channel (ObjectShader::Material::normal; Blinn 1978, "Simulation of Wrinkled Surfaces"): the
    // smoothed normal turned as if the surface rose along it by the height that another channel gives: a noise, an
    // image, layers, a product. The surface itself stays smooth: its outline and what it shades of itself don't show
    // the bumps
    class BumpShader final : public NormalShader
    {
    public:
        // heights: the sample's x times the scale is the height, in lengths of the scene; a scale below 0 makes hollows
        // of hills
        BumpShader(std::unique_ptr<const ObjectShader::MaterialShader> heights, Float scale) noexcept;

        ~BumpShader() override;

        // The unit normal in the scene (w 0); the smoothed normal itself where the height doesn't change
        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] Float
        hiddenSlopes(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool takesWidth() const noexcept override;

    private:
        // The gradient of a channel that doesn't know its own, by its samples around the hit
        [[nodiscard]] Float4
        differences(const ObjectShader& object, const FacetIntersection& intersection) const noexcept;

        std::unique_ptr<const ObjectShader::MaterialShader> heights;
        // the heights where they know their gradient, else nullptr
        const GradientShader* gradients;
        Float scale;
    };
}
