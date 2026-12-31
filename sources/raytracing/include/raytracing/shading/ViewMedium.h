#pragma once

#include "spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    class ObjectShader;
    class SceneShader;
    struct SpectralContext;

    // What the camera is in: water it has dived into, a block of glass, or nothing but air. Its rays then start as
    // those that a surface has sent into the object (they meet its back faces, where they leave it), and what they show
    // has come through it
    class ViewMedium final
    {
    public:
        // Air
        ViewMedium() noexcept = default;

        // Of the objects that are filled with something that lets light through, the one around the point: the
        // innermost, whose surface over the point is the nearest
        [[nodiscard]] static ViewMedium around(const SceneShader& scene, const Float4& point) noexcept;

        // The object, null in air
        [[nodiscard]] const ObjectShader* getObject() const noexcept;

        // The faces that the camera's rays don't see (RayCast::cullingMask): those of the orientation, or in an object
        // the front ones
        [[nodiscard]] Float4::VectorBoolType cullingMask(Int cullingOrientation) const noexcept;

        // The share of the light that passes from as far as the ray sees to the camera, per wavelength
        [[nodiscard]] spectral::SpectralVector
        passing(Float distance, const SpectralContext& spectralContext) const noexcept;

    private:
        const ObjectShader* object{};
    };
}
