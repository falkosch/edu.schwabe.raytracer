#pragma once

#include "AmbientLightModel.h"
#include "GlowingForm.h"
#include "LightModel.h"
#include "form_compilation.h"

#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/SpotGobo.h>

#include <memory>
#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The colour in linear sRGB at luminance 1: what a light's brightness scales. Zero for a colour without luminance
    // (black).
    Float3 unitLuminanceColor(const Color& color) noexcept;

    // The light's gel as a transmission per linear sRGB channel, within [0, 1] (w 0): (1, 1, 1) without one
    Float4 gelTransmission(const LightModel& light) noexcept;

    // The area of a box light's emitting faces (LightModel::faceBit) at the full size
    [[nodiscard]] Float emittingArea(const Float3& size, UInt_32 emittingFaces) noexcept;

    // The luminance the raytracer's light emits for the model's brightness (LightModel): the intensity of a point or
    // sphere light (pi times the brightness), the radiance of a box light's faces (pi times the brightness times 4 over
    // their area: the light of a point light spread over them), the irradiance of a directional light (pi times the
    // brightness), the radiance of a spot light's emitter (pi times the brightness over its area: its intensity along
    // the axis that of a point light) or a point emitter's intensity along the axis (pi times the brightness). The mesh
    // is that of a form light's form, which the resources hold, the meshes those its CSG form's operands name (also
    // below).
    [[nodiscard]] Float emittedLuminance(
        const LightModel& light, const raytracer::Mesh* mesh = nullptr, const MeshLookup& meshes = nullptr
    );

    // The scale of a form light's glowing object: at least some along every axis, a mesh fitted to its size
    Float3 formScale(const LightModel& light, const raytracer::Form& form) noexcept;

    // The raytracer's shape of a disc or tube light: its axis the rotated y axis (the disc's front, the tube's
    // length), u the rotated x axis, its radius and half its length
    [[nodiscard]] raytracer::ShapeLightGeometry compileShape(const LightModel& light) noexcept;

    // The raytracer's luminaire of a spot light: its axis towards the target (down without one), its sides u level
    // with the horizon (up x axis; -x for a spot aimed straight up or down) and v = axis x u, rolled about the axis,
    // the emitter's and the shutter's half sizes, the length, the honeycomb's slope, the shutter's tilt, the lens's
    // power (its focus along the axis), the barn doors, the mirrored hull and the gobo's placement (the gel is any
    // light's: compileLight)
    [[nodiscard]] raytracer::SpotLightGeometry compileSpot(const LightModel& light);

    // The rotation in degrees about x, y and z (in the order ObjectGeometry::rotate applies them) that turns the model's
    // axes into a spot's frame: x along tangentU, y along the axis (out of the shutter), z along -tangentV (x cross y),
    // so that a form around the y axis lines up with the spot's emitter and shutter
    Float3 spotRotation(const raytracer::SpotLightGeometry& spot) noexcept;

    // That of any such frame: x along tangentU, y along the axis, z along x cross y
    Float3 frameRotation(const Float4& axis, const Float4& tangentU) noexcept;

    // A photometric light's opening as the raytracer's shape, flat across the light's axis, its side u along the
    // profile's plane C = 0: a rectangle or an ellipse of the model's size, or the luminous opening of the profile's
    // file (its length along u, its width along v) at the model's scale; glowing from its back too where the profile
    // sends light there. None for a point: a light without an opening, a profile whose file gives none (or that
    // isn't there), another type of light.
    [[nodiscard]] std::optional<raytracer::ShapeLightGeometry>
    compileOpening(const LightModel& light, const raytracer::PhotometricProfile* profile) noexcept;

    // The radiance (linear sRGB, w 0) a photometric light's opening shows through its gel, per what its profile makes
    // of it by the direction (PhotometricLightGeometry::radianceFactors): the intensity in the brightest direction
    // (pi times the brightness) over the area of one of its sides
    Float4 openingEmitterRadiance(const LightModel& light, const raytracer::ShapeLightGeometry& opening) noexcept;

    // How bright a spot light lights a white surface facing it on its axis at the distance 1 from the shutter, in the
    // units of its brightness: the part of the emitter seen through the shutter there, the light of a mirrored hull's
    // bounces, the honeycomb's transmission, the gel's share of the luminance and the gobo's (where the gobo of its
    // image is given; as without one otherwise)
    [[nodiscard]] Float spotAxisBrightness(
        const LightModel& light, const std::shared_ptr<const raytracer::SpotGobo>& gobo = nullptr
    );

    // The raytracer's light: placement and emittance; spectral colours keep their spectrum (EmitterKind: a lamp's or a
    // narrow band's as a banded spectrum), the others emit linear sRGB; a gel its transmission (LightInfo::gel). A
    // form light whose form can't be a light's (a mesh of too many faces, a plane, a CSG form that isn't finite or
    // whose surface takes too many facets, none) emits nothing: there are no shadow rays to it (a mesh and a CSG form
    // with a glowingForm still glow). A photometric light takes its profile, which the resources hold (without it, it
    // lights nothing), and with an opening (compileOpening) the opening's shape: its emittance is then the radiance
    // openingEmitterRadiance tells.
    [[nodiscard]] raytracer::LightInfo compileLight(
        const LightModel& light, const raytracer::Mesh* mesh = nullptr, const MeshLookup& meshes = nullptr,
        const std::shared_ptr<const raytracer::PhotometricProfile>& profile = nullptr
    );

    // The radiance (linear sRGB, w 0) the glowing object of a light shows, through its gel (a spot's opening: its
    // emitter's, seen through it by the direction; none for a point emitter); zero for lights without one
    Float4 emitterRadiance(
        const LightModel& light, const raytracer::Mesh* mesh = nullptr, const MeshLookup& meshes = nullptr
    );

    // That of a box, disc, tube or form light whose emitting area is known (a form light's FormLightGeometry's, its
    // GlowingForm's): what a point light of its brightness sends, spread over the area
    Float4 areaEmitterRadiance(const LightModel& light, Float emittingArea) noexcept;

    // A form light's CSG form as one that only glows, for where its surface takes too many facets for a light's
    // shape (compileLight gives it no FormLightGeometry): the form and the area of the facets of GlowDetail steps
    // that stand for it, placed as the light places it. None for other forms, and for a CSG form without such facets
    // (one that isn't finite, a layer of more operands than csgFacets takes, an operand that doesn't compile).
    [[nodiscard]] std::optional<GlowingForm> glowingForm(const LightModel& light, const MeshLookup& meshes = nullptr);

    // The steps around a full turn of the facets a glowing form's area comes from
    inline constexpr ASizeT GlowDetail = 96;

    // The radiance (linear sRGB, w 0) of the ambient light
    Float4 ambientRadiance(const AmbientLightModel& ambient) noexcept;
}
