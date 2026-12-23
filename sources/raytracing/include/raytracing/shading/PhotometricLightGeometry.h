#pragma once

#include "raytracing/shading/PhotometricSolid.h"

#include <vectorization.h>

#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    class PhotometricProfile;

    // A photometric light (LightInfo::photometric): a point light whose intensity follows a measured profile, its
    // axis (type C's nadir) along the axis, its C = 0 plane through tangentU, C = 90 through tangentV; a type B or A
    // profile's side (to the right as the beam goes) along -tangentU, up along tangentV. The light's emittance is its
    // intensity in its brightest direction with the lamp's full output; without a profile it lights none.
    //
    // With a size (the light has a LightInfo::shape too: a rectangle or an ellipse across the axis, its opening), each
    // point of the opening sends the profile's distribution: its radiance towards a direction is the intensity there
    // per the opening's area projected onto the direction, so that the light far away is the profile's. The light's
    // emittance is then the intensity in the brightest direction per the opening's area, and radianceFactors what the
    // direction makes of it. The opening glows from its front (along the axis), and from its back where the profile
    // sends light there (PhotometricProfile::lightsBehind).
    //
    // With a solid (an opening with a height; the light has a LightInfo::form, its convex form), the area is the
    // solid's seen from the direction (PhotometricSolid), the emittance the peak intensity per its area seen along the
    // axis: its sides glow too.
    struct PhotometricLightGeometry
    {
        Float4 axis;
        Float4 tangentU;
        Float4 tangentV;
        std::shared_ptr<const PhotometricProfile> profile;

        // The lamp's output by the luminaire's tilt (PhotometricProfile::tiltFactor): 1 for all of it
        Float tiltFactor;

        // an opening with a height
        std::optional<PhotometricSolid> solid;
        // The least an opening shows of its emittance, where the profile sends less (a luminaire's diffuser, which
        // still glows from the side): what is seen of it (shownFactor), not the light it sends; 0 for none
        Float glow;

        // Aimed down (-y), C = 0 along x, without a profile
        PhotometricLightGeometry() noexcept;

        // Takes the profile, and its lamp's output for the axis's angle from straight down (-y)
        void setProfile(std::shared_ptr<const PhotometricProfile> loaded) noexcept;

        // The share of the peak intensity the light sends in the unit direction (out of the light)
        [[nodiscard]] Float factor(const Float4& direction) const noexcept;

        // An opening's radiance towards 8 unit directions (out of the light), one per lane, per the peak intensity over
        // its area: the share of the peak intensity over the cosine to the axis, the cosine's magnitude at least
        // PhotometricProfile::MinOpeningCosine (the projected area goes to 0 at grazing directions); a solid's over
        // its area seen from the direction per that along the axis
        [[nodiscard]] Float8 radianceFactors(const Float3x8& directions) const noexcept;

        // That towards one direction
        [[nodiscard]] Float radianceFactor(const Float4& direction) const noexcept;
        // What the opening's glowing object shows towards a direction: that, or its glow where that is more
        [[nodiscard]] Float shownFactor(const Float4& direction) const noexcept;

        // The share of the peak intensity that a flat opening's radiance leaves out towards the unit direction: the
        // profile's share times 1 - |cosine| / MinOpeningCosine within that cosine to the axis, 0 elsewhere and for a
        // solid. The opening's middle sends it as a point (SceneShader::sampleLighting), so that the light far away
        // is the profile's at grazing directions too
        [[nodiscard]] Float restFactor(const Float4& direction) const noexcept;

        // Whether restFactor may be above 0 for a vector of any length (its w ignored): a flat opening whose profile
        // sends light near its plane (PhotometricProfile::lightsEdgeOn), and the vector within MinOpeningCosine of
        // that plane, by the squared cosine, without a root or a division
        [[nodiscard]] bool mayHaveRest(const Float4& vector) const noexcept;

        // The most it gets in any direction: 0 without a profile
        [[nodiscard]] Float radianceBound() const noexcept;
    };
}
