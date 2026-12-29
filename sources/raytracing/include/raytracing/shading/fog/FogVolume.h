#pragma once

#include "FogShape.h"

#include <primitives.h>
#include <vectorization.h>

#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    class Form;
    class FormDepth;

    // A volume of fog (Fog, SceneShader::setFog): air that takes light away from the rays through it and scatters the
    // lights' light towards them. It has no surface and casts no hard shadow. Where volumes overlap, their fogs add up.
    //
    // The density at a point is 1 per distance (the light falls to 1/e over it), times what the height leaves, what the
    // soft edge leaves and the wisps' factor.
    struct FogVolume
    {
        FogShape shape;

        // The way over which the light falls to 1/e in the fog at its full density (the mean free path); infinite for
        // no fog
        Float distance;

        // The share of the light it takes that it scatters, the rest is absorbed: linear sRGB, w 0, as a reflectance
        // (white is mist, black smoke), or one of the scene's colour spectra (SceneShader::addColorSpectrum) with its
        // colour under D65 in albedo
        static constexpr UInt_32 NoSpectrum = ~UInt_32{};
        Float4 albedo;
        UInt_32 albedoSpectrum;

        // How much of what it takes of the light it takes of the heat that a thermal camera sees, which droplets
        // smaller than its wavelengths let pass
        Float heatShare;

        // Where it scatters the light to: Henyey and Greenstein's mean cosine in (-1, 1), 0 evenly, above it forwards
        // (mist: halos around the lights), below it back
        Float anisotropy;

        // The box or the ellipsoid: its middle, its axes as the columns of a rotation and its half sizes along them.
        // A form's place: where its origin lies, its axes and its scale along them (a form from -1 to 1 fills the box)
        Float4 center;
        MFloat4x4 orientation;
        Float4 halfExtents;

        // FogShape::Form: a solid (Form::isSolid), infinite ones too; only its spans count, no material. Null else
        std::shared_ptr<const Form> form;

        // How far the fog thins out towards the bounds, as a share of the half sizes, of a form as a share of its
        // deepest point's depth: 0 for a hard edge, 1 from the middle on
        Float softness;

        // What a form with a soft edge needs to know of its depth (FormDepth, of the same form): without it, and for
        // an infinite form, which has no middle, the edge is hard
        std::shared_ptr<const FormDepth> formDepth;

        // Ground mist: from the base height (y) upwards the density falls to 1/e over each falloffHeight, below it
        // stays full; 0 for fog alike at every height
        Float falloffHeight;
        Float baseHeight;

        // Wisps: how much the density varies by a noise, from 0 (even) to 1 (from nothing to twice the density; the
        // mean stays), the size of the largest of them and the noise's pattern
        Float wisps;
        Float wispSize;
        UInt_32 wispSeed;

        // White fog of the distance 10 everywhere, scattering evenly
        FogVolume() noexcept;

        // Whether there is any fog in it: a finite distance above 0 and a volume (a form that is a solid)
        [[nodiscard]] bool isVisible() const noexcept;

        // Whether it has a soft edge: some softness, and a middle to thin out from
        [[nodiscard]] bool isSoftEdged() const noexcept;

        // Whether its density follows no closed form along a ray: a soft edge or wisps
        [[nodiscard]] bool isUneven() const noexcept;

        // The box around it in the world; nullopt where it has no bounds: everywhere, or in an infinite form (all
        // behind a plane), or where it has no form
        [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox> bounds() const noexcept;
    };
}
