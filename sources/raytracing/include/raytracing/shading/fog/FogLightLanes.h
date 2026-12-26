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
    // halos show in few rays, and all the lights in a diffuse ray, which takes one sample.
    class FogLightLanes
    {
    public:
        FogLightLanes() noexcept = default;

        // scattering: the most that the fog scatters into one direction, per its density (a volume's albedo times its
        // phase function's peak)
        FogLightLanes(std::vector<FogLight> lights, Float scattering);

        [[nodiscard]] ASizeT size() const noexcept;

        [[nodiscard]] const FogLight& operator[](ASizeT index) const noexcept;

        // The light of the 8 lights from the first on (a multiple of 8; 0 beyond the last), summed over the wavelengths
        // (FogLight::brightness); a distant light, which has no center, as if it had one here: not for those
        [[nodiscard]] Float8
        brings(ASizeT first, const Ray& ray, const FogWay::Segments& segments) const noexcept;

    private:
        struct Block
        {
            Float3x8 centers;
            Float8 sizesSquared;
            Float8 brightness;
        };

        std::vector<FogLight> lights;
        std::vector<Block, AlignedAllocator<Block>> blocks;
        Float scattering{};
    };
}
