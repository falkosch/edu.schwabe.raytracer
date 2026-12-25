#pragma once

#include "../geometry/SurfaceDifferentials.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How wide a ray is (Amanatides 1984; Akenine-Moeller et al. 2021, "Improved Shader and Texture Level of Detail
    // Using Ray Cones"): the part of the scene that it stands for, a pixel's sub-sample or a sample's share of a lobe.
    // Textures are filtered over its footprint on the surface it hits (HDRImage::sampleFiltered). A cone without extent
    // (the default) filters nothing: the textures are sampled at the ray's point.
    struct [[nodiscard]] RayCone
    {
        // The widest a lobe's sample spreads a cone (radians): a sample of a small density stands for much of the
        // hemisphere, where a cone's footprint means little
        static constexpr auto MaxLobeSpread = static_cast<Float>(1);

        // The diameter at the ray's origin, and how much it grows per unit of the way (about the cone's whole angle).
        // Below 0 where the cone narrows (behind a concave mirror, in a lens)
        Float width;
        Float spread;

        // The number of a lobe's samples per solid angle around the ray, which is one of them; 0: it is none. Most
        // samples meet no texture, so what this adds to the spread is worked out where the cone is taken along the ray
        // (angle)
        Float samplesPerSolidAngle;

        RayCone() noexcept;

        RayCone(Float width, Float spread) noexcept;

        [[nodiscard]] bool hasExtent() const noexcept;

        // The spread with the ray's share of the lobe it is a sample of
        [[nodiscard]] Float angle() const noexcept;

        // The cone that goes on from that far along the ray; beyond its narrowest point it widens again
        [[nodiscard]] RayCone after(Float distance) const noexcept;

        // The cone from the surface on where it reflects (as a mirror) or refracts (eta: the index of the side it comes
        // from per that of the side it goes to). curvature: the surface's mean curvature seen from the side the ray
        // comes from (SurfaceDifferentials), cosine: of the ray's angle to the normal (above 0), refractedCosine: the
        // refracted ray's. To first order, the same in every direction around the ray
        [[nodiscard]] RayCone reflected(Float curvature, Float cosine) const noexcept;
        [[nodiscard]] RayCone
        refracted(Float eta, Float curvature, Float cosine, Float refractedCosine) const noexcept;

        // The cone of one of a lobe's samples, whose directions have the density (per solid angle) there: it stands for
        // its share of the directions besides its own spread (Colbert and Krivanek 2007, "GPU-Based Importance
        // Sampling"). A cone without extent stays without
        [[nodiscard]] RayCone withLobeShare(ASizeT samples, Float density) const noexcept;

        // The footprint in texture coordinates of the cone at its origin, on a surface there with the unit normal:
        // two conjugate diameters of its ellipse, (u1, v1, u2, v2), as HDRImage::sampleFiltered takes them. direction:
        // the ray's unit direction
        [[nodiscard]] Float4 footprint(
            const Float4& direction, const Float4& normal, const SurfaceDifferentials& differentials
        ) const noexcept;
    };
}
