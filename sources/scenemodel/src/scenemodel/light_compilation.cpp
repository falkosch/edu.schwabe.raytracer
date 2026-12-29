#include "scenemodel/light_compilation.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"
#include "scenemodel/form_compilation.h"
#include "scenemodel/lamp_heat.h"
#include "scenemodel/orientation_of.h"
#include "scenemodel/spectrum_compilation.h"

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/form_facets.h>
#include <raytracing/shading/FormLightGeometry.h>
#include <raytracing/shading/SpotHullWays.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>

#include <algorithm>
#include <bit>
#include <limits>

namespace scenemodel
{
    namespace
    {
        static_assert(LightModel::AllFaces == raytracer::LightInfo::AllFaces);
        static_assert(LightModel::faceBit(1, false) == raytracer::LightInfo::faceBit(1, false));

        // The point at the position: w is 1
        Float4 position(const Float3& values) noexcept
        {
            return convert<Float4>(values, One<Float>());
        }

        // The least scale of a form light's form: one of no size has no inverse model matrix
        constexpr auto MinFormScale = static_cast<Float>(1e-4);

        // A form light's form: the model's own (a CSG form's operands with the meshes they name), or the mesh, which
        // the resources keep
        [[nodiscard]] std::shared_ptr<const raytracer::Form>
        lightForm(const LightModel& light, const raytracer::Mesh* const mesh, const MeshLookup& meshes)
        {
            if (light.form.kind == FormKind::Mesh)
            {
                return {std::shared_ptr<const raytracer::Form>(), mesh};
            }
            return compileForm(light.form, meshes);
        }

        // A form light's form around its position, scaled and rotated
        MFloat4x4 formMatrix(const LightModel& light, const raytracer::Form& form) noexcept
        {
            return vectorization::scale(orientationOf(light.rotation), formScale(light, form));
        }

        // The area of the facets, placed by the matrix
        [[nodiscard]] Float placedArea(const std::vector<primitives::Facet>& facets, const MFloat4x4& matrix) noexcept
        {
            auto area = Zero<Float>();
            for (const auto& facet : facets)
            {
                const auto firstEdge = matrix * zeroW(facet.v1 - facet.v0);
                const auto secondEdge = matrix * zeroW(facet.v2 - facet.v0);
                area += Half<Float>() * length3(cross3(firstEdge, secondEdge));
            }
            return area;
        }

        // The luminance of an area light that sends the light of a point light of the brightness in all
        [[nodiscard]] Float areaLuminance(const LightModel& light, const Float area) noexcept
        {
            return area > Zero<Float>()
                       ? Pi<Float>() * std::max(light.brightness, Zero<Float>()) * static_cast<Float>(4) / area
                       : Zero<Float>();
        }

        // That of a form light of the geometry; of a mesh that can't be a light's shape over its whole area
        [[nodiscard]] Float formLuminance(
            const LightModel& light, const std::optional<raytracer::FormLightGeometry>& geometry,
            const raytracer::Mesh* const mesh
        ) noexcept
        {
            if (geometry)
            {
                return areaLuminance(light, geometry->emittingArea);
            }
            return light.form.kind == FormKind::Mesh && mesh
                       ? areaLuminance(light, placedArea(mesh->getCoveredFacets(), formMatrix(light, *mesh)))
                       : Zero<Float>();
        }

        [[nodiscard]] bool isCSG(const FormModel& form) noexcept
        {
            return form.kind == FormKind::CSG || form.kind == FormKind::CSGLayer || form.kind == FormKind::TubePath;
        }

        [[nodiscard]] std::optional<raytracer::FormLightGeometry>
        formGeometry(const LightModel& light, const raytracer::Mesh* const mesh, const MeshLookup& meshes)
        {
            auto form = lightForm(light, mesh, meshes);
            if (!form)
            {
                return std::nullopt;
            }
            const auto matrix = formMatrix(light, *form);
            return raytracer::FormLightGeometry::of(std::move(form), matrix);
        }

        // The narrowest and the widest cut-off angles of a honeycomb, in degrees
        constexpr auto MinCutoffAngle = static_cast<Float>(0.1);
        constexpr auto MaxCutoffAngle = static_cast<Float>(89.9);

        // The samples of the emitter that spotAxisBrightness weighs a honeycomb's and a gobo's transmission by, and
        // those of the opening that it gathers a mirrored hull's light by
        constexpr ASizeT AxisSamples = 1024;

        [[nodiscard]] Float radians(const Float degrees) noexcept
        {
            return degrees * Pi<Float>() / static_cast<Float>(180);
        }

        [[nodiscard]] raytracer::SpotShape spotShape(const SpotOutlineShape shape) noexcept
        {
            return shape == SpotOutlineShape::Disc ? raytracer::SpotShape::Disc : raytracer::SpotShape::Rectangle;
        }

