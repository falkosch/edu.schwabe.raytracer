#pragma once

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    class PhotometricProfile;

    // A photometric light (LightInfo::photometric): a point light whose intensity follows a measured profile, its
    // axis (type C's nadir) along the axis, its C = 0 plane through tangentU, C = 90 through tangentV; a type B or A
    // profile's side (to the right as the beam goes) along -tangentU, up along tangentV. The light's emittance is its
    // intensity in its brightest direction with the lamp's full output; without a profile it lights none.
    struct PhotometricLightGeometry
    {
        Float4 axis;
        Float4 tangentU;
        Float4 tangentV;
        std::shared_ptr<const PhotometricProfile> profile;

        // The lamp's output by the luminaire's tilt (PhotometricProfile::tiltFactor): 1 for all of it
        Float tiltFactor;

        // Aimed down (-y), C = 0 along x, without a profile
        PhotometricLightGeometry() noexcept;

        // Takes the profile, and its lamp's output for the axis's angle from straight down (-y)
        void setProfile(std::shared_ptr<const PhotometricProfile> loaded) noexcept;

        // The share of the peak intensity the light sends in the unit direction (out of the light)
        [[nodiscard]] Float factor(const Float4& direction) const noexcept;
    };
}
