#pragma once

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    class PhotometricProfile;

    // A photometric light (LightInfo::photometric): a point light whose intensity follows a measured profile, its
    // nadir (gamma 0) along the axis, its C = 0 plane through tangentU, C = 90 through tangentV. The light's emittance
    // is its intensity in its brightest direction; without a profile it lights none.
    struct PhotometricLightGeometry
    {
        std::shared_ptr<const PhotometricProfile> profile;
        Float4 axis;
        Float4 tangentU;
        Float4 tangentV;

        // Aimed down (-y), C = 0 along x, without a profile
        PhotometricLightGeometry();

        // The share of the peak intensity the light sends in the unit direction (out of the light)
        Float factor(const Float4& direction) const noexcept;
    };
}