        // An aimed light's frame: its axis towards the target (down without one), u level with the horizon (-x for an
        // axis straight up or down), v = axis x u, both rolled about the axis
        void aimedFrame(const LightModel& light, Float4& axis, Float4& tangentU, Float4& tangentV) noexcept
        {
            const auto toTarget = convert<Float4>(light.target - light.position, Zero<Float>());
            const auto targetLengths = length3v(toTarget);
            axis = select(x(targetLengths) > Zero<Float>(), toTarget / targetLengths, -OneY<Float4>());
            const auto level = cross3(OneY<Float4>(), axis);
            const auto levelLengths = length3v(level);
            const auto u = select(x(levelLengths) > static_cast<Float>(1e-6), level / levelLengths, -OneX<Float4>());
            const auto v = cross3(axis, u);
            Float4 sines, cosines;
            sincos(Float4(light.roll * Pi<Float>() / static_cast<Float>(180)), sines, cosines);
            tangentU = multiplyAdd(u, cosines, v * sines);
            tangentV = v * cosines - u * sines;
        }

        // The least a photometric light's opening measures along a side, and the least scale of a profile's: an opening
        // has an area
        constexpr auto MinOpeningSize = static_cast<Float>(1e-4);
        constexpr auto MinOpeningScale = static_cast<Float>(1e-6);

        // The radiance of a photometric light's opening per its profile's factor: the intensity in the brightest
        // direction over the area of one side
        [[nodiscard]] Float
        openingLuminance(const LightModel& light, const raytracer::ShapeLightGeometry& opening) noexcept
        {
            const auto area = opening.emittingArea() * (opening.twoSided ? Half<Float>() : One<Float>());
            return Pi<Float>() * std::max(light.brightness, Zero<Float>()) / area;
        }

        // The nearest a lens may focus
        constexpr auto MinFocus = static_cast<Float>(1e-3);

        // The steps of the search for the largest share of a tilt that keeps the shutter in front of the emitter
        constexpr ASizeT TiltSteps = 24;

        // The cosines and sines of a tilt (degrees about u, then v) as SpotLightGeometry::shutterTilt has them
        Float4 tiltOf(const Float2& degrees, const Float share) noexcept
        {
            Float4 sines, cosines;
            sincos(convert<Float4>(degrees) * Float4(share * Pi<Float>() / static_cast<Float>(180)), sines, cosines);
            // (cos u, sin u, cos v, sin v)
            return blend<false, true, false, true>(swizzle<0, 0, 1, 1>(cosines), swizzle<0, 0, 1, 1>(sines));
        }

        // Whether the tilted shutter lies in front of the emitter's plane and the emitter behind the shutter's: the
        // outlines' deepest reach along the other's normal against the length, a hundredth of it kept free
        [[nodiscard]] bool tiltFits(const raytracer::SpotLightGeometry& spot) noexcept
        {
            const auto margin = Float4(static_cast<Float>(0.99) * spot.length);
            const auto shutterU = spot.shutterTangentU();
            const auto shutterV = spot.shutterTangentV();
            const auto normal = spot.shutterNormal();
            // the outlines' sides' slopes towards the other plane: the shutter's along the axis, the emitter's along
            // the shutter's normal (x and y: along u and v)
            const auto shutterSlopes =
                abs(Float4(dot3(shutterU, spot.axis), dot3(shutterV, spot.axis), Zero<Float>(), Zero<Float>()));
            const auto emitterSlopes =
                abs(Float4(dot3(spot.tangentU, normal), dot3(spot.tangentV, normal), Zero<Float>(), Zero<Float>()));
            const auto reach = [](const raytracer::SpotShape shape, const Float4& halfSize, const Float4& slopes)
            {
                const auto sides = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
                return shape == raytracer::SpotShape::Disc ? x(halfSize) * length3(slopes)
                                                           : dot3(halfSize * sides, slopes);
            };
            const auto shutterReach = Float4(reach(spot.shutterShape, spot.shutterHalfSize, shutterSlopes));
            const auto emitterReach = Float4(reach(spot.emitterShape, spot.emitterHalfSize, emitterSlopes));
            const auto limits = margin * Float4(One<Float>(), dot3(spot.axis, normal), Zero<Float>(), Zero<Float>());
            return allTrue(blend<false, false, true, true>(
                blend<false, true, false, false>(shutterReach, emitterReach) < limits, Zero<Float4>() <= Zero<Float4>()
            ));
        }

        // The tilt, or the largest share of it that keeps the luminaire whole (the shutter in front of the emitter)
        Float4 validTilt(raytracer::SpotLightGeometry spot, const Float2& degrees) noexcept
        {
            spot.shutterTilt = tiltOf(degrees, One<Float>());
            if (tiltFits(spot))
            {
                return spot.shutterTilt;
            }
            auto fits = Zero<Float>();
            auto fails = One<Float>();
            for (auto step = Zero<ASizeT>(); step < TiltSteps; ++step)
            {
                const auto share = Half<Float>() * (fits + fails);
                spot.shutterTilt = tiltOf(degrees, share);
                (tiltFits(spot) ? fits : fails) = share;
            }
            return tiltOf(degrees, fits);
        }

        // A disc's radius in both, or half a rectangle's size (z and w 0)
        Float4 halfSize(const SpotOutlineModel& outline) noexcept
        {
            const auto sizes = convert<Float4>(outline.size) * Half<Float4>();
            const auto radii = Float4(outline.radius, outline.radius, Zero<Float>(), Zero<Float>());
            return max(select(outline.shape == SpotOutlineShape::Disc, radii, sizes), Zero<Float4>());
        }

