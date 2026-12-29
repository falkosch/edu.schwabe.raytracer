#pragma once

#include "spectral/spectrum.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;
    struct SceneIntersection;

    // The scene's plain point lights (no radius, no box, not directional, or a spot light with a point emitter behind a
    // shutter without tilt, lens or barn doors)
    // component-wise in blocks of 8, in SceneShader::getLights() order: light i is lane i % 8 of block i / 8.
    // SceneShader::sampleLighting takes the lights' directions, distances and cosines at a hit from them, 8 lights at a
    // time in SIMD lanes: for the lights it shades and for its picks among many point lights by their unshadowed
    // diffuse light. A spot's lane is its emitter's, its light a hard-edged cone (SpotLightGeometry::
    // pointEmitterFactor); blocks without spots skip that. Lights of the other kinds have no lane (isPlain) and go one
    // by one.
    class PointLightLanes
    {
    public:
        using SpectrumList = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>;

        static constexpr ASizeT BlockSize = Float3x8::SIZE_SOA;

        // How 8 lights light an intersection, one light per lane: the unit directions to them, their distances, the
        // distances where their shadow rays end (a spot's at its shutter, the others' at the light), Lambert's cosines
        // to the smoothed normal, the cosines attenuated over the squared distances (a spot's times its cone's share),
        // and these times the lights' emittance summed over the wavelengths (the weights of the picks among them). Bit
        // i of lit is set where lane i holds a plain point light that lights the intersection: not dark, not behind the
        // surface, inside a spot's cone, not below the cutoff. The other lanes' values mean nothing.
        struct Incidence
        {
            Float3x8 directions;
            Float8 distances;
            Float8 shadowDistances;
            Float8 diffuseIntensities;
            Float8 attenuatedDiffuseIntensities;
            Float8 pickWeights;
            UInt_32 lit{};
        };

        // No lights
        PointLightLanes() noexcept;

        // The lights with their emitted spectra (SpectralContext::lightEmittance)
        PointLightLanes(const std::vector<std::unique_ptr<LightInfo>>& lights, const SpectrumList& lightEmittance);

        // How many of the lights come from a point or a direction, not from an area of their own (a box, a shape, a
        // form, a spot's emitter): those that SceneShader::sampleLighting picks among, with the sphere lights where
        // these take no shadow rays of their own
        [[nodiscard]] ASizeT pointLightCount(bool withSpheres) const noexcept;

        // Whether the light is a plain point light, which the lanes cover
        [[nodiscard]] bool isPlain(ASizeT lightIndex) const noexcept;

        // Whether any of the lights firstLight to firstLight + 7 is one (firstLight a multiple of BlockSize)
        [[nodiscard]] bool anyPlain(ASizeT firstLight) const noexcept;

        // A bit per lane of the lights firstLight to firstLight + 7 that holds a spot (firstLight a multiple of
        // BlockSize)
        [[nodiscard]] UInt_32 spotLanes(ASizeT firstLight) const noexcept;

        // The incidence of the lights firstLight to firstLight + 7 (firstLight a multiple of BlockSize) at the
        // intersection, as SceneShader::pointLightIncidence tells it for one light, apart from it by rounding: written
        // into the caller's block (returned, its copy into the block that SceneShader::sampleLighting keeps took 2.4 %
        // of the Procedural scene's render)
        void incidence(
            ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff,
            Incidence& result
        ) const noexcept;

        // The weights of the picks among these lights alone: incidence's pickWeights in weights and its lit bits
        [[nodiscard]] UInt_32 pickWeights(
            ASizeT firstLight, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff,
            Float8& weights
        ) const noexcept;

    private:
        // 8 lights: their positions (a spot's emitter's), the sums of their emittance over the wavelengths, and a bit
        // per lane that holds a plain point light, in shining only those that emit any light. The spots among them:
        // their axes and tangents, lengths, the half sizes of their shutters (a disc's radius in both) and their
        // honeycombs' slopes, 1 in spotFlags and, for a disc shutter, in discFlags, and a bit per lane that holds a
        // spot.
        struct Block
        {
            Float3x8 positions;
            Float8 emittanceSums;

            Float3x8 axes;
            Float3x8 tangentsU;
            Float3x8 tangentsV;
            Float8 lengths;
            Float8 shutterHalfU;
            Float8 shutterHalfV;
            Float8 honeycombSlopes;
            Float8 spotFlags;
            Float8 discFlags;

            UInt_32 plain;
            UInt_32 shining;
            UInt_32 spots;

            Block() noexcept;
        };

        std::vector<Block, AlignedAllocator<Block>> blocks;
        ASizeT pointLights{};
        ASizeT sphereLights{};
    };
}
