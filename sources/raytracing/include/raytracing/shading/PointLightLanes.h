#pragma once

#include "spectral/spectrum.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;
    struct SceneIntersection;

    // The scene's plain point lights (no radius, no box, not directional) component-wise in blocks of 8, in
    // SceneShader::getLights() order: light i is lane i % 8 of block i / 8. SceneShader::sampleLighting takes the
    // lights' directions, distances and cosines at a hit from them, 8 lights at a time in SIMD lanes: for the lights it
    // shades and for its picks among many point lights by their unshadowed diffuse light. Lights of the other kinds
    // have no lane (isPlain) and go one by one.
    class PointLightLanes
    {
    public:
        using SpectrumList = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>;

        static constexpr ASizeT BlockSize = Float3x8::SIZE_SOA;

        // How 8 lights light an intersection, one light per lane: the unit directions to them, their distances,
        // Lambert's cosines to the smoothed normal, the cosines attenuated over the squared distances, and these times
        // the lights' emittance summed over the wavelengths (the weights of the picks among them). Bit i of lit is set
        // where lane i holds a plain point light that lights the intersection: not behind the surface, not below the
        // cutoff. The other lanes' values mean nothing.
        struct Incidence
        {
            Float3x8 directions;
            Float8 distances;
            Float8 diffuseIntensities;
            Float8 attenuatedDiffuseIntensities;
            Float8 pickWeights;
            UInt_32 lit;
        };

        // No lights
        PointLightLanes();

        // The lights with their emitted spectra (SpectralContext::lightEmittance)
        PointLightLanes(const std::vector<std::unique_ptr<LightInfo>>& lights, const SpectrumList& lightEmittance);

        // Whether the light is a plain point light, which the lanes cover
        bool isPlain(ASizeT lightIndex) const noexcept;

        // Whether any of the lights firstLight to firstLight + 7 is one (firstLight a multiple of BlockSize)
        bool anyPlain(ASizeT firstLight) const noexcept;

        // The incidence of the lights firstLight to firstLight + 7 (firstLight a multiple of BlockSize) at the
        // intersection, as SceneShader::pointLightIncidence tells it for one light, apart from it by rounding
        Incidence incidence(
            ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff
        ) const noexcept;

        // The weights of the picks among these lights alone: incidence's pickWeights in weights (aligned for 8 lanes)
        // and its lit bits
        UInt_32 pickWeights(
            ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff,
            Float* weights
        ) const noexcept;

    private:
        // 8 lights: their positions, the sums of their emittance over the wavelengths, and a bit per lane that holds
        // a plain point light
        struct Block
        {
            Float3x8 positions;
            Float8 emittanceSums;
            UInt_32 plain;

            Block();
        };

        std::vector<Block, AlignedAllocator<Block>> blocks;
    };
}