        // A gobo's colour (SpotLightGeometry::GoboTransmission: each channel's transmission) per its peak channel's,
        // which the weights carry: the share of the light's colour it lets pass; black where it lets nothing pass
        [[nodiscard]] Float4 goboColorPerPeak(const Float4& goboColor) noexcept
        {
            return goboColor / max(max3v(goboColor), Float4(std::numeric_limits<Float>::min()));
        }

        // The irradiance per the emitter's radiance (linear RGB) that a mirrored hull's bounces bring to a surface
        // facing the spot on its axis at the distance 1 from the shutter: from points spread evenly over the opening,
        // traced back to the emitter, the reflectance to their bounces; 0 for a black hull
        Float4 reflectedIrradiance(const raytracer::SpotLightGeometry& spot) noexcept
        {
            auto irradiance = Zero<Float4>();
            if (!spot.hasReflector())
            {
                return irradiance;
            }
            Float4 reflectancePowers[raytracer::SpotLightGeometry::MaxTracedBounces + 1];
            reflectancePowers[0] = One<Float4>();
            for (auto power = One<ASizeT>(); power <= raytracer::SpotLightGeometry::MaxTracedBounces; ++power)
            {
                reflectancePowers[power] = reflectancePowers[power - 1] * spot.hullReflectance;
            }
            const auto perSample = Float8(spot.shutterArea() / static_cast<Float>(AxisSamples));
            const auto offset = raytracer::sequenceOffset2D(Zero<UInt_32>());
            Float3x8 goboColors;
            for (auto first = Zero<ASizeT>(); first < AxisSamples; first += Float8::SIZE)
            {
                Float8 xiX, xiY;
                raytracer::sequencePoints2D(offset, first, xiX, xiY);
                const auto ways =
                    raytracer::SpotHullWays::trace(spot, spot.axis, -spot.axis, xiX, xiY, One<ASizeT>());
                const auto weights =
                    ways.NoLs * ways.openingCosines / ways.distancesSquared * ways.transmissions * perSample;
                goboColors = ways.goboColors;
                for (auto hits = ways.hits; hits != Zero<UInt_32>(); hits &= hits - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(hits));
                    const auto bounced = reflectancePowers[static_cast<ASizeT>(ways.bounces[lane])];
                    irradiance = multiplyAdd(
                        bounced * goboColorPerPeak(convert<Float4>(aos(goboColors, lane))), Float4(weights[lane]),
                        irradiance
                    );
                }
            }
            return irradiance;
        }
    }

    Float4 gelTransmission(const LightModel& light) noexcept
    {
        return light.gel ? clamp(convert<Float4>(toLinearSRGB(*light.gel)), Zero<Float4>(), zeroW(One<Float4>()))
                         : zeroW(One<Float4>());
    }

    Float3 unitLuminanceColor(const Color& color) noexcept
    {
        const auto rgb = toLinearSRGB(color);
        const auto y = luminance(rgb);
        if (!(y > Zero<Float>()))
        {
            return Zero<Float3>();
        }
        return rgb / y;
    }

    Float emittingArea(const Float3& size, const UInt_32 emittingFaces) noexcept
    {
        auto area = Zero<Float>();
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            const auto faceArea = std::max(size[(axis + 1) % 3], Zero<Float>())
                * std::max(size[(axis + 2) % 3], Zero<Float>());
            for (const auto positive : {false, true})
            {
                if ((emittingFaces & LightModel::faceBit(axis, positive)) != 0u)
                {
                    area += faceArea;
                }
            }
        }
        return area;
    }

    Float3 formScale(const LightModel& light, const raytracer::Form& form) noexcept
    {
        const auto scale = max(light.scale, Float3(MinFormScale));
        return light.form.kind == FormKind::Mesh && light.form.fit > Zero<Float>()
                   ? scale * Float3(light.form.fit / max3(extents(form.getBounding())))
                   : scale;
    }

    Float emittedLuminance(const LightModel& light, const raytracer::Mesh* const mesh, const MeshLookup& meshes)
    {
        const auto brightness = std::max(light.brightness, Zero<Float>());
        if (light.type == LightType::Box)
        {
            return areaLuminance(light, emittingArea(light.size, light.emittingFaces));
        }
        if (light.type == LightType::Form)
        {
            const auto geometry = formGeometry(light, mesh, meshes);
            if (!geometry && isCSG(light.form))
            {
                const auto glowing = glowingForm(light, meshes);
                return glowing ? areaLuminance(light, glowing->area) : Zero<Float>();
            }
            return formLuminance(light, geometry, mesh);
        }
        if (light.type == LightType::Spot)
        {
            const auto area = compileSpot(light).emitterArea();
            return area > Zero<Float>() ? Pi<Float>() * brightness / area : Pi<Float>() * brightness;
        }
        if (light.type == LightType::Disc || light.type == LightType::Tube)
        {
            return areaLuminance(light, compileShape(light).emittingArea());
        }
        return Pi<Float>() * brightness;
    }

    raytracer::ShapeLightGeometry compileShape(const LightModel& light) noexcept
    {
        raytracer::ShapeLightGeometry shape;
        shape.kind = light.type == LightType::Tube ? raytracer::ShapeLightKind::Tube : raytracer::ShapeLightKind::Disc;
        // the rotation in the order ObjectGeometry applies it to the light's glowing object: its y axis the shape's
        const auto orientation = rotate(
            rotate(rotate(Identity<MFloat4x4>(), z(light.rotation), OneZ<Float4>()), y(light.rotation), OneY<Float4>()),
            x(light.rotation), OneX<Float4>()
        );
        shape.axis = normalize3(zeroW(orientation * OneY<Float4>()));
        shape.tangentU = normalize3(zeroW(orientation * OneX<Float4>()));
        shape.tangentV = cross3(shape.axis, shape.tangentU);
        shape.radius = std::max(light.radius, Zero<Float>());
        shape.halfLength = std::max(light.length, Zero<Float>()) * Half<Float>();
        shape.twoSided = light.twoSided;
        return shape;
    }

    raytracer::SpotLightGeometry compileSpot(const LightModel& light)
    {
        raytracer::SpotLightGeometry spot;
        aimedFrame(light, spot.axis, spot.tangentU, spot.tangentV);
        spot.emitterShape = spotShape(light.spot.emitter.shape);
        spot.emitterHalfSize = halfSize(light.spot.emitter);
        spot.shutterShape = spotShape(light.spot.shutter.shape);
        spot.shutterHalfSize = halfSize(light.spot.shutter);
        spot.length = std::max(light.spot.length, Zero<Float>());
        // 1 / tan of the cut-off angle: its cosine per its sine
        Float4 cutoffSines, cutoffCosines;
        sincos(Float4(radians(std::clamp(light.spot.cutoffAngle, MinCutoffAngle, MaxCutoffAngle))), cutoffSines,
               cutoffCosines);
        spot.honeycombSlope =
            x(select(light.spot.filter == SpotFilter::Honeycomb, cutoffCosines / cutoffSines, Zero<Float4>()));
        spot.shutterTilt = validTilt(spot, light.spot.tilt);
        // a lens of the power 1 / length + 1 / focus projects the emitter's outline sharp at the focus; tilted, its
        // distances along its normal are the cosine of its tilt times those along the axis
        if (light.spot.focus && spot.length > Zero<Float>())
        {
            spot.lensPower = (One<Float>() / spot.length + One<Float>() / std::max(*light.spot.focus, MinFocus))
                / dot3(spot.shutterNormal(), spot.axis);
        }
        if (light.spot.barnDoors)
        {
            const auto& [size, distance] = *light.spot.barnDoors;
            spot.barnDoorHalfSize = max(
                convert<Float4>(size) * Half<Float4>(), Zero<Float4>()
            );
            spot.barnDoorDistance = std::max(distance, Zero<Float>());
        }
        // the gobo's plane and turn (its image comes from the scene's resources)
        // a mirror lining the hull: its walls from the luminaire as compiled so far
        if (light.spot.reflector)
        {
            spot.buildHull(clamp(convert<Float4>(toLinearSRGB(*light.spot.reflector)), Zero<Float4>(), One<Float4>()));
            // a measured reflector's reflectance by wavelength, its colour for what takes RGB
            if (light.spot.reflector->space == ColorSpace::Spectrum && light.spot.reflector->spectrum)
            {
                spot.hullSpectrum = reflectanceSpectrum(*light.spot.reflector->spectrum);
            }
        }
        if (light.spot.gobo)
        {
            spot.goboPlane = light.spot.gobo->plane == GoboPlane::Gate ? raytracer::SpotGoboPlane::Gate
                                                                       : raytracer::SpotGoboPlane::Shutter;
            Float4 turnSines, turnCosines;
            sincos(Float4(radians(light.spot.gobo->rotation)), turnSines, turnCosines);
            spot.goboTurn = blend<false, true, false, false>(turnCosines, turnSines)
                * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
        }
        return spot;
    }

    std::optional<OpeningSolid>
    compileOpeningSolid(const LightModel& light, const raytracer::PhotometricProfile* const profile) noexcept
    {
        using raytracer::PhotometricSolidKind;
        if (light.type != LightType::Photometric || light.opening.kind == PhotometricOpeningKind::Point)
        {
            return std::nullopt;
        }
        auto kind = PhotometricSolidKind::None;
        // the full sizes along u, the axis and v
        auto sizes = Float4(x(light.opening.size), light.opening.height, y(light.opening.size), Zero<Float>());
        if (light.opening.kind == PhotometricOpeningKind::Profile)
        {
            if (!profile)
            {
                return std::nullopt;
            }
            const auto& opening = profile->opening();
            kind = opening.solid;
            sizes = Float4(opening.length, opening.height, opening.width, Zero<Float>())
                * Float4(std::max(light.opening.scale, MinOpeningScale));
            if (!(opening.length > Zero<Float>()) || !(opening.width > Zero<Float>()))
            {
                return std::nullopt;
            }
        }
        else if (light.opening.kind == PhotometricOpeningKind::Ellipsoid)
        {
            kind = PhotometricSolidKind::Ellipsoid;
        }
        else if (light.opening.height > Zero<Float>())
        {
            kind = light.opening.kind == PhotometricOpeningKind::Rectangle ? PhotometricSolidKind::Box
                                                                           : PhotometricSolidKind::Cylinder;
        }
        if (kind == PhotometricSolidKind::None)
        {
            return std::nullopt;
        }
        OpeningSolid solid;
        solid.kind = kind;
        solid.halfSizes = zeroW(max(sizes, Float4(MinOpeningSize)) * Half<Float4>());
        Float4 axis, tangentU, tangentV;
        aimedFrame(light, axis, tangentU, tangentV);
        // the form's x and y in the world: a box's, a standing cylinder's and a spheroid's y along the axis, a lying
        // cylinder's along its length; its z follows (x cross y), which is v or its opposite: the solids are alike
        // to both sides
        switch (kind)
        {
        case PhotometricSolidKind::CylinderAlongLength:
            solid.rotation = frameRotation(tangentU, axis);
            solid.scale = convert<Float3>(swizzle<1, 0, 2, 3>(solid.halfSizes));
            break;
        case PhotometricSolidKind::CylinderAlongWidth:
            solid.rotation = frameRotation(tangentV, tangentU);
            solid.scale = convert<Float3>(swizzle<0, 2, 1, 3>(solid.halfSizes));
            break;
        default:
            solid.rotation = frameRotation(axis, tangentU);
            solid.scale = convert<Float3>(solid.halfSizes);
            break;
        }
        return solid;
    }

    std::unique_ptr<raytracer::Form> openingSolidForm(const raytracer::PhotometricSolidKind kind)
    {
        switch (kind)
        {
        case raytracer::PhotometricSolidKind::Box:
            return std::make_unique<raytracer::RoundBox>(One<Float3>(), static_cast<Float>(0.01));
        case raytracer::PhotometricSolidKind::Ellipsoid:
            return std::make_unique<raytracer::Sphere>();
        default:
            return std::make_unique<raytracer::CappedCone>(One<Float>(), One<Float>());
        }
    }

    Float4 openingSolidRadiance(const LightModel& light, const Float referenceArea) noexcept
    {
        return convert<Float4>(unitLuminanceColor(light.color)) * gelTransmission(light)
            * Float4(Pi<Float>() * std::max(light.brightness, Zero<Float>()) / referenceArea);
    }

    std::optional<raytracer::ShapeLightGeometry>
    compileOpening(const LightModel& light, const raytracer::PhotometricProfile* const profile) noexcept
    {
        if (light.type != LightType::Photometric || light.opening.kind == PhotometricOpeningKind::Point
            || compileOpeningSolid(light, profile))
        {
            return std::nullopt;
        }
        auto kind = light.opening.kind == PhotometricOpeningKind::Rectangle ? raytracer::ShapeLightKind::Rectangle
                                                                           : raytracer::ShapeLightKind::Ellipse;
        auto size = light.opening.size;
        if (light.opening.kind == PhotometricOpeningKind::Profile)
        {
            if (!profile)
            {
                return std::nullopt;
            }
            const auto& opening = profile->opening();
            if (opening.outline == raytracer::PhotometricOutline::None || !(opening.length > Zero<Float>())
                || !(opening.width > Zero<Float>()))
            {
                return std::nullopt;
            }
            kind = opening.outline == raytracer::PhotometricOutline::Rectangle ? raytracer::ShapeLightKind::Rectangle
                                                                               : raytracer::ShapeLightKind::Ellipse;
            size = Float2(opening.length, opening.width) * Float2(std::max(light.opening.scale, MinOpeningScale));
        }
        const auto halves = max(size, Float2(MinOpeningSize)) * Float2(Half<Float>());
        raytracer::ShapeLightGeometry shape;
        aimedFrame(light, shape.axis, shape.tangentU, shape.tangentV);
        shape.kind = kind;
        shape.radius = x(halves);
        shape.halfLength = y(halves);
        shape.twoSided = profile && profile->lightsBehind();
        return shape;
    }

    Float4 openingEmitterRadiance(const LightModel& light, const raytracer::ShapeLightGeometry& opening) noexcept
    {
        return convert<Float4>(unitLuminanceColor(light.color)) * gelTransmission(light)
            * Float4(openingLuminance(light, opening));
    }

    Float3 spotRotation(const raytracer::SpotLightGeometry& spot) noexcept
    {
        return frameRotation(spot.axis, spot.tangentU);
    }

    Float3 frameRotation(const Float4& axis, const Float4& u) noexcept
    {
        // R = Rz(gamma) Ry(beta) Rx(alpha) has the columns u, axis and u x axis: its first column is
        // (cos beta cos gamma, cos beta sin gamma, -sin beta), its last row (-sin beta, sin alpha cos beta,
        // cos alpha cos beta). The three angles at once, as the angles of the points (x, y) lane-wise:
        // alpha of (third z, axis z), beta of (|u's x and y|, -u z), gamma of (u x, u y).
        const auto third = cross3(u, axis);
        const auto level = u * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
        const auto levelLength = sqrt(dot3v(level, level));
        const auto pointsX =
            blend<false, true, true, false>(zzzz(third), blend<false, false, true, false>(levelLength, xxxx(u)));
        const auto pointsY =
            blend<false, true, true, false>(zzzz(axis), blend<false, false, true, false>(-zzzz(u), yyyy(u)));
        // u along z (cos beta 0): gamma and alpha turn about the same axis; gamma 0 (the angle of (1, 0)) leaves the
        // axis's column (sin alpha sin beta, cos alpha, ...): alpha of (axis y, axis x sin beta)
        const auto gimbalX = blend<false, true, true, false>(
            yyyy(axis), blend<false, false, true, false>(levelLength, One<Float4>())
        );
        const auto gimbalY = blend<false, true, true, false>(
            -xxxx(axis) * zzzz(u), blend<false, false, true, false>(-zzzz(u), Zero<Float4>())
        );
        const auto locked = abs(zzzz(u)) >= Float4(static_cast<Float>(0.9999));
        const auto angles = atan2(select(locked, gimbalX, pointsX), select(locked, gimbalY, pointsY));
        return convert<Float3>(zeroW(angles) * Float4(static_cast<Float>(180) / Pi<Float>()));
    }

    Float spotAxisBrightness(const LightModel& light, const std::shared_ptr<const raytracer::SpotGobo>& gobo)
    {
        raytracer::LightInfo info;
        info.position = position(light.position);
        info.spot = compileSpot(light);
        info.spot->gobo = light.spot.gobo ? gobo : nullptr;
        const auto& spot = *info.spot;
        // the gel and a coloured gobo take their share of the light's luminance (in linear sRGB)
        const auto color = unitLuminanceColor(light.color) * convert<Float3>(gelTransmission(light));
        const auto brightness = [&](const Float4& goboColor)
        {
            return std::max(light.brightness, Zero<Float>()) * luminance(color * convert<Float3>(goboColor));
        };
        // a point emitter's intensity falls off over its distance, 1 + length (through a lens as its spread there
        // has it), on a surface facing it
        if (spot.pointEmitter())
        {
            const auto incidence = spot.pointEmitterIncidence(spot.axis);
            return brightness(goboColorPerPeak(incidence.goboColor)) * incidence.factor
                * max(-dot3(incidence.direction, spot.axis), Zero<Float>());
        }

        // the irradiance of the emitter's radiance pi * brightness / area over pi, times the honeycomb's and the gobo's
        // transmission (per channel) weighed by the irradiance of the emitter's points
        const auto point = info.position + spot.axis;
        const raytracer::SpotLightPatch patch(info, point, -spot.axis);
        const auto emitterArea = spot.emitterArea();
        if (!(emitterArea > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto fromOpening = reflectedIrradiance(spot);
        if (patch.vertexCount == Zero<ASizeT>())
        {
            return brightness(fromOpening) / emitterArea;
        }
        auto transmission = One<Float4>();
        if (spot.honeycombSlope > Zero<Float>() || spot.hasGobo())
        {
            const auto fromShutter = Float3x8(convert<Float3>(point - info.position));
            auto weighed = Zero<Float4>();
            auto weights = Zero<Float>();
            const auto offset = raytracer::sequenceOffset2D(Zero<UInt_32>());
            for (auto first = Zero<ASizeT>(); first < AxisSamples; first += Float8::SIZE)
            {
                Float8 xiX, xiY;
                raytracer::sequencePoints2D(offset, first, xiX, xiY);
                const auto toPoints = patch.samplePoints(xiX, xiY);
                const auto distancesSquared = dot(toPoints, toPoints);
                const auto directions = toPoints / vectorization::sqrt(distancesSquared);
                const auto pointWeights =
                    -dot(directions, convert<Float3>(patch.normal)) * dot(directions, convert<Float3>(-spot.axis))
                    / distancesSquared;
                // each channel's transmission, the peak in it
                const auto colors = spot.goboAlong(toPoints + fromShutter, directions).colors;
                const auto passed = pointWeights * spot.transmission(-directions);
                weighed += Float4(
                    horizontalSum(passed * colors.soaX), horizontalSum(passed * colors.soaY),
                    horizontalSum(passed * colors.soaZ), Zero<Float>()
                );
                weights += horizontalSum(pointWeights);
            }
            transmission = weights > Zero<Float>() ? weighed / weights : Zero<Float4>();
        }
        return brightness(multiplyAdd(transmission, Float4(patch.projectedSolidAngle), fromOpening)) / emitterArea;
    }

    raytracer::LightInfo coloredLight(const Color& color, const Float luminance)
    {
        raytracer::LightInfo info;
        switch (color.space)
        {
        case ColorSpace::Blackbody:
            info = raytracer::LightInfo::blackbody(std::clamp(x(color.values), MinKelvin, MaxKelvin), luminance);
            break;
        case ColorSpace::D65:
            info = raytracer::LightInfo::d65(luminance);
            break;
        case ColorSpace::IlluminantA:
            info = raytracer::LightInfo::illuminantA(luminance);
            break;
        case ColorSpace::Lamp:
            info = raytracer::LightInfo::banded(raytracer::spectral::lampSpectrum(color.lamp), luminance);
            break;
        case ColorSpace::NarrowBand:
            info = raytracer::LightInfo::banded(
                std::make_shared<const raytracer::spectral::CumulativeSpectrum>(
                    raytracer::spectral::CumulativeSpectrum::narrowBand(
                        x(color.values), std::max(y(color.values), Zero<Float>())
                    )
                ),
                luminance
            );
            break;
        case ColorSpace::Spectrum:
            if (color.spectrum)
            {
                // D65 through the measured spectrum, as an RGB colour's light is D65 through its reflectance
                info = raytracer::LightInfo::banded(unitLightThrough(*color.spectrum), luminance);
                break;
            }
            info.emittance = raytracer::RGBS(convert<Float4>(unitLuminanceColor(color)) * Float4(luminance));
            break;
        case ColorSpace::Emission:
            if (color.spectrum)
            {
                // the measured emission as it is
                info = raytracer::LightInfo::banded(emissionSpectrum(*color.spectrum), luminance);
                break;
            }
            [[fallthrough]];
        default:
            info.emittance = raytracer::RGBS(convert<Float4>(unitLuminanceColor(color)) * Float4(luminance));
            break;
        }
        return info;
    }

    raytracer::LightInfo compileLight(
        const LightModel& light, const raytracer::Mesh* const mesh, const MeshLookup& meshes,
        const std::shared_ptr<const raytracer::PhotometricProfile>& profile,
        std::optional<raytracer::FormLightGeometry>* const knownShape
    )
    {
        raytracer::LightInfo info;
        auto geometry = light.type != LightType::Form ? std::optional<raytracer::FormLightGeometry>()
                        : knownShape                  ? std::move(*knownShape)
                                                      : formGeometry(light, mesh, meshes);
        if (light.type == LightType::Form && !geometry)
        {
            info.position = position(light.position);
            info.emittance = Zero<raytracer::RGBS>();
            return info;
        }
        // a photometric light's opening: its radiance in place of the point's intensity
        const auto opening = compileOpening(light, profile.get());
        // one with a height: the radiance per the area its solid shows along the axis
        const auto openingSolid = compileOpeningSolid(light, profile.get());
        const auto solid = openingSolid ? std::optional(raytracer::PhotometricSolid::of(
                                              openingSolid->kind, openingSolid->halfSizes
                                          ))
                                        : std::nullopt;
        const auto emitted = light.type == LightType::Form ? formLuminance(light, geometry, mesh)
                             : opening                     ? openingLuminance(light, *opening)
                             : solid ? Pi<Float>() * std::max(light.brightness, Zero<Float>()) / solid->referenceArea
                                     : emittedLuminance(light);
        info = coloredLight(light.color, emitted);
        info.infrared = light.type == LightType::Directional ? sunInfrared(light.color)
                                                             : lampHeat(light.color, light.efficacy).infrared;
        info.gel = gelTransmission(light);
        if (light.gel && light.gel->space == ColorSpace::Spectrum && light.gel->spectrum)
        {
            info.gelSpectrum = reflectanceSpectrum(*light.gel->spectrum);
        }

        switch (light.type)
        {
        case LightType::Point:
            info.position = position(light.position);
            break;
        case LightType::Sphere:
            info.position = position(light.position);
            info.radius = std::max(light.radius, Zero<Float>());
            break;
        case LightType::Box:
            info.position = position(light.position);
            info.halfExtents = convert<Float4>(max(light.size, Zero<Float3>()) * Half<Float3>());
            // the rotation in the order ObjectGeometry applies it to the light's glowing box
            info.orientation = rotate(
                rotate(
                    rotate(Identity<MFloat4x4>(), z(light.rotation), OneZ<Float4>()), y(light.rotation),
                    OneY<Float4>()
                ),
                x(light.rotation), OneX<Float4>()
            );
            info.emittingFaces = light.emittingFaces & LightModel::AllFaces;
            break;
        case LightType::Spot:
            info.position = position(light.position);
            info.spot = compileSpot(light);
            break;
        case LightType::Disc:
        case LightType::Tube:
            info.position = position(light.position);
            info.shape = compileShape(light);
            break;
        case LightType::Form:
            info.position = position(light.position);
            info.form = std::move(geometry);
            break;
        case LightType::Photometric:
            {
                // its profile comes from the scene's resources
                info.position = position(light.position);
                raytracer::PhotometricLightGeometry photometric;
                aimedFrame(light, photometric.axis, photometric.tangentU, photometric.tangentV);
                photometric.setProfile(profile);
                photometric.glow = std::max(light.opening.glow, Zero<Float>());
                if (solid)
                {
                    // the solid lights as a convex form light does, each point by the profile
                    photometric.solid = solid;
                    info.form = raytracer::FormLightGeometry::of(
                        openingSolidForm(openingSolid->kind),
                        vectorization::scale(orientationOf(openingSolid->rotation), openingSolid->scale)
                    );
                }
                info.photometric = std::move(photometric);
                info.shape = opening;
                break;
            }
        case LightType::Directional:
            {
                info.direction = anyTrue(light.direction != Zero<Float3>())
                                     ? convert<Float4>(normalize(light.direction))
                                     : OneY<Float4>();
                info.setAngularRadius(
                    std::max(light.angularRadius, Zero<Float>()) * Pi<Float>() / static_cast<Float>(180)
                );
                info.showsDisc = light.showsDisc && light.angularRadius > Zero<Float>();
                break;
            }
        }
        return info;
    }

    Float4 emitterRadiance(const LightModel& light, const raytracer::Mesh* const mesh, const MeshLookup& meshes)
    {
        // the gel's colour
        const auto color = convert<Float4>(unitLuminanceColor(light.color)) * gelTransmission(light);
        switch (light.type)
        {
        case LightType::Sphere:
            {
                // the light's intensity spread over the sphere's cross section
                const auto crossSection = Pi<Float>() * light.radius * light.radius;
                return crossSection > Zero<Float>() ? color * Float4(emittedLuminance(light) / crossSection)
                                                    : Zero<Float4>();
            }
        case LightType::Box:
        case LightType::Disc:
        case LightType::Tube:
        case LightType::Form: return color * Float4(emittedLuminance(light, mesh, meshes));
        case LightType::Spot:
            {
                const auto spot = compileSpot(light);
                return spot.pointEmitter() ? Zero<Float4>() : color * Float4(emittedLuminance(light));
            }
        default: return Zero<Float4>();
        }
    }

    Float4 areaEmitterRadiance(const LightModel& light, const Float emittingArea) noexcept
    {
        return convert<Float4>(unitLuminanceColor(light.color)) * gelTransmission(light)
            * Float4(areaLuminance(light, emittingArea));
    }

    std::optional<GlowingForm> glowingForm(const LightModel& light, const MeshLookup& meshes)
    {
        if (light.type != LightType::Form || !isCSG(light.form))
        {
            return std::nullopt;
        }
        auto form = compileForm(light.form, meshes);
        if (!form)
        {
            return std::nullopt;
        }
        const auto area = placedArea(raytracer::formFacets(*form, GlowDetail), formMatrix(light, *form));
        if (!(area > Zero<Float>()))
        {
            return std::nullopt;
        }
        return GlowingForm{std::move(form), area};
    }

    std::shared_ptr<raytracer::LightSurface>
    compileLightSurface(const LightModel& light, const LightImageLookup& images)
    {
        const auto box = light.type == LightType::Box;
        const auto disc = light.type == LightType::Disc;
        const auto form = light.type == LightType::Form;
        if (!box && !disc && !form && light.type != LightType::Tube)
        {
            return nullptr;
        }
        // 1 / tan of the cut-off angle, as a spot's honeycomb (a form light has none)
        auto slope = Zero<Float>();
        if (!form && light.honeycomb > Zero<Float>())
        {
            Float4 cutoffSines, cutoffCosines;
            sincos(Float4(radians(std::clamp(light.honeycomb, MinCutoffAngle, MaxCutoffAngle))), cutoffSines,
                   cutoffCosines);
            slope = x(cutoffCosines / cutoffSines);
        }
        const auto filter = light.texture.mode == LightTextureMode::Filter;
        const auto falloff = std::max(light.falloff, Zero<Float>());
        auto surface =
            std::make_shared<raytracer::LightSurface>(filter ? One<Float>() : Infinity<Float>(), slope, falloff);
        surface->setRotation(radians(light.texture.rotation));
        auto textured = false;
        const auto set = [&](const ASizeT index, const std::string& name)
        {
            const auto* const image = !name.empty() && images ? images(name) : nullptr;
            if (!image)
            {
                return;
            }
            // an image without light spreads none
            // (turned about its middle, a disc's image keeps its mean, and a tube's about its axis; a form's by its
            // mean over the image, whatever share of the form each texel covers)
            const auto mean = box ? surface->meanOnFace(*image)
                                  : raytracer::LightSurface::meanOf(*image, disc, surface->most);
            const auto scale = filter ? One<Float>() : mean > Zero<Float>() ? One<Float>() / mean : Zero<Float>();
            surface->setImage(index, image, scale);
            textured = true;
        };
        if (box)
        {
            const auto faces = light.emittingFaces & LightModel::AllFaces;
            for (auto face = Zero<ASizeT>(); face < LightTextureModel::FaceCount; ++face)
            {
                if ((faces >> face & 1u) != 0u)
                {
                    set(face, light.texture.faces[face]);
                }
            }
        }
        else
        {
            set(0, light.texture.image);
        }
        if (!textured && !(slope > Zero<Float>()) && !(falloff > Zero<Float>()))
        {
            return nullptr;
        }
        return surface;
    }

    Float4 ambientRadiance(const AmbientLightModel& ambient) noexcept
    {
        return convert<Float4>(unitLuminanceColor(ambient.color)) * Float4(std::max(ambient.brightness, Zero<Float>()));
    }
}
