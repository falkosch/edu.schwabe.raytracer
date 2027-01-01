#pragma once

#include "EmitterKind.h"
#include "FormLightGeometry.h"
#include "LightShade.h"
#include "LightSurface.h"
#include "PhotometricLightGeometry.h"
#include "ShapeLightGeometry.h"
#include "SpotLightGeometry.h"

#include "spectral/CumulativeSpectrum.h"
#include "spectral/TabulatedSpectrum.h"

#include "../common/RGBS.h"
#include "../geometry/ObjectGeometry.h"

#include <limits>
#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    // Lighting info for emission. A point light (the default) at the position emits its emittance as an intensity: a
    // surface at the distance d gets the irradiance emittance * cos / d^2 (inverse square).
    struct LightInfo
    {
        Float4 position;
        RGBS emittance; // used when kind == RGB; ignored otherwise

        // Zero for a point or sphere light. Otherwise a box light: half the size of a box around the position along its
        // axes, the columns of orientation. Its emitting faces (emittingFaces) emit the light's spectrum as their
        // radiance (per area and solid angle, not an intensity): the irradiance is the faces' form factor, their
        // shadows are soft (up to areaLightRays shadow rays). A zero component gives a rectangle, emitting from
        // its two sides. Show it by an emissive box of the same placement, marked by ObjectShader::setLightEmitter, as
        // with sphere lights.
        Float4 halfExtents;
        MFloat4x4 orientation;

        // Zero for a point, sphere or box light. Otherwise a directional light, a distant one like the sun: the unit
        // direction towards it, the same from every point (the position is unused). Its emittance is its irradiance on
        // a surface facing it, without falloff. Its angular radius (setAngularRadius, in radians; 0 for a delta light)
        // gives soft shadows (up to areaLightRays shadow rays into its cone) and widens its highlight (Karis 2013). It
        // has no emitter that mirrors could show, unless it shows its disc.
        Float4 direction;

        // A directional light's disc shows in the background (SceneShader::directionalDiscs: its emittance spread
        // evenly over its cone) to the rays that aren't glossy, and mirrors reflect it there instead of taking its
        // highlight: the sun of a sky, or one of the scene's own. Off by default.
        bool showsDisc;

        // The background draws its disc by itself (a moon with its phase, sky::Heavens): mirrors reflect that, not
        // taking its highlight, as with a disc that shows
        bool drawnByBackground{};

        // The share of its disc that shows, while a moon or a nearer sun hides the rest: the emittance comes from that
        // share alone
        Float discShown{One<Float>()};

        // How far away its disc is: nearer ones hide it, and the background's moons (Shader::passesDiscs). In any unit
        // that all share; infinite by default
        Float discDistance{std::numeric_limits<Float>::infinity()};

        // Its disc is a sun's: darker and redder towards its rim (SpectralContext::discRadiance, by the Sun's limb
        // darkening, HosekWilkieSky::limbDarkening, also for a star of another temperature, whose own curve differs:
        // a cooler one's is steeper), its mean and so its light what they are without. Off: evenly bright
        bool limbDarkened{};

        // A sky's sun (SkyShader::sun): what follows the daylight late takes the sun of its own time instead
        // (SkyCourse)
        bool ofSky{};

        // 0 for a point light. Otherwise a spherical area light of this radius around the position: shadow rays to
        // points spread over its cap visible from the intersection give soft shadows. Show it by an emissive sphere of
        // the same center and radius, marked by ObjectShader::setLightEmitter with this light: mirrors reflect that
        // sphere, rough surfaces get the light's highlight from the shadow rays and from the glossy reflection rays
        // that find the sphere, weighed against each other (multiple importance sampling; without shadow rays, from
        // the center with the lobe widened by the light's size, and the glossy rays skip the sphere).
        Float radius;

        // The faces of a box light that emit, faceBit(axis, positive) for each: the face at +halfExtents[axis] (or
        // at -halfExtents[axis]) along the axis-th column of orientation.
        UInt_32 emittingFaces;

        // Empty for the other lights. Otherwise a spot light (no radius, box or direction): its position is the
        // shutter's center, its emittance the emitter's radiance, or a point emitter's intensity along the axis. Its
        // light comes through the part of the opening that sees the emitter (SpotLightPatch, soft shadows by up to
        // areaLightRays shadow rays), a point emitter's in a hard-edged cone. Its emitter object is its opening
        // or housing, which glows by the direction (SpotLightGeometry::openingView).
        std::optional<SpotLightGeometry> spot;

        // Empty for the other lights. Otherwise a disc or tube light (no radius, box, direction or spot): its position is
        // the shape's center, its emittance the shape's radiance. Its light is the shape's outline seen from the point
        // (SpotLightPatch, soft shadows by up to areaLightRays shadow rays); its emitter object is the shape. With
        // photometric set too, the shape (a rectangle or an ellipse) is a photometric light's opening.
        std::optional<ShapeLightGeometry> shape;

        // Empty for the other lights. Otherwise a form light (no radius, box, direction, spot or shape): its position
        // is the form's center, its emittance the form's radiance, soft shadows by up to areaLightRays shadow
        // rays; its emitter object is the form. A form that isn't convex needs it: its parts hide each other as any
        // object does.
        std::optional<FormLightGeometry> form;

        // Empty for the other lights. Otherwise a photometric light: a point light at the position whose emittance is
        // its intensity in its brightest direction, sent by its measured profile in the others; or, with a shape, one
        // with a size: the shape its opening, the emittance the intensity in its brightest direction per the opening's
        // area, the opening's radiance by the direction (PhotometricLightGeometry::radianceFactors)
        std::optional<PhotometricLightGeometry> photometric;

        EmitterKind kind;
        Float temperatureKelvin; // used when kind == Blackbody
        Float intensity; // raw multiplier on the SPD (pre-normalized by factories)
        std::shared_ptr<const spectral::TabulatedSpectrum> spectrum; // used when kind == Tabulated
        std::shared_ptr<const spectral::CumulativeSpectrum> bands; // used when kind == Banded

        // A colour gel in front of the light: its transmission per linear sRGB channel ((1, 1, 1) for none, w 0). The
        // light's spectrum takes its reflectance spectrum (SpectralContext), the glowing object's radiance its colour
        Float4 gel;

        // A measured gel's transmittance by wavelength (a colour picked as a spectrum), which the light's spectrum
        // takes instead of gel's reflectance spectrum; gel is its colour under D65. Null for none
        std::shared_ptr<const spectral::CumulativeSpectrum> gelSpectrum;

        // Images on a box, disc, tube or form light's glowing surface (not a photometric opening's), a honeycomb in
        // front of it or a falloff of its glow: a factor of its radiance by the point and the direction, which the
        // shadow rays' samples carry and its emitter object shows. Null for none
        std::shared_ptr<const LightSurface> surface;

        // How much it radiates in all, per what it does from 350 to 1100 nm, the range of the spectra: a filament sends
        // most of its power beyond, the sun a fifth. For the warmth that its light brings (radiometer)
        Float infrared{One<Float>()};

        // The sun's behind the air (ASTM G173's direct light)
        static constexpr auto SunInfrared = static_cast<Float>(1.25);

        // How much of a directional light reaches each point past what stands far before it: a sky's clouds. Null for
        // all of it
        std::shared_ptr<const LightShade> shade{};

        // Its place among the scene's lights (SceneShader::getLights), set by who puts it there, so that a hit on its
        // glowing object finds its spectrum without a search (SceneShader::lightIndexOf, which checks it and searches
        // where it isn't set or stale); NoIndex by default
        static constexpr ASizeT NoIndex = ~ASizeT{};
        ASizeT index{NoIndex};

        static constexpr UInt_32 AllFaces = 0x3fu;

        // The bit of a box light's face in emittingFaces: axis 0, 1, 2 of the box, the positive or negative side
        [[nodiscard]] static constexpr UInt_32 faceBit(const ASizeT axis, const bool positive) noexcept
        {
            return 1u << (2u * static_cast<UInt_32>(axis) + (positive ? 1u : 0u));
        }

        // The index of a box light's face among its texture's images (LightSurface): its bit's
        [[nodiscard]] static constexpr ASizeT faceIndex(const ASizeT axis, const bool positive) noexcept
        {
            return 2 * axis + (positive ? 1 : 0);
        }

        LightInfo() noexcept;

        // A box light (halfExtents), not a point or sphere light
        [[nodiscard]] bool isBox() const noexcept;

        // A directional light (direction)
        [[nodiscard]] bool isDirectional() const noexcept;

        // A directional light's angular radius in radians, and its sine and cosine, which every hit takes: computed
        // when the radius is set
        void setAngularRadius(Float radians) noexcept;
        [[nodiscard]] Float angularRadius() const noexcept;
        [[nodiscard]] Float angularRadiusSine() const noexcept;
        [[nodiscard]] Float angularRadiusCosine() const noexcept;
        // The solid angle of its cone, 4 pi sin^2(radius / 2) (without 1 - cos, which loses a small sun's digits)
        [[nodiscard]] Float angularSolidAngle() const noexcept;

        // A spot light (spot)
        [[nodiscard]] bool isSpot() const noexcept;

        // A disc or tube light (shape)
        [[nodiscard]] bool isShape() const noexcept;

        // A form light (form)
        [[nodiscard]] bool isForm() const noexcept;

        // A photometric light (photometric)
        [[nodiscard]] bool isPhotometric() const noexcept;

        // Whether a gel colours the light
        [[nodiscard]] bool hasGel() const noexcept;

        // `brightness` is calibrated against the same Y convention as spectrumToXYZ:
        // brightness=X produces a spectrum whose Y component is X, equivalent in
        // perceived luminance to an RGB(X, X, X) light (D65 of luminance X, spectral::rgbToIlluminant).
        // Two lights with the same brightness look equally bright regardless of color.
        [[nodiscard]] static LightInfo blackbody(Float temperatureKelvin, Float brightness) noexcept;
        [[nodiscard]] static LightInfo d65(Float brightness) noexcept;
        [[nodiscard]] static LightInfo illuminantA(Float brightness) noexcept;
        // A spectrum of luminance 1 (CumulativeSpectrum's factories make it so) scaled by the brightness: lamps, narrow
        // bands
        [[nodiscard]] static LightInfo
        banded(std::shared_ptr<const spectral::CumulativeSpectrum> bands, Float brightness) noexcept;

    private:
        Float angularRadiusRadians;
        Float angularSine;
        Float angularCosine;
        Float coneSolidAngle;
    };
}
