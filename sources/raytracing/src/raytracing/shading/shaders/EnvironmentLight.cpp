#include "raytracing/shading/shaders/EnvironmentLight.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // Whether the orientation leaves directions as they are
        [[nodiscard]] bool isIdentity(const MFloat4x4& orientation) noexcept
        {
            return allTrue(
                (orientation.row0 == OneX<Float4>()) & (orientation.row1 == OneY<Float4>())
                & (orientation.row2 == OneZ<Float4>()) & (orientation.row3 == OneW<Float4>())
            );
        }
    }

    EnvironmentLight::EnvironmentLight(const MFloat4x4& orientationIn, const Float brightnessIn) noexcept
        : orientation(orientationIn), turned(!isIdentity(orientationIn)), brightness(brightnessIn)
    {
    }

    EnvironmentLight::~EnvironmentLight() = default;

    void EnvironmentLight::setDirections(std::shared_ptr<const EnvironmentSampler> sampler) noexcept
    {
        directions = std::move(sampler);
    }

    const std::shared_ptr<const EnvironmentSampler>& EnvironmentLight::getDirections() const noexcept
    {
        return directions;
    }

    Float4 EnvironmentLight::toFrame(const Float4& direction) const noexcept
    {
        // the orientation's columns are the frame's axes: its transpose turns a world direction into their frame
        return turned ? transpose(orientation) * direction : direction;
    }

    Float3x8 EnvironmentLight::toFrame(const Float3x8& directionsIn) const noexcept
    {
        // each lane as a row vector times the orientation: its transpose times the lane
        return turned ? directionsIn * orientation : directionsIn;
    }

    Float EnvironmentLight::getBrightness() const noexcept
    {
        return brightness;
    }

    bool EnvironmentLight::black() const noexcept
    {
        return !directions || directions->black() || !(brightness > Zero<Float>());
    }

    Float3x8 EnvironmentLight::sampleDirections(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept
    {
        const auto sampled = directions->sample(xiX, xiY, densities);
        // each lane as a row vector times the transpose: the orientation times the lane
        return turned ? sampled * transpose(orientation) : sampled;
    }

    Float8 EnvironmentLight::density(const Float3x8& directionsIn) const noexcept
    {
        return black() ? Zero<Float8>() : directions->density(toFrame(directionsIn));
    }

    Float EnvironmentLight::density(const Float4& direction) const noexcept
    {
        return black() ? Zero<Float>() : directions->density(toFrame(direction));
    }

    Float EnvironmentLight::irradiance(const Float4& normal) const noexcept
    {
        return black() ? Zero<Float>() : brightness * directions->irradiance(toFrame(normal));
    }
}
