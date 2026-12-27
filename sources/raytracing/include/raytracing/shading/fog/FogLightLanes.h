#pragma once

#include "FogLight.h"
#include "FogWay.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The lights of the fog 8 at a time: how much of the light of each a ray's fog scatters towards the ray's origin at
    // most, about, before a row of strata (FogRow) tells it better. For those of which few count in a ray: the glowing
    // objects that are no lights (SceneShader::getGlows), most of them small and dim (eyes, buttons, embers), whose
    // halos show in few rays, all the lights in a diffuse ray, which takes one sample, and those of a fog of many
    // lights (a city's lamps).
    class FogLightLanes
    {
    public:
        FogLightLanes() noexcept = default;

        // scattering: the most that the fog scatters into one direction, per its density (a volume's albedo times its
        // phase function's peak); evenShare: what it scatters on the mean over a ray that passes a light, per that
        FogLightLanes(std::vector<FogLight> lights, Float scattering, Float evenShare);

        [[nodiscard]] ASizeT size() const noexcept;

        [[nodiscard]] const FogLight& operator[](ASizeT index) const noexcept;

        // The light of the 8 lights from the first on (a multiple of 8; 0 beyond the last), summed over the wavelengths
        // (FogLight::brightness); a distant light, which has no center, as if it had one here: not for those
        [[nodiscard]] Float8
        brings(ASizeT first, const Ray& ray, const FogWay::Segments& segments) const noexcept;

        // About what they bring rather than at most, from what brings() gives: with the phase function's mean and what
        // the fog lets through from where the ray passes the light
        [[nodiscard]] Float8
        expects(ASizeT first, const Ray& ray, const FogWay& way, const Float8& brought) const noexcept;

        // At least what brings() gives, by the lights' distances from the ray alone, several times faster; density: the
        // segments' (densityOf)
        [[nodiscard]] Float8 bringsAtMost(ASizeT first, const Ray& ray, Float density) const noexcept;

        // The most that the segments' mean densities add up to where the ray sees a light all the way around
        [[nodiscard]] static Float densityOf(const FogWay::Segments& segments) noexcept;

    private:
        struct Block
        {
            Float3x8 centers;
            Float8 sizesSquared;
            Float8 brightness;
        };

        // The distances of the 8 lights' centers from the ray, with their sizes, and how far along the ray they are
        // nearest
        struct Distances
        {
            Float8 across;
            Float8 along;
        };

        [[nodiscard]] static Distances distancesOf(const Block& block, const Ray& ray) noexcept;

        std::vector<FogLight> lights;
        std::vector<Block, AlignedAllocator<Block>> blocks;
        Float scattering{};
        Float evenShare{};
    };
}
