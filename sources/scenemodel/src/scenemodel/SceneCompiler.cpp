#include "scenemodel/SceneCompiler.h"
#include "../stdafx.h"

#include "scenemodel/celsius.h"
#include "scenemodel/color_conversion.h"
#include "scenemodel/celestial_places.h"
#include "scenemodel/droplet_heat_share.h"
#include "scenemodel/falling_trees.h"
#include "scenemodel/clouds_compilation.h"
#include "scenemodel/form_compilation.h"
#include "scenemodel/HeldForm.h"
#include "scenemodel/lamp_heat.h"
#include "scenemodel/landscape_compilation.h"
#include "scenemodel/light_compilation.h"
#include "scenemodel/mesh_materials.h"
#include "scenemodel/metal_spectra.h"
#include "scenemodel/moss.h"
#include "scenemodel/orientation_of.h"
#include "scenemodel/pass_index.h"
#include "scenemodel/plant_damage.h"
#include "scenemodel/plants_compilation.h"
#include "scenemodel/spectrum_compilation.h"
#include "scenemodel/sky_compilation.h"
#include "scenemodel/star_orientation.h"
#include "scenemodel/tree_compilation.h"
#include "scenemodel/tree_damage.h"
#include "scenemodel/two_sided_colors.h"

#include <raytracing/common/noise/PerlinNoiseGenerator.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/WavyForm.h>
#include <raytracing/geometry/forms/csg/csg_facets.h>
#include <raytracing/geometry/forms/landscape/ground_at.h>
#include <raytracing/geometry/forms/landscape/place_plants.h>
#include <raytracing/geometry/forms/landscape/settle_plants.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>
#include <raytracing/geometry/transform_matrix.h>
#include <raytracing/scene/object_glows.h>
#include <raytracing/shading/heat/CloudWarmth.h>
#include <raytracing/shading/heat/HeatPlumes.h>
#include <raytracing/shading/heat/SkyCourse.h>
#include <raytracing/shading/heat/water_vapour.h>
#include <raytracing/common/noise/SimplexNoiseGenerator.h>
#include <raytracing/shading/shaders/BumpShader.h>
#include <raytracing/shading/shaders/ColorEnvironmentShader.h>
#include <raytracing/shading/shaders/ColorSpectrumBackgroundShader.h>
#include <raytracing/shading/shaders/ConcatenatingShader.h>
#include <raytracing/shading/shaders/FoamShader.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>
#include <raytracing/shading/shaders/LayeredShader.h>
#include <raytracing/shading/shaders/NoiseGeneratorMap.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/shaders/SolidNoiseShader.h>
#include <raytracing/shading/shaders/WaterWavesShader.h>
#include <raytracing/shading/shaders/TubeNoiseShader.h>
#include <raytracing/shading/shaders/SpaceShader.h>
#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/sunlight.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
#include <raytracing/shading/weigh_facets_by_image.h>
#include <raytracing/shading/spectral/wavelengths.h>
#include <raytracing/shading/water/WaterFoam.h>
#include <raytracing/shading/water/WaterWaves.h>

#include <logging.h>

#include <algorithm>
#include <limits>
#include <ranges>
#include <array>
#include <cassert>
#include <cmath>
#include <functional>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <vector>

static const auto Log = logging::scope("Scene");

namespace scenemodel
{
    using namespace raytracer;

    namespace
    {
        using MaterialShader = ObjectShader::MaterialShader;
        using MultiplyingMaterialShader = ConcatenatingShader<
            ObjectShader, FacetIntersection, Float4, std::multiplies<Float4>, MaterialShader, MaterialShader>;

        // The housing of a box light where its faces don't glow: a light grey matte
        const Float4 HousingDiffusion{zeroW(Float4(static_cast<Float>(0.6)))};

        // A spot light's housing and the back of its opening: black paint
        const Float4 SpotHousingDiffusion{zeroW(Float4(static_cast<Float>(0.04)))};

        // The ground's albedo in the bands of the sky's model: a measured one by its tents over them, else its colour's
        [[nodiscard]] std::array<double, sky::HosekWilkieBands> groundOf(const BackgroundModel& background)
        {
            return background.ground.space == ColorSpace::Spectrum && background.ground.spectrum
                       ? SkyShader::groundAlbedo(*reflectanceSpectrum(*background.ground.spectrum))
                       : SkyShader::groundAlbedo(convert<Float4>(toLinearSRGB(background.ground)));
        }

        [[nodiscard]] bool plantsHaveWaves(const ObjectModel& object)
        {
            return std::ranges::any_of(object.plants, [](const PlantsModel& kind)
            {
                return kind.plant.material.hasWaves()
                    || std::ranges::any_of(
                        kind.plant.meshMaterials, [](const auto& named) { return named.material.hasWaves(); }
                    )
                    || std::ranges::any_of(operandMaterials(kind.plant.form), &MaterialModel::hasWaves);
            });
        }

        // The corners of a disc's outline in the mesh of a spot's housing between a disc and a rectangle
        constexpr ASizeT HousingDiscCorners = 64;

        // The thickness of a spot's barn doors' flaps per the shutter's half size
        constexpr auto FlapThickness = static_cast<Float>(0.04);

        Float4 constantValue(const Color& color) noexcept
        {
            return convert<Float4>(toLinearSRGB(color));
        }

        // The shader's values times a factor: a constant's value (prepared once as before), any other shader by a factor
        // (the shader goes to the inner ones, which live as long as it is sampled)
        [[nodiscard]] std::unique_ptr<const MaterialShader> scaledBy(
            const Float factor, std::unique_ptr<const MaterialShader> shader,
            std::vector<std::unique_ptr<const MaterialShader>>& inner
        )
        {
            if (const auto* constant = dynamic_cast<const Resources::ConstMaterialShader*>(shader.get()))
            {
                return std::make_unique<Resources::ConstMaterialShader>(constant->getConstant() * Float4(factor));
            }
            inner.push_back(std::move(shader));
            return std::make_unique<Resources::MultiplyByConstMaterialShader>(Float4(factor), *inner.back());
        }

        // A colour that is light of its own spectrum (a lamp, a narrow band, a measured emission), what its colour
        // spectrum compiles from (those values alone: a lamp's colour holds values it doesn't need); none for others
        [[nodiscard]] std::optional<Color> emittedSpectrum(const Color& color)
        {
            switch (color.space)
            {
            case ColorSpace::Lamp: return Color::ofLamp(color.lamp);
            case ColorSpace::NarrowBand:
                return Color::narrowBand(x(color.values), std::max(y(color.values), Zero<Float>()));
            case ColorSpace::Emission:
                if (color.spectrum)
                {
                    return Color::ofEmission(color.spectrum);
                }
                return std::nullopt;
            default: return std::nullopt;
            }
        }

        // The colour spectrum of a source (SceneCompiler::CompiledSpectrum): a lamp's, a narrow band's or a measured
        // emission's at luminance 1, a measured spectrum's table as a reflectance or as light (D65 through it, at its
        // colour's luminance)
        [[nodiscard]] std::shared_ptr<const spectral::CumulativeSpectrum>
        compiledSpectrum(const Color& source, const bool light)
        {
            switch (source.space)
            {
            case ColorSpace::Lamp: return spectral::lampSpectrum(source.lamp);
            case ColorSpace::NarrowBand:
                return std::make_shared<const spectral::CumulativeSpectrum>(
                    spectral::CumulativeSpectrum::narrowBand(x(source.values), y(source.values))
                );
            case ColorSpace::Emission: return emissionSpectrum(*source.spectrum);
            default: return light ? lightThrough(*source.spectrum) : reflectanceSpectrum(*source.spectrum);
            }
        }

        // Two measured spectra multiplied, every nm over the visible range
        [[nodiscard]] SpectrumTable productOf(const SpectrumTable& a, const SpectrumTable& b)
        {
            constexpr ASizeT Count = 401;
            const auto steps = Float8(
                Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
            auto product = SpectrumTable{{}, raytracer::spectral::LAMBDA_MIN, One<Float>(), {}};
            product.values.resize((Count + 7) / 8 * 8);
            alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
            for (auto first = Zero<ASizeT>(); first < Count; first += 8)
            {
                const auto wavelengths = Float8(raytracer::spectral::LAMBDA_MIN + static_cast<Float>(first)) + steps;
                store(a.at(wavelengths) * b.at(wavelengths), block.data());
                std::ranges::copy(block, product.values.begin() + static_cast<std::ptrdiff_t>(first));
            }
            product.values.resize(Count);
            return product;
        }

        // The ambient light with a colour and a brightness of its own: the background's mean radiance times the share
        // where it follows that (environment: the background as the scene has it, null for one that isn't a light and
        // for an image that didn't load; lightOfSpace: the mean radiance of a sky without air). A colour keeps its
        // space, and so its spectrum
        [[nodiscard]] AmbientLightModel resolvedAmbient(
            const AmbientLightModel& ambient, const BackgroundModel& background,
            const raytracer::EnvironmentLight* const environment, const Float4& lightOfSpace
        )
        {
            if (!ambient.backgroundShare)
            {
                return ambient;
            }
            const auto share = std::max(*ambient.backgroundShare, Zero<Float>());
            if (background.kind == BackgroundKind::Color)
            {
                const auto brightness = std::max(background.brightness, Zero<Float>());
                return {background.color, luminance(toLinearSRGB(background.color)) * brightness * share, {}};
            }
            const auto mean = convert<Float3>(
                background.kind == BackgroundKind::Sky && !background.air ? lightOfSpace
                : environment                                             ? environment->meanRGB()
                                                                          : Zero<Float4>()
            );
            return {Color::linearSRGB(x(mean), y(mean), z(mean)), luminance(mean) * share, {}};
        }

        [[nodiscard]] std::string objectId(const ObjectModel& model, const ASizeT index)
        {
            return model.name.empty() ? "object " + std::to_string(index) : model.name;
        }

        [[nodiscard]] std::string lightId(const LightModel& light, const ASizeT index)
        {
            return light.name.empty() ? "light " + std::to_string(index) : light.name;
        }

        [[nodiscard]] bool hasEmitter(const LightModel& light) noexcept
        {
            return light.type == LightType::Sphere || light.type == LightType::Box || light.type == LightType::Spot
                || light.type == LightType::Disc || light.type == LightType::Tube || light.type == LightType::Form;
        }

        // Whether the objects differ in more than what changes in place: placement, materials (the operands' too),
        // texture transform, notes, what a landscape or a tree is generated from, plants
        [[nodiscard]] bool sameObjectStructure(const ObjectModel& a, const ObjectModel& b)
        {
            const auto generated = isGenerated(a.form) && a.form.kind == b.form.kind;
            return a.name == b.name && (generated || sameShape(a.form, b.form));
        }

        [[nodiscard]] bool sameStructure(const SceneModel& a, const SceneModel& b)
        {
            // a sky adds its suns and moons to the lights
            if (a.objects.size() != b.objects.size() || a.lights.size() != b.lights.size()
                || skyLightCount(a.background) != skyLightCount(b.background))
            {
                return false;
            }
            for (auto index = Zero<ASizeT>(); index < a.objects.size(); ++index)
            {
                if (!sameObjectStructure(a.objects[index], b.objects[index]))
                {
                    return false;
                }
            }
            for (auto index = Zero<ASizeT>(); index < a.lights.size(); ++index)
            {
                const auto& light = a.lights[index];
                const auto& other = b.lights[index];
                // whether a form light has a glowing object depends on its mesh, or on all of its CSG form; a landscape
                // and a tree are another mesh
                const auto whole = light.form.kind == FormKind::CSG || light.form.kind == FormKind::CSGLayer
                    || light.form.kind == FormKind::TubePath || isGenerated(light.form);
                // whether a photometric light has a glowing object, and of which form, depends on its opening's kind,
                // a profile's opening on the profile
                const auto otherOpening = light.type == LightType::Photometric
                    && (light.opening.kind != other.opening.kind
                        || (light.opening.height > Zero<Float>()) != (other.opening.height > Zero<Float>())
                        || (light.opening.kind == PhotometricOpeningKind::Profile && light.profile != other.profile));
                if (light.type != other.type || light.name != other.name || otherOpening
                    || (light.type == LightType::Form
                        && (light.form.kind != other.form.kind || light.form.mesh != other.form.mesh
                            || (whole && light.form != other.form))))
                {
                    return false;
                }
            }
            return true;
        }

        // Whether two form lights have the same shape around their positions (FormLightGeometry's form and matrix)
        [[nodiscard]] bool sameFormLightShape(const LightModel& a, const LightModel& b) noexcept
        {
            return a.type == b.type && a.form == b.form && allTrue(a.scale == b.scale)
                && allTrue(a.rotation == b.rotation);
        }

        // Whether two lights differ at most in what they send, not in where from and how: a slider's brightness, a
        // colour
        [[nodiscard]] bool sameButEmission(const LightModel& a, const LightModel& b)
        {
            auto other = b;
            other.name = a.name;
            other.description = a.description;
            other.color = a.color;
            other.brightness = a.brightness;
            other.gel = a.gel;
            other.efficacy = a.efficacy;
            other.temperature = a.temperature;
            return a == other;
        }

        // The placement of a light's glowing object and a form light's form: a sphere of its radius or a box of its
        // size and rotation
        [[nodiscard]] bool sameEmitterPlacement(const LightModel& a, const LightModel& b) noexcept
        {
            return allTrue(a.position == b.position) && a.radius == b.radius && a.length == b.length
                && allTrue(a.size == b.size) && allTrue(a.rotation == b.rotation) && a.form == b.form
                && allTrue(a.scale == b.scale);
        }

        // The thinnest a glowing object gets (half its size): a rectangle light (a zero size) glows from a thin box, as
        // an object of no thickness has no inverse model matrix
        constexpr auto MinEmitterExtent = static_cast<Float>(1e-4);

        // The placement of a photometric light's opening: where, how it is aimed, its size, and its profile, which
        // tells whether its back glows too
        [[nodiscard]] bool sameOpeningEmitter(const LightModel& a, const LightModel& b) noexcept
        {
            return allTrue(a.position == b.position) && allTrue(a.target == b.target) && a.roll == b.roll
                && a.opening == b.opening && a.profile == b.profile;
        }

        // The form of a spot's emitter object and its placement depend on its whole luminaire: where, how large, the
        // shapes, the housing
        [[nodiscard]] bool sameSpotEmitter(const LightModel& a, const LightModel& b) noexcept
        {
            return allTrue(a.position == b.position) && allTrue(a.target == b.target) && a.roll == b.roll
                && a.spot == b.spot;
        }

        // A spot's outlines in its housing, across the axis (u in x, v in y): the shutter's half sizes (a disc's radius
        // in both, at least MinEmitterExtent), the emitter's (a point emitter's are 0, its shape the shutter's), and the
        // reach of both, which the housing's form is scaled by (1 in z and w)
        struct SpotOutlines
        {
            SpotShape emitterShape{SpotShape::Disc};
            Float4 emitter;
            Float4 shutter;
            Float4 reach;
        };

        [[nodiscard]] SpotOutlines spotOutlines(const SpotLightGeometry& spot) noexcept
        {
            const auto pointEmitter = spot.pointEmitter();
            const auto across = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto emitter = select(pointEmitter, Zero<Float4>(), spot.emitterHalfSize * across);
            const auto shutter = max(spot.shutterHalfSize, Float4(MinEmitterExtent)) * across;
            const auto reach = blend<false, false, true, true>(max(emitter, shutter), One<Float4>());
            return {pointEmitter ? spot.shutterShape : spot.emitterShape, emitter, shutter, reach};
        }

        // An outline in the housing's unit (its reach) as points (x, z): a rectangle's corners, a disc's
        // HousingDiscCorners points on its circle, 8 at a time
        [[nodiscard]] std::vector<Float2>
        housingOutline(const SpotShape shape, const Float4& halfSize, const Float4& reach)
        {
            const auto half = halfSize / reach;
            if (shape == SpotShape::Rectangle)
            {
                const auto corner = [&half](const Float signU, const Float signV)
                {
                    return convert<Float2>(half * Float4(signU, signV, Zero<Float>(), Zero<Float>()));
                };
                return {
                    corner(NegativeOne<Float>(), NegativeOne<Float>()), corner(One<Float>(), NegativeOne<Float>()),
                    corner(One<Float>(), One<Float>()), corner(NegativeOne<Float>(), One<Float>())
                };
            }
            std::vector<Float2> points;
            points.reserve(HousingDiscCorners);
            const auto step = Two<Float>() * Pi<Float>() / static_cast<Float>(HousingDiscCorners);
            const auto laneIndices = Float8(0, 1, 2, 3, 4, 5, 6, 7);
            const auto radiusU = Float8(x(half));
            const auto radiusV = Float8(y(half));
            for (auto first = Zero<ASizeT>(); first < HousingDiscCorners; first += Float8::SIZE)
            {
                const auto angles = (laneIndices + Float8(static_cast<Float>(first))) * Float8(step);
                Float8 sines, cosines;
                sincos(angles, sines, cosines);
                const auto pointsU = cosines * radiusU;
                const auto pointsV = sines * radiusV;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    points.emplace_back(pointsU[lane], pointsV[lane]);
                }
            }
            return points;
        }

        // How far a spot's housing reaches behind the shutter's plane, half of it: the housing's model space spans 2
        [[nodiscard]] Float housingHalfLength(const SpotLightGeometry& spot) noexcept
        {
            return std::max(Half<Float>() * spot.length, MinEmitterExtent);
        }

        // A spot's housing's model space: the emitter's plane at y = -1, the shutter's center at y = 1, x and z across
        // the axis along u and -v (spotRotation's frame) in the outlines' reach (placeSpotEmitter scales it back)
        struct HousingFrame
        {
            SpotLightGeometry spot;
            Float4 reach;
            Float halfLength;

            // A point given in the shutter's frame (along its sides and its normal from its center, x, y, z) in the
            // model's space
            [[nodiscard]] Float4 modelPoint(const Float4& inShutter) const noexcept
            {
                const auto offset = multiplyAdd(
                    spot.shutterTangentU(), xxxx(inShutter),
                    multiplyAdd(spot.shutterTangentV(), yyyy(inShutter), spot.shutterNormal() * zzzz(inShutter))
                );
                // (u / reach u, 1 + along the axis / half length, -v / reach v)
                const auto inSpot = swizzle<0, 2, 1, 3>(spot.frameCoordinates(offset));
                const auto perUnit = Float4(One<Float>() / x(reach), One<Float>() / halfLength,
                                            -One<Float>() / y(reach),
                                            Zero<Float>());
                return multiplyAdd(inSpot, perUnit, Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()));
            }

            // The model-space normal of the shutter's plane (the housing's top cap): normals map by the transpose of the
            // placement's rotation and scale
            [[nodiscard]] Float4 capNormal() const noexcept
            {
                const auto inSpot = swizzle<0, 2, 1, 3>(spot.frameCoordinates(spot.shutterNormal()));
                return normalize3(inSpot * Float4(x(reach), halfLength, -y(reach), Zero<Float>()));
            }
        };

        // A spot's barn doors' flaps as slabs of the housing's mesh: from the shutter's bounding rectangle to their
        // opening, each turned out of the beam by its thickness
        [[nodiscard]] std::vector<std::array<Float4, 8>> barnDoorSlabs(const HousingFrame& frame)
        {
            const auto& spot = frame.spot;
            std::vector<std::array<Float4, 8>> slabs;
            if (!spot.hasBarnDoors())
            {
                return slabs;
            }
            const auto sides = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto shutter = max(
                select(spot.shutterShape == SpotShape::Disc, xxxx(spot.shutterHalfSize), spot.shutterHalfSize) * sides,
                Float4(MinEmitterExtent) * sides
            );
            const auto opening = spot.barnDoorHalfSize * sides;
            const auto distance = spot.barnDoorDistance;
            const auto thickness = FlapThickness * max(shutter);
            for (const auto alongU : {true, false})
            {
                // in the flap's own lanes: x out of the beam, y along the flap, z the height over the shutter
                const auto base = alongU ? shutter : swizzle<1, 0, 2, 3>(shutter);
                const auto top = alongU ? opening : swizzle<1, 0, 2, 3>(opening);
                for (const auto sign : {NegativeOne<Float>(), One<Float>()})
                {
                    const auto out = Float4(sign, One<Float>(), One<Float>(), Zero<Float>());
                    const std::array inner{
                        Float4(x(base), -y(base), Zero<Float>(), Zero<Float>()) * out,
                        Float4(x(base), y(base), Zero<Float>(), Zero<Float>()) * out,
                        Float4(x(top), y(top), distance, Zero<Float>()) * out,
                        Float4(x(top), -y(top), distance, Zero<Float>()) * out,
                    };
                    // out of the beam: across the flap, away from the axis and the light
                    const auto across = Float4(distance, Zero<Float>(), x(base) - x(top), Zero<Float>()) * out;
                    const auto acrossLength = length3(across);
                    const auto offset = acrossLength > Zero<Float>()
                                            ? across * Float4(thickness / acrossLength)
                                            : Float4(sign * thickness, Zero<Float>(), Zero<Float>(), Zero<Float>());
                    std::array<Float4, 8> slab;
                    for (auto corner = Zero<ASizeT>(); corner < 4; ++corner)
                    {
                        const auto inFlap = inner[corner];
                        const auto outer = inFlap + offset;
                        slab[corner] = frame.modelPoint(alongU ? inFlap : swizzle<1, 0, 2, 3>(inFlap));
                        slab[corner + 4] = frame.modelPoint(alongU ? outer : swizzle<1, 0, 2, 3>(outer));
                    }
                    slabs.push_back(slab);
                }
            }
            return slabs;
        }

        // A spot's emitter object: its opening alone (a disc, or a flat box whose top face is a rectangle), or its
        // housing from the emitter's outline at y = -1 to the shutter's at y = 1, scaled to its reach (a capped cone
        // between discs, a truncated pyramid between rectangles, a loft mesh between a disc and a rectangle, and for a
        // tilted shutter or barn doors, which the mesh's slabs show)
        [[nodiscard]] std::unique_ptr<const Form> spotEmitterForm(const LightModel& light)
        {
            const auto spot = compileSpot(light);
            if (!light.spot.housing)
            {
                if (spot.shutterShape == SpotShape::Disc)
                {
                    return std::make_unique<Disc>();
                }
                return std::make_unique<Box>();
            }
            const auto [emitterShape, emitterOutline, shutterOutline, reach] = spotOutlines(spot);
            const auto emitter = emitterOutline / reach;
            const auto shutter = shutterOutline / reach;
            if (!spot.tilted() && !spot.hasBarnDoors() && emitterShape == spot.shutterShape)
            {
                if (spot.shutterShape == SpotShape::Disc)
                {
                    return std::make_unique<CappedCone>(x(emitter), x(shutter));
                }
                return std::make_unique<TruncatedPyramid>(convert<Float2>(emitter), convert<Float2>(shutter));
            }
            const HousingFrame frame{spot, reach, housingHalfLength(spot)};
            std::function<Float4(const Float2&)> topPlacement;
            if (spot.tilted())
            {
                // the top's points (x, z) on the tilted shutter: along its sides x reach u and -z reach v
                topPlacement = [frame](const Float2& point)
                {
                    return frame.modelPoint(
                        swizzle<0, 1, 2, 2>(convert<Float4>(point)) *
                        Float4(x(frame.reach), -y(frame.reach), Zero<Float>(), Zero<Float>())
                    );
                };
            }
            return Mesh::buildLoftMesh(
                housingOutline(emitterShape, emitterOutline, reach),
                housingOutline(spot.shutterShape, shutterOutline, reach),
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>(), topPlacement, barnDoorSlabs(frame)
            );
        }

        // The model-space normal of the top cap of a spot's housing whose shutter is tilted, or none (+y)
        [[nodiscard]] std::optional<Float4> spotCapNormal(const LightModel& light)
        {
            const auto spot = compileSpot(light);
            if (!light.spot.housing || !spot.tilted())
            {
                return std::nullopt;
            }
            return HousingFrame{spot, spotOutlines(spot).reach, housingHalfLength(spot)}.capNormal();
        }

        // Places a spot's emitter object in its frame: the opening at the shutter (a flat box's top face in the
        // shutter's plane, turned with its tilt), the housing from the emitter's plane to the shutter's. The scale's x
        // and z are the outline's half sizes along u and v, its y the half height along the axis.
        void placeSpotEmitter(SceneObject& emitter, const LightModel& light)
        {
            const auto spot = compileSpot(light);
            const auto alongAxis = [](const Float4& across, const Float halfHeight)
            {
                return convert<Float3>(
                    blend<false, true, false, false>(swizzle<0, 2, 1, 3>(across), Float4(halfHeight)));
            };
            const auto shutter = max(spot.shutterHalfSize, Float4(MinEmitterExtent));
            // how far behind the shutter's plane the object's center lies, and the frame it turns into
            auto behind = MinEmitterExtent;
            auto frame = spot;
            Float3 scale;
            if (light.spot.housing)
            {
                behind = housingHalfLength(spot);
                scale = alongAxis(spotOutlines(spot).reach, behind);
            }
            else
            {
                frame.axis = spot.shutterNormal();
                frame.tangentU = spot.shutterTangentU();
                frame.tangentV = spot.shutterTangentV();
                if (spot.shutterShape == SpotShape::Disc)
                {
                    behind = Zero<Float>();
                    scale = convert<Float3>(xxxx(shutter));
                }
                else
                {
                    scale = alongAxis(shutter, MinEmitterExtent);
                }
            }
            emitter.resetModelMatrix();
            emitter.scale(scale);
            emitter.rotate(spotRotation(frame));
            emitter.translate(light.position - convert<Float3>(frame.axis * Float4(behind)));
        }

        // Places a photometric light's opening in the light's frame: a disc of radius 1 in the plane y = 0 or a box
        // from -1 to 1, its x along the opening's side u, its y along the axis. An ellipse is the disc scaled; a
        // rectangle a thin box: its top face in the opening's plane where only the front glows, around the plane
        // where both sides do.
        void placeOpeningEmitter(SceneObject& emitter, const LightModel& light, const ShapeLightGeometry& opening)
        {
            const auto ellipse = opening.kind == ShapeLightKind::Ellipse;
            const auto behind = ellipse || opening.twoSided ? Zero<Float>() : MinEmitterExtent;
            emitter.resetModelMatrix();
            emitter.scale(Float3(opening.radius, MinEmitterExtent, opening.halfLength));
            emitter.rotate(frameRotation(opening.axis, opening.tangentU));
            emitter.translate(light.position - convert<Float3>(opening.axis * Float4(behind)));
        }

        // Places the form of a photometric light's opening with a height around the light's position
        void placeOpeningSolid(
            SceneObject& emitter, const LightModel& light, const PhotometricProfile* const profile
        )
        {
            emitter.resetModelMatrix();
            if (const auto solid = compileOpeningSolid(light, profile))
            {
                emitter.scale(solid->scale);
                emitter.rotate(solid->rotation);
            }
            emitter.translate(light.position);
        }

        void placeEmitter(SceneObject& emitter, const LightModel& light)
        {
            if (light.type == LightType::Spot)
            {
                placeSpotEmitter(emitter, light);
                return;
            }
            emitter.resetModelMatrix();
            if (light.type == LightType::Sphere)
            {
                const auto radius = std::max(light.radius, MinEmitterExtent);
                emitter.scale(Float3(radius, radius, radius));
            }
            else if (light.type == LightType::Disc || light.type == LightType::Tube)
            {
                // a disc of radius 1 in the plane y = 0, a cylinder from y = -1 to 1: the radius across, half the
                // length along
                const auto radius = Float4(std::max(light.radius, MinEmitterExtent));
                const auto halfLength = select(
                    light.type == LightType::Tube, Float4(std::max(Half<Float>() * light.length, MinEmitterExtent)),
                    radius
                );
                emitter.scale(convert<Float3>(blend<false, true, false, false>(radius, halfLength)));
                emitter.rotate(light.rotation);
            }
            else if (light.type == LightType::Form)
            {
                emitter.scale(formScale(light, *emitter.getForm()));
                emitter.rotate(light.rotation);
            }
            else
            {
                emitter.scale(max(light.size * Half<Float3>(), Float3(MinEmitterExtent)));
                emitter.rotate(light.rotation);
            }
            emitter.translate(light.position);
        }

        // The gap up to which two objects of one scattering medium count as touching, per the larger one's extent
        constexpr auto TouchingMargin = static_cast<Float>(1e-3);

        [[nodiscard]] AxisAlignedBoundingBox worldBounds(const SceneObject& object) noexcept
        {
            return static_cast<const GeometryNode&>(object).includeInBounding(AxisAlignedBoundingBox{});
        }

        // Whether the boxes touch or overlap, within TouchingMargin of the larger one's longest side
        [[nodiscard]] bool touching(const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b) noexcept
        {
            const auto extent = max(zeroW(max(a.maximum - a.minimum, b.maximum - b.minimum)));
            const auto margin = Float4(TouchingMargin * extent);
            return allTrue(convert<Float3>(a.minimum - margin) <= convert<Float3>(b.maximum))
                && allTrue(convert<Float3>(b.minimum - margin) <= convert<Float3>(a.maximum));
        }

        // Where the model puts the object of the form: the mesh fitted to its size, scaled, rotated, translated to its
        // anchor; ground: the height of the ground under it, where it stands on that
        [[nodiscard]] TransformInfo transformOf(const ObjectModel& model, const Form& placed, const Float ground)
        {
            // (water stands on its ground, whatever its waves)
            const auto* const wavy = dynamic_cast<const WavyForm*>(&placed);
            const auto& form = wavy ? wavy->getBody() : placed;
            const auto& placement = model.placement;
            TransformInfo transform;
            transform.scale = fittedScale(model.form, form, placement.scale);
            transform.rotation = placement.rotation;
            transform.translation = placement.translation;
            if (placement.anchor != Anchor::Center && !form.isInfinite())
            {
                transform.translation +=
                    Float3(Zero<Float>(), bottomLift(model.form, form, transform.scale), Zero<Float>());
            }
            if (placement.anchor == Anchor::Ground)
            {
                transform.translation += Float3(Zero<Float>(), ground, Zero<Float>());
            }
            return transform;
        }

        void place(SceneObject& object, const TransformInfo& transform)
        {
            object.resetModelMatrix();
            object.scale(transform.scale);
            object.rotate(transform.rotation);
            object.translate(transform.translation);
        }

        // The object's own placement: its landscape's, its tree's without its anchor
        [[nodiscard]] TransformInfo transformOf(const PlacementModel& placement) noexcept
        {
            TransformInfo transform;
            transform.scale = placement.scale;
            transform.rotation = placement.rotation;
            transform.translation = placement.translation;
            return transform;
        }

        // Where a plant of the form stands on the landscape of the placement: as large as that is scaled along y,
        // upright on it unless it fell
        [[nodiscard]] TransformInfo plantTransform(
            const PlacementModel& landscape, const FormModel& model, const Form& form,
            const raytracer::PlantPlace& place
        )
        {
            const auto scale = fittedScale(model, form, Float3(place.size));
            const auto foot = place.position + OneY<Float4>() * Float4(bottomLift(model, form, scale));
            const auto turned = orientationOf(landscape.rotation)
                * orientationOf(Float3(Zero<Float>(), place.turn, Zero<Float>()))
                * orientationOf(Float3(Zero<Float>(), Zero<Float>(), place.pitch));
            TransformInfo transform;
            transform.scale = scale * Float3(std::abs(y(landscape.scale)));
            transform.rotation = frameRotation(turned * OneY<Float4>(), turned * OneX<Float4>());
            transform.translation = convert<Float3>(transformMatrix(transformOf(landscape)) * foot);
            return transform;
        }

        // A tree's numbered materials with moss on its dead wood and its roots' earth, not on its leaves
        [[nodiscard]] std::vector<MaterialModel> mossyParts(
            const Mesh& mesh, const std::vector<MaterialModel>& materials, const Float moss, const Float thickness,
            const int seed
        )
        {
            auto overgrown = materials;
            for (auto part = Zero<ASizeT>(); part < overgrown.size(); ++part)
            {
                if (const auto& name = mesh.getMaterials()[part].name;
                    name == TreeModel::WoodMaterial || name == TreeModel::EarthMaterial)
                {
                    overgrown[part] = mossy(overgrown[part], moss, thickness, seed);
                }
            }
            return overgrown;
        }

        // Adds the index to those that changed, once
        void addChanged(std::vector<ASizeT>& changedOut, const ASizeT index)
        {
            if (std::ranges::find(changedOut, index) == changedOut.end())
            {
                changedOut.push_back(index);
            }
        }

        // The mesh that an object's form is, or that a landscape's cuts are taken out of; null for the other forms
        [[nodiscard]] const Mesh* meshIn(const Form& form) noexcept
        {
            const auto* const cut = dynamic_cast<const raytracer::CutMesh*>(&form);
            return cut ? &cut->getMesh() : dynamic_cast<const Mesh*>(&form);
        }

        [[nodiscard]] WaveConditions waveConditions(const WavesModel& waves, const Float unitsPerMeter) noexcept
        {
            return {
                .wind = waves.wind, .direction = waves.direction,
                .fetch = waves.fetch.value_or(std::numeric_limits<Float>::infinity()), .time = waves.time,
                .seed = static_cast<UInt_32>(waves.seed), .unitsPerMeter = unitsPerMeter
            };
        }

        void addMoved(std::vector<SceneObject*>& movedOut, SceneObject* const object)
        {
            if (std::ranges::find(movedOut, object) == movedOut.end())
            {
                movedOut.push_back(object);
            }
        }
    }

    SceneCompiler::SceneCompiler(Scene& sceneIn, Resources& resourcesIn) : scene(&sceneIn), resources(&resourcesIn)
    {
    }

    SceneCompiler::~SceneCompiler() = default;

    void SceneCompiler::apply(const SceneModel& model)
    {
        apply(std::make_shared<const SceneModel>(model));
    }

    bool SceneCompiler::hasQuickForms(const SceneModel& model) noexcept
    {
        return std::ranges::any_of(model.objects, [](const ObjectModel& object)
        {
            return object.form.kind == FormKind::Landscape
                && quickCoarseness(object.form.landscape) > One<UInt_32>();
        });
    }

    void SceneCompiler::apply(std::shared_ptr<const SceneModel> shared, const bool quick)
    {
        assert(shared);
        quickly = quick;
        // kept below: the model before it is compared with it first
        const auto& model = *shared;
        unitsPerMeter = max(model.heat.unitsPerMeter, std::numeric_limits<Float>::min());
        std::vector<ASizeT> changed;
        // also where a file that didn't load is due to be tried again (another scene, a reload)
        const auto rebuilt = !applied || !sameStructure(*applied, model) || resources->retriesLoads()
            || !updateInPlace(model, changed);
        if (rebuilt)
        {
            rebuild(model);
        }
        setPlumes(model);
        applied = std::move(shared);
        if (rebuilt)
        {
            publishInfos();
        }
        else
        {
            publishInfos(changed);
        }
    }

    bool SceneCompiler::updateInPlace(const SceneModel& model, std::vector<ASizeT>& changedOut)
    {
        std::vector<SceneObject*> moved;
        // whether a scattering object's bounds or material changed: the objects of one medium may be others now
        auto regroup = false;
        const auto otherUnits = model.heat.unitsPerMeter != applied->heat.unitsPerMeter;
        const auto hasWaves = [this, otherUnits](const ASizeT index, const ObjectModel& object)
        {
            return otherUnits
                && (object.material.hasWaves()
                    || std::ranges::any_of(numberedMaterials(index, object), &MaterialModel::hasWaves));
        };
        if (otherUnits && std::ranges::any_of(model.objects, plantsHaveWaves))
        {
            return false;
        }
        for (auto& landscape : landscapes)
        {
            // how trees fell on it is found out anew where they or the landscape moved
            const auto elsewhere = [&](const ASizeT index)
            {
                return model.objects[index].placement != applied->objects[index].placement;
            };
            if (std::ranges::any_of(landscape.felled, [&](const FelledTree& felled)
            {
                return elsewhere(landscape.object) || elsewhere(felled.tree.object);
            }))
            {
                landscape.felled.clear();
                landscape.settled = false;
            }
        }
        for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
        {
            if (!objects[index])
            {
                continue;
            }
            const auto& object = model.objects[index];
            const auto& previous = applied->objects[index];
            if (object == previous)
            {
                // (waves are as large as the scene's metres)
                if (hasWaves(index, object))
                {
                    setMaterial(index, object);
                }
                continue;
            }
            changedOut.push_back(index);
            if (object.placement != previous.placement)
            {
                place(*objects[index], transformOf(object, *objects[index]->getForm(), groundUnder(model, index)));
                moved.push_back(objects[index]);
                regroup = regroup || scatters(index);
            }
            // the forms differ in their operands' materials alone, or are generated
            if (object.material != previous.material || (!isGenerated(object.form) && object.form != previous.form)
                || object.meshMaterials != previous.meshMaterials || hasWaves(index, object))
            {
                regroup = regroup || scatters(index);
                setMaterial(index, object);
                regroup = regroup || scatters(index);
            }
            else if (object.temperature != previous.temperature)
            {
                // (its pattern's shaders are kept with the material's, its scattering group goes with the material)
                setMaterial(index, object);
                regroup = regroup || scatters(index);
            }
            if (object.textureTransform != previous.textureTransform)
            {
                setTextureTransform(*objects[index], object.textureTransform);
            }
        }
        updateTrees(model);
        // (all objects stand where they do now, but for those on the ground)
        auto otherPlants = false;
        regroup = updateLandscapes(model, changedOut, moved, otherPlants) || regroup;
        regroup = showTrees(model, changedOut, moved) || regroup;
        placeOnGround(model, changedOut, moved);
        raiseWaves(model, changedOut, moved);
        if (otherPlants)
        {
            for (auto& planted : plants)
            {
                plantObjects(model, planted);
            }
        }
        else
        {
            updatePlants(model, moved);
        }
        if (!changedOut.empty() && !(landscapes.empty() && trees.empty()))
        {
            // those that the edit replaced
            resources->releaseGenerated();
        }
        for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
        {
            if (model.lights[index] == applied->lights[index])
            {
                continue;
            }
            switch (updateLight(index, applied->lights[index], model.lights[index]))
            {
            case LightUpdate::Shaded: break;
            case LightUpdate::Moved: moved.push_back(emitters[index]);
                break;
            case LightUpdate::NeedsRebuild: return false;
            }
        }
        const auto otherBackground = model.background != applied->background
            || (!model.background.clouds.empty() && otherUnits);
        if (otherBackground)
        {
            setBackground(model.background);
        }
        // (after the background that it may follow)
        if (model.ambient != applied->ambient || (otherBackground && model.ambient.backgroundShare))
        {
            setAmbientLight(model.ambient, model.background);
        }
        if (model.fogs != applied->fogs)
        {
            setFogs(model.fogs);
        }
        if (model.heat != applied->heat || otherBackground)
        {
            setHeat(model.heat, model.background);
        }
        updateGlows(changedOut);
        if (otherPlants)
        {
            scene->buildSceneGraph();
        }
        else if (!moved.empty())
        {
            scene->updateSceneGraph(moved);
        }
        if (regroup)
        {
            updateScatteringGroups(model);
        }
        return true;
    }

    bool SceneCompiler::scatters(const ASizeT index) const noexcept
    {
        const auto& object = *objects[index];
        return object.getSubsurfaceShader()
            || std::ranges::any_of(object.getOperandMaterials(), [](const ObjectShader::Material& material)
            {
                return material.subsurface != nullptr;
            });
    }

    std::vector<CompiledObjectInfo> SceneCompiler::objectInfos() const
    {
        std::lock_guard lock(infosMutex);
        return infos;
    }

    std::vector<std::optional<AxisAlignedBoundingBox>> SceneCompiler::objectBounds() const
    {
        std::lock_guard lock(infosMutex);
        std::vector<std::optional<AxisAlignedBoundingBox>> bounds(infos.size());
        for (auto index = Zero<ASizeT>(); index < infos.size(); ++index)
        {
            if (const auto& info = infos[index]; info.compiled && !info.infinite)
            {
                bounds[index].emplace(oneW(convert<Float4>(info.boundsMin)), oneW(convert<Float4>(info.boundsMax)));
            }
        }
        return bounds;
    }

    CompiledObjectInfo SceneCompiler::objectInfo(const ASizeT index) const
    {
        std::lock_guard lock(infosMutex);
        return index < infos.size() ? infos[index] : CompiledObjectInfo{};
    }

    std::vector<CompiledObjectInfo> SceneCompiler::lightInfos() const
    {
        std::lock_guard lock(infosMutex);
        return emitterInfos;
    }

    CompiledObjectInfo SceneCompiler::lightInfo(const ASizeT index) const
    {
        std::lock_guard lock(infosMutex);
        return index < emitterInfos.size() ? emitterInfos[index] : CompiledObjectInfo{};
    }

    std::vector<CompiledObjectInfo> SceneCompiler::fogInfos() const
    {
        std::lock_guard lock(infosMutex);
        return volumeInfos;
    }

    CompiledObjectInfo SceneCompiler::fogInfo(const ASizeT index) const
    {
        std::lock_guard lock(infosMutex);
        return index < volumeInfos.size() ? volumeInfos[index] : CompiledObjectInfo{};
    }

    void SceneCompiler::rebuild(const SceneModel& model)
    {
        auto& sceneObjects = scene->getSceneObjects();
        auto& sceneLights = scene->getLights();
        scene->setGlows({});
        objectGlows.clear();
        sceneObjects.clear();
        sceneLights.clear();
        // after the objects that sample them
        objectShaders.clear();
        waters.clear();
        objects.clear();
        lights.clear();
        emitters.clear();
        glowForms.clear();
        skyLights.clear();
        // the materials that had their indices are gone
        spectra.clear();
        freeSpectra.clear();
        brightTwoSided.clear();
        objectSpectra.clear();
        ambientSpectra.clear();
        backgroundSpectra.clear();
        fogSpectra.clear();
        // (the resources may give up their meshes)
        fogForms.clear();
        landscapes.clear();
        trees.clear();
        plants.clear();
        borrowedMeshes.clear();
        scene->clearColorSpectra();
        // nothing points at a mesh any more; from here to finishBuild the scene fetches all it uses
        resources->startBuild();

        setBackground(model.background);
        setAmbientLight(model.ambient, model.background);
        setFogs(model.fogs);
        setHeat(model.heat, model.background);

        for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
        {
            const auto& light = model.lights[index];
            auto info = std::make_unique<LightInfo>(compiledLight(light));
            info->index = index;
            auto glowing = glowingFormOf(light, *info);
            SceneObject* emitter = nullptr;
            // a photometric light's opening glows; without one it is a point
            const auto opening = light.type == LightType::Photometric && (info->isShape() || info->isForm());
            if (opening
                || (hasEmitter(light) && (light.type != LightType::Form || info->form || glowing || lightMesh(light))))
            {
                auto created = createEmitter(light, *info, glowing);
                created->setPassIndex(lightPassIndex(index));
                emitter = created.get();
                sceneObjects.push_back(std::move(created));
            }
            lights.push_back(info.get());
            emitters.push_back(emitter);
            glowForms.push_back(std::move(glowing));
            sceneLights.push_back(std::move(info));
        }
        // after the model's lights, which keep their indices
        for (const auto& skyLight : skyLightInfos)
        {
            auto info = std::make_unique<LightInfo>(skyLight);
            skyLights.push_back(info.get());
            sceneLights.push_back(std::move(info));
        }

        objects.assign(model.objects.size(), nullptr);
        objectShaders.resize(model.objects.size());
        objectSpectra.resize(model.objects.size());
        std::vector<std::unique_ptr<SceneObject>> created(model.objects.size());
        // all trees at the same time
        std::vector<raytracer::TreeParameters> grown;
        for (const auto& object : model.objects)
        {
            if (object.form.kind == FormKind::Tree)
            {
                grown.push_back(compileTree(object.form.tree));
            }
            else if (object.form.kind == FormKind::Landscape)
            {
                addTrees(object.plants, grown);
            }
        }
        resources->growTrees(grown);
        // the landscapes last: their clearings lie around the others
        for (const auto landscape : {false, true})
        {
            for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
            {
                const auto& object = model.objects[index];
                if ((object.form.kind == FormKind::Landscape) != landscape)
                {
                    continue;
                }
                created[index] = createObject(model, index);
                if (!created[index])
                {
                    continue;
                }
                created[index]->setPassIndex(objectPassIndex(index));
                objects[index] = created[index].get();
                setMaterial(index, object);
                setTextureTransform(*created[index], object.textureTransform);
            }
        }
        for (auto& landscape : landscapes)
        {
            landscape.trees = treesOn(model, landscape);
            settleLandscape(model, landscape);
        }
        std::vector<ASizeT> changed;
        std::vector<SceneObject*> moved;
        [[maybe_unused]] const auto scattering = showTrees(model, changed, moved);
        placeOnGround(model, changed, moved);
        raiseWaves(model, changed, moved);
        for (auto& object : created)
        {
            if (object)
            {
                sceneObjects.push_back(std::move(object));
            }
        }
        for (auto& planted : plants)
        {
            plantObjects(model, planted);
        }

        scene->buildSceneGraph();
        updateScatteringGroups(model);
        updateGlows({});
        // what neither this scene nor the one before it fetched, and the generated meshes that an edit replaced
        resources->finishBuild();
        resources->releaseGenerated();
    }

    SceneCompiler::LightUpdate
    SceneCompiler::updateLight(const ASizeT index, const LightModel& previous, const LightModel& light)
    {
        // assigned in place: the emitter keeps pointing at the light
        auto compiled = compiledLight(light, &previous, lights[index]);
        *lights[index] = std::move(compiled);
        lights[index]->index = index;
        auto* emitter = emitters[index];
        // (a glowing form that is there already stays: its facets and its warning once)
        auto glowing = light.type == LightType::Form && sameFormLightShape(previous, light)
                           ? glowForms[index]
                           : glowingFormOf(light, *lights[index]);
        if (light.type == LightType::Form
            && (lights[index]->form || glowing || lightMesh(light)) != (emitter != nullptr))
        {
            return LightUpdate::NeedsRebuild;
        }
        if (!emitter)
        {
            return LightUpdate::Shaded;
        }
        setEmitterMaterial(*emitter, light, *lights[index], glowing);
        if (light.type == LightType::Form)
        {
            // the light's form may be a new one; the former glowing form goes after the emitter has let go of it
            setEmitterForm(*emitter, light, *lights[index], glowing);
            glowForms[index] = std::move(glowing);
        }
        if (light.type == LightType::Spot)
        {
            // its form depends on its sizes, shapes and housing
            if (sameSpotEmitter(previous, light))
            {
                return LightUpdate::Shaded;
            }
            emitter->setForm(spotEmitterForm(light));
            placeEmitter(*emitter, light);
            return LightUpdate::Moved;
        }
        if (light.type == LightType::Photometric)
        {
            if (lights[index]->isForm())
            {
                // an opening with a height: the light's form is a new one
                emitter->setForm(lights[index]->form->form.get());
                placeOpeningSolid(*emitter, light, lights[index]->photometric->profile.get());
                return sameOpeningEmitter(previous, light) ? LightUpdate::Shaded : LightUpdate::Moved;
            }
            const auto& opening = lights[index]->shape;
            if (!opening || sameOpeningEmitter(previous, light))
            {
                return LightUpdate::Shaded;
            }
            placeOpeningEmitter(*emitter, light, *opening);
            return LightUpdate::Moved;
        }
        if (sameEmitterPlacement(previous, light))
        {
            return LightUpdate::Shaded;
        }
        placeEmitter(*emitter, light);
        return LightUpdate::Moved;
    }

    std::unique_ptr<SceneObject> SceneCompiler::createObject(const SceneModel& wholeModel, const ASizeT index)
    {
        const auto& model = wholeModel.objects[index];
        auto object = std::make_unique<SceneObject>(objectId(model, index));
        if (model.form.kind == FormKind::Landscape)
        {
            auto parameters = landscapeParameters(wholeModel, index, true);
            auto landscape = resources->getLandscape(parameters);
            object->setForm(landscape.mesh.get());
            auto& compiled = landscapes.emplace_back();
            compiled.object = index;
            compiled.parameters = std::move(parameters);
            compiled.cuts = landscapeCuts(wholeModel, index, true);
            compiled.cut = cutOut(model, compiled.cuts, *landscape.mesh);
            if (compiled.cut)
            {
                object->setForm(static_cast<const Form*>(compiled.cut.get()));
            }
            compiled.landscape = std::move(landscape);
        }
        else if (model.form.kind == FormKind::Tree)
        {
            auto parameters = compileTree(model.form.tree);
            auto tree = resources->getTree(parameters);
            object->setForm(tree.mesh.get());
            auto& compiled = trees.emplace_back();
            compiled.object = index;
            compiled.bounds = tree.mesh->getBounding();
            compiled.shown = parameters;
            compiled.parameters = std::move(parameters);
            compiled.tree = std::move(tree);
        }
        else if (auto form = compileForm(model.form, meshLookup()))
        {
            object->setForm(std::move(form));
        }
        else if (model.form.kind != FormKind::Mesh)
        {
            // a CSG form or layer whose operands don't fit (a mesh that isn't closed), not the mesh it keeps the name
            // of
            Log.error([name = model.name] { return "Object '" + name + "': its CSG form doesn't compile"; });
            return nullptr;
        }
        else
        {
            const auto* mesh = resources->getMesh(model.form.mesh);
            if (!mesh || mesh->getFaceCount() == Zero<ASizeT>())
            {
                Log.error([name = model.name, mesh = model.form.mesh]
                {
                    return "Object '" + name + "': mesh '" + mesh + "' not found in data/meshes";
                });
                return nullptr;
            }
            object->setForm(mesh);
        }

        // (one that stands on the ground once the landscapes are there)
        place(*object, transformOf(model, *object->getForm(), Zero<Float>()));
        return object;
    }

    LandscapeParameters SceneCompiler::landscapeParameters(
        const SceneModel& model, const ASizeT index, const bool warn
    ) const
    {
        const auto& landscape = model.objects[index].form.landscape;
        auto parameters = compileLandscape(landscape, [&](const std::string& name)
        {
            return footprintOf(model, index, name, true, warn, "clearing");
        });
        if (quickly)
        {
            parameters.coarseness = quickCoarseness(landscape);
        }
        return parameters;
    }

    std::vector<FormOperandModel>
    SceneCompiler::landscapeCuts(const SceneModel& model, const ASizeT index, const bool warn) const
    {
        return scenemodel::landscapeCuts(model.objects[index].form.landscape, [&](const std::string& name)
        {
            return footprintOf(model, index, name, false, warn, "cut");
        });
    }

    ObjectsFootprint SceneCompiler::footprintOf(
        const SceneModel& model, const ASizeT index, const std::string& name, const bool grounded, const bool warn,
        const char* const use
    ) const
    {
        const auto& landscape = model.objects[index];
        // (its placement has no part of its ground, bottomLift)
        const auto toLandscape = inverse(transformMatrix(transformOf(landscape.placement)));
        ObjectsFootprint footprint;
        for (auto other = Zero<ASizeT>(); other < model.objects.size(); ++other)
        {
            if (model.objects[other].name != name || model.objects[other].form.kind == FormKind::Landscape
                || !objects[other] || !objects[other]->isFinite())
            {
                continue;
            }
            // (one that stands on the ground as on the sea: the ground follows from the clearing)
            const auto onGround = model.objects[other].placement.anchor == Anchor::Ground;
            if (onGround && !grounded)
            {
                continue;
            }
            const auto matrix = toLandscape * transformMatrix(
                transformOf(model.objects[other], *objects[other]->getForm(), y(landscape.placement.translation))
            );
            // (a tree's as if it stood on level ground: how it falls depends on the clearings)
            const auto tree = std::ranges::find(trees, other, &CompiledTree::object);
            const auto bounds = tree != trees.end() ? tree->bounds : objects[other]->getForm()->getBounding();
            const auto left = bounds.minimum;
            for (const auto& back : {left, blend<true, false, false, false>(left, bounds.maximum)})
            {
                for (const auto& low : {back, blend<false, false, true, false>(back, bounds.maximum)})
                {
                    for (const auto& corner : {low, blend<false, true, false, false>(low, bounds.maximum)})
                    {
                        const auto at = matrix * oneW(corner);
                        // (a landscape scaled to nothing has no inside to stand in)
                        if (allTrue(zeroW(abs(at)) <= Float4(std::numeric_limits<Float>::max())))
                        {
                            footprint.corners.push_back(at);
                            if (!onGround)
                            {
                                footprint.lowest = min(footprint.lowest.value_or(y(at)), y(at));
                            }
                        }
                    }
                }
            }
        }
        if (footprint.corners.empty() && warn)
        {
            Log.warn([name, landscape = landscape.name, use = std::string(use), grounded]
            {
                return "Landscape '" + landscape + "': no object '" + name + "' with bounds"
                    + (grounded ? "" : " that doesn't stand on the ground") + " for its " + use;
            });
        }
        return footprint;
    }

    std::unique_ptr<const raytracer::CutMesh> SceneCompiler::cutOut(
        const ObjectModel& object, const std::vector<FormOperandModel>& cuts, const Mesh& ground
    ) const
    {
        if (cuts.empty())
        {
            return nullptr;
        }
        // after those of the pits' earth
        auto nextMaterial = static_cast<UInt_32>(ground.getMaterials().size()) + One<UInt_32>();
        auto cut = compileCuts(ground, cuts, meshLookup(), nextMaterial);
        if (!cut)
        {
            Log.error([name = object.name]
            {
                return "Landscape '" + name
                    + "': its cuts don't compile (one is no finite solid, or they are too many): it stays whole";
            });
        }
        return cut;
    }

    bool SceneCompiler::updateLandscapes(
        const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<SceneObject*>& movedOut,
        bool& replantedOut
    )
    {
        auto regroup = false;
        for (auto& landscape : landscapes)
        {
            const auto index = landscape.object;
            const auto& object = model.objects[index];
            const auto& previous = applied->objects[index];
            auto wanted = landscapeParameters(model, index, object.form != previous.form);
            if (wanted != landscape.parameters)
            {
                landscape.parameters = std::move(wanted);
                showGround(model, landscape, resources->getLandscape(landscape.parameters));
                landscape.settled = false;
            }
            if (auto cuts = landscapeCuts(model, index, object.form != previous.form); cuts != landscape.cuts)
            {
                const auto sameSolids = sameCuts(cuts, landscape.cuts);
                landscape.cuts = std::move(cuts);
                if (!sameSolids)
                {
                    showGround(model, landscape, raytracer::Landscape(landscape.landscape));
                    landscape.settled = false;
                }
                // (the materials of their walls)
                setMaterial(index, object);
                regroup = regroup || scatters(index);
                addChanged(changedOut, index);
            }
            auto standing = treesOn(model, landscape);
            if (landscape.settled && standing == landscape.trees && object.storm == previous.storm
                && std::ranges::equal(object.plants, previous.plants, samePlaces))
            {
                continue;
            }
            if (landscape.dug)
            {
                // (what it took to generate is told as it was)
                const auto seconds = landscape.landscape.seconds;
                showGround(model, landscape, resources->getLandscape(landscape.parameters));
                landscape.landscape.seconds = seconds;
            }
            if (!plants.empty() && !replantedOut)
            {
                removePlants();
                replantedOut = true;
            }
            std::erase_if(plants, [index](const CompiledPlants& planted) { return planted.landscape == index; });
            landscape.trees = std::move(standing);
            settleLandscape(model, landscape);
            regroup = regroup || scatters(index);
            addMoved(movedOut, objects[index]);
            addChanged(changedOut, index);
        }
        replantedOut = replantedOut || std::ranges::any_of(plants, [](const CompiledPlants& planted)
        {
            return planted.standing.empty() && !planted.places.empty();
        });
        return regroup;
    }

    void SceneCompiler::showGround(const SceneModel& model, CompiledLandscape& landscape, raytracer::Landscape&& ground)
    {
        const auto& object = model.objects[landscape.object];
        auto& target = *objects[landscape.object];
        // (its object borrows the one before until it has the new one)
        auto cut = cutOut(object, landscape.cuts, *ground.mesh);
        target.setForm(cut ? static_cast<const Form*>(cut.get()) : ground.mesh.get());
        place(target, transformOf(object, *ground.mesh, Zero<Float>()));
        landscape.cut = std::move(cut);
        landscape.landscape = std::move(ground);
        landscape.dug = false;
        // the earth of its pits
        if (target.getOperandMaterials().size() != numberedMaterials(landscape.object, object).size())
        {
            setMaterial(landscape.object, object);
        }
    }

    void SceneCompiler::settleLandscape(const SceneModel& model, CompiledLandscape& landscape)
    {
        const auto& object = model.objects[landscape.object];
        const auto& parameters = landscape.parameters;
        const auto ground = landscape.landscape.mesh;
        auto planted = placedPlants(object, landscape);
        auto standing = standingTrunks(
            object.plants, parameters.size,
            planted ? std::span<const raytracer::PlantPlace>(planted->places)
                    : std::span<const raytracer::PlantPlace>{},
            landscape.trees.trunks
        );
        landscape.felled = fellTrees(landscape.trees.falling, *ground, parameters, standing);
        std::vector<raytracer::GroundPit> pits;
        for (const auto& felled : landscape.felled)
        {
            if (felled.place && felled.tree.pit.radius > Zero<Float>())
            {
                pits.push_back(felled.tree.pit);
            }
        }
        if (planted)
        {
            const auto start = std::chrono::steady_clock::now();
            std::vector<Float> crownRadii;
            std::ranges::transform(planted->kinds, std::back_inserter(crownRadii), &CompiledPlantKind::crownRadius);
            const auto fates = damagePlants(
                object.plants, object.storm, *ground, parameters, crownRadii, standing, planted->places
            );
            planted->seconds += std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - start).count();
            damageForms(object.plants, fates, *planted);
            for (const auto& fate : fates)
            {
                planted->moss.push_back(fate.moss);
                if (fate.pit)
                {
                    pits.push_back(*fate.pit);
                }
            }
        }
        if (!pits.empty())
        {
            auto dug = parameters;
            dug.pits = pits;
            auto holes = resources->getLandscape(dug);
            holes.seconds += landscape.landscape.seconds;
            showGround(model, landscape, std::move(holes));
            landscape.dug = true;
            if (planted)
            {
                raytracer::settlePlants(pits, parameters.size, planted->places);
            }
        }
        landscape.settled = true;
        if (!planted)
        {
            return;
        }
        CompiledPlantsInfo all;
        for (const auto& kind : planted->kinds)
        {
            all.dead += kind.dead;
            all.snapped += kind.snapped;
            all.uprooted += kind.uprooted;
            all.meshes += kind.forms.size();
        }
        Log.info([name = object.name, count = planted->places.size(), seconds = planted->seconds, all]
        {
            return std::format(
                "Plants: {} on '{}', placed in {:.3f}s, {} forms ({} dead, {} broken, {} uprooted)", count, name,
                seconds, all.meshes, all.dead, all.snapped, all.uprooted
            );
        });
        plants.push_back(std::move(*planted));
    }

    LandscapeTrees SceneCompiler::treesOn(const SceneModel& model, const CompiledLandscape& landscape) const
    {
        LandscapeTrees found;
        for (const auto& tree : trees)
        {
            const auto& object = model.objects[tree.object];
            const auto& at = object.placement.translation;
            if (object.placement.anchor != Anchor::Ground)
            {
                continue;
            }
            if (const auto ground = groundBelow(x(at), z(at)); !ground || ground->first != landscape.object)
            {
                continue;
            }
            const auto matrix = toLandscape(model, tree.object, landscape.object);
            const auto foot = matrix * OneW<Float4>();
            // (a landscape scaled to nothing)
            if (!allTrue(abs(foot) <= Float4(std::numeric_limits<Float>::max())))
            {
                continue;
            }
            if (object.form.tree.stems == 1)
            {
                found.trunks.emplace_back(x(foot), z(foot));
            }
            if (landscape.cut)
            {
                // (one on the floor of a cut has no slope to fall on)
                const auto under = raytracer::groundAt(*landscape.landscape.mesh, x(foot), z(foot));
                if (!under || y(foot) < under->first - static_cast<Float>(1e-3) * object.form.tree.height)
                {
                    continue;
                }
            }
            if (const auto falling = fallingTree(object, tree.object, matrix))
            {
                found.falling.push_back(*falling);
            }
        }
        if (found.falling.empty() && !(model.objects[landscape.object].storm.speed > Zero<Float>()))
        {
            // nothing falls
            found.trunks.clear();
        }
        return found;
    }

    MFloat4x4 SceneCompiler::toLandscape(const SceneModel& model, const ASizeT index, const ASizeT landscape) const
    {
        return inverse(transformMatrix(transformOf(model.objects[landscape].placement))) * transformMatrix(
            transformOf(model.objects[index], *objects[index]->getForm(), groundUnder(model, index))
        );
    }

    const FelledTree* SceneCompiler::felledTree(const ASizeT index) const noexcept
    {
        for (const auto& landscape : landscapes)
        {
            for (const auto& felled : landscape.felled)
            {
                if (felled.tree.object == index)
                {
                    return &felled;
                }
            }
        }
        return nullptr;
    }

    void SceneCompiler::updateTrees(const SceneModel& model)
    {
        for (auto& tree : trees)
        {
            if (auto wanted = compileTree(model.objects[tree.object].form.tree); wanted != tree.parameters)
            {
                tree.bounds = resources->getTree(wanted).mesh->getBounding();
                tree.parameters = std::move(wanted);
            }
        }
    }

    bool SceneCompiler::showTrees(
        const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<SceneObject*>& movedOut
    )
    {
        // as each stands or lies, and those that are new at the same time
        std::vector<raytracer::TreeParameters> states;
        for (const auto& tree : trees)
        {
            const auto& object = model.objects[tree.object];
            auto& wanted = states.emplace_back(tree.parameters);
            if (const auto* const felled = felledTree(tree.object))
            {
                const auto ground = groundBelow(
                    x(object.placement.translation), z(object.placement.translation)
                );
                wanted.damage = onGround(
                    tree.parameters.damage, *felled, object.form.tree.condition,
                    ground ? inverse(toLandscape(model, tree.object, ground->first)) : Identity<MFloat4x4>()
                );
            }
        }
        resources->growTrees(states);

        auto regroup = false;
        for (auto number = Zero<ASizeT>(); number < trees.size(); ++number)
        {
            auto& tree = trees[number];
            auto& wanted = states[number];
            const auto index = tree.object;
            const auto& object = model.objects[index];
            const auto& condition = object.form.tree.condition;
            const auto& scale = object.placement.scale;
            const auto thickness = object.form.tree.trunkRadius
                * max(max(std::abs(x(scale)), std::abs(y(scale))), std::abs(z(scale)));
            const auto moss = mossAfter(condition, yearsDead(condition, wanted.damage));
            const auto otherForm = wanted != tree.shown;
            if (!otherForm && moss == tree.moss && (thickness == tree.thickness || !(moss > Zero<Float>())))
            {
                continue;
            }
            tree.moss = moss;
            tree.thickness = thickness;
            if (otherForm)
            {
                auto grown = resources->getTree(wanted);
                objects[index]->setForm(grown.mesh.get());
                place(*objects[index], transformOf(object, *grown.mesh, groundUnder(model, index)));
                tree.shown = std::move(wanted);
                tree.tree = std::move(grown);
                addMoved(movedOut, objects[index]);
            }
            // (its leaves' material comes and goes with them)
            setMaterial(index, object);
            regroup = regroup || scatters(index);
            addChanged(changedOut, index);
        }
        return regroup;
    }

    std::optional<std::pair<ASizeT, Float>> SceneCompiler::groundBelow(const Float x, const Float z) const noexcept
    {
        std::optional<std::pair<ASizeT, Float>> highest;
        for (const auto& landscape : landscapes)
        {
            const auto& object = *objects[landscape.object];
            const auto above = vectorization::y(worldBounds(object).maximum) + One<Float>();
            const auto down = RayCast(
                Ray(Float4(x, above, z, One<Float>()), -OneY<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                std::numeric_limits<Float>::max()
            );
            FacetIntersection hit;
            if (const auto distance = object.findNearestIntersection(down, nullptr, hit);
                distance < down.maxDistance && (!highest || above - distance > highest->second))
            {
                highest.emplace(landscape.object, above - distance);
            }
        }
        return highest;
    }

    Float SceneCompiler::groundUnder(const SceneModel& model, const ASizeT index) const noexcept
    {
        const auto& object = model.objects[index];
        const auto& placement = object.placement;
        if (placement.anchor != Anchor::Ground || object.form.kind == FormKind::Landscape)
        {
            return Zero<Float>();
        }
        const auto ground = groundBelow(x(placement.translation), z(placement.translation));
        if (!ground)
        {
            return Zero<Float>();
        }
        if (const auto* const felled = felledTree(index);
            felled && felled->place && felled->tree.pit.radius > Zero<Float>())
        {
            return y(transformMatrix(transformOf(model.objects[ground->first].placement)) * felled->foot);
        }
        return ground->second;
    }

    void SceneCompiler::placeOnGround(
        const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<SceneObject*>& movedOut
    )
    {
        if (landscapes.empty())
        {
            return;
        }
        for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
        {
            const auto& object = model.objects[index];
            if (!objects[index] || object.placement.anchor != Anchor::Ground
                || object.form.kind == FormKind::Landscape)
            {
                continue;
            }
            const auto transform = transformOf(object, *objects[index]->getForm(), groundUnder(model, index));
            if (allTrue(transform.translation == objects[index]->getTransform().translation))
            {
                continue;
            }
            place(*objects[index], transform);
            addMoved(movedOut, objects[index]);
            addChanged(changedOut, index);
        }
    }

    std::optional<CompiledPlants>
    SceneCompiler::placedPlants(const ObjectModel& object, const CompiledLandscape& landscape) const
    {
        if (object.plants.empty())
        {
            return std::nullopt;
        }
        CompiledPlants planted;
        planted.landscape = landscape.object;
        std::vector<raytracer::TreeParameters> grown;
        addTrees(object.plants, grown);
        resources->growTrees(grown);
        std::vector<raytracer::PlantSpread> spreads;
        for (const auto& model : object.plants)
        {
            auto& kind = planted.kinds.emplace_back();
            auto radius = Zero<Float>();
            auto complete = true;
            for (const auto& form : plantForms(model))
            {
                auto shared = sharedForm(form);
                if (!shared || shared->isInfinite())
                {
                    Log.error([ground = object.name, name = model.name]
                    {
                        return "Landscape '" + ground + "': its plants '" + name + "' have no finite form";
                    });
                    complete = false;
                    break;
                }
                radius = max(radius, crownRadius(*shared, fittedScale(form, *shared, One<Float3>())));
                kind.forms.push_back(std::move(shared));
            }
            spreads.push_back(compilePlants(model, radius));
            kind.crownRadius = radius;
            if (!complete)
            {
                // (it keeps its place in the list)
                spreads.back().density = Zero<Float>();
            }
        }
        const auto start = std::chrono::steady_clock::now();
        planted.places = raytracer::placePlants(
            *landscape.landscape.mesh, landscape.parameters.size, landscape.parameters.clearings, spreads,
            landscape.cut ? &landscape.cut->getCuts() : nullptr
        );
        planted.seconds = std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - start).count();
        for (const auto& plant : planted.places)
        {
            ++planted.kinds[plant.kind].count;
        }
        if (planted.places.size() == raytracer::MaxPlants)
        {
            Log.warn([name = object.name]
            {
                return "Landscape '" + name + "': no more than " + std::to_string(raytracer::MaxPlants) + " plants";
            });
        }
        return planted;
    }

    void SceneCompiler::damageForms(
        const std::vector<PlantsModel>& models, const std::vector<PlantFate>& fates, CompiledPlants& planted
    ) const
    {
        // what each form after those of the variants was made of
        struct State
        {
            UInt_32 kind;
            UInt_32 variant;
            raytracer::TreeDamage damage;
            UInt_32 form;
        };
        std::vector<State> states;
        std::vector<raytracer::TreeParameters> damaged;
        // per kind and variant
        std::vector<std::vector<raytracer::TreeParameters>> grown;
        for (const auto& model : models)
        {
            auto& ofKind = grown.emplace_back();
            if (model.plant.form.kind == FormKind::Tree)
            {
                for (const auto& form : plantForms(model))
                {
                    ofKind.push_back(compileTree(form.tree));
                }
            }
        }
        for (auto index = Zero<ASizeT>(); index < fates.size(); ++index)
        {
            auto& plant = planted.places[index];
            if (grown[plant.kind].empty())
            {
                continue;
            }
            const auto& tree = grown[plant.kind][plant.variant];
            auto wanted = fates[index].damage;
            auto& kind = planted.kinds[plant.kind];
            kind.dead += wanted.fall == raytracer::TreeFall::Standing && wanted.decay > Zero<Float>() ? 1 : 0;
            kind.snapped += wanted.fall == raytracer::TreeFall::Snapped ? 1 : 0;
            kind.uprooted += wanted.fall == raytracer::TreeFall::Uprooted ? 1 : 0;
            // (all trees of a variant lose the same parts first)
            wanted.seed = tree.seed;
            if (wanted.isNone() || tree.damage == wanted)
            {
                continue;
            }
            const auto known = std::ranges::find_if(states, [&](const State& state)
            {
                return state.kind == plant.kind && state.variant == plant.variant && state.damage == wanted;
            });
            if (known != states.end())
            {
                plant.variant = known->form;
                continue;
            }
            auto parameters = tree;
            parameters.damage = wanted;
            auto& forms = kind.forms;
            states.push_back({plant.kind, plant.variant, wanted, static_cast<UInt_32>(forms.size())});
            plant.variant = states.back().form;
            // (its place, until all are known)
            forms.emplace_back();
            damaged.push_back(std::move(parameters));
        }
        resources->growTrees(damaged);
        for (auto index = Zero<ASizeT>(); index < states.size(); ++index)
        {
            planted.kinds[states[index].kind].forms[states[index].form] = resources->getTree(damaged[index]).mesh;
        }
    }

    void SceneCompiler::addTrees(
        const std::vector<PlantsModel>& models, std::vector<raytracer::TreeParameters>& treesOut
    )
    {
        for (const auto& model : models)
        {
            if (model.plant.form.kind == FormKind::Tree)
            {
                std::ranges::transform(plantForms(model), std::back_inserter(treesOut), [](const FormModel& form)
                {
                    return compileTree(form.tree);
                });
            }
        }
    }

    void SceneCompiler::plantObjects(const SceneModel& model, CompiledPlants& planted)
    {
        const auto& landscape = model.objects[planted.landscape];
        auto& sceneObjects = scene->getSceneObjects();
        planted.standing.clear();
        planted.standing.reserve(planted.places.size());
        for (const auto& plant : planted.places)
        {
            const auto& kind = landscape.plants[plant.kind];
            const auto& form = *planted.kinds[plant.kind].forms[plant.variant];
            auto object = std::make_unique<SceneObject>(kind.name);
            object->setForm(&form);
            object->setPassIndex(objectPassIndex(planted.landscape));
            place(*object, plantTransform(landscape.placement, kind.plant.form, form, plant));
            planted.standing.push_back(object.get());
            sceneObjects.push_back(std::move(object));
        }
        planted.glows.clear();
        for (auto kind = Zero<ASizeT>(); kind < planted.kinds.size(); ++kind)
        {
            shadePlants(landscape.plants[kind], planted, kind);
        }
    }

    void SceneCompiler::removePlants()
    {
        auto count = Zero<ASizeT>();
        for (const auto& planted : plants)
        {
            count += planted.standing.size();
        }
        auto& sceneObjects = scene->getSceneObjects();
        sceneObjects.erase(sceneObjects.end() - static_cast<std::ptrdiff_t>(count), sceneObjects.end());
        for (auto& planted : plants)
        {
            planted.standing.clear();
            for (auto& kind : planted.kinds)
            {
                // after the objects that sample them
                kind.shaders.clear();
                holdSpectra(kind.spectra, {});
            }
        }
    }

    void SceneCompiler::shadePlants(const PlantsModel& model, CompiledPlants& planted, const ASizeT kind)
    {
        auto& compiled = planted.kinds[kind];
        if (compiled.count == Zero<ASizeT>())
        {
            return;
        }
        // (a variant without leaves has no material of theirs, one that broke has its wood's)
        std::vector<std::vector<MaterialModel>> numbered;
        std::vector<const Mesh*> meshes;
        for (const auto& form : compiled.forms)
        {
            const auto* const mesh = dynamic_cast<const Mesh*>(form.get());
            meshes.push_back(mesh);
            numbered.push_back(
                mesh ? numberedMaterials(*mesh, model.plant.meshMaterials) : operandMaterials(model.plant.form)
            );
        }
        // each plant has shaders of its own; what they sample without owning it lives as long as the kind's
        std::vector<std::unique_ptr<const MaterialShader>> inner;
        std::vector<UInt_32> held;
        std::vector<UInt_32> taken;
        for (auto index = Zero<ASizeT>(); index < planted.places.size(); ++index)
        {
            const auto& plant = planted.places[index];
            if (plant.kind != kind)
            {
                continue;
            }
            taken.clear();
            auto& target = *planted.standing[index];
            if (const auto moss = planted.moss[index]; moss > Zero<Float>() && meshes[plant.variant])
            {
                // (as large as the plant's own form is scaled: plantTransform)
                const auto thickness = model.plant.form.tree.trunkRadius * x(abs(target.getTransform().scale));
                const auto seed = static_cast<int>(index % static_cast<ASizeT>(LayerPlaceModel::MaxSeed));
                shade(
                    target, mossy(model.plant.material, moss, thickness, seed),
                    mossyParts(*meshes[plant.variant], numbered[plant.variant], moss, thickness, seed),
                    TemperatureModel{}, inner, taken
                );
            }
            else
            {
                shade(target, model.plant.material, numbered[plant.variant], TemperatureModel{}, inner, taken);
            }
            // the same for each of them: held once
            for (const auto spectrum : taken)
            {
                if (std::ranges::find(held, spectrum) == held.end())
                {
                    held.push_back(spectrum);
                }
            }
        }
        compiled.shaders = std::move(inner);
        holdSpectra(compiled.spectra, std::move(held));
    }

    void SceneCompiler::updatePlants(const SceneModel& model, std::vector<SceneObject*>& movedOut)
    {
        for (auto& planted : plants)
        {
            const auto& now = model.objects[planted.landscape];
            const auto& before = applied->objects[planted.landscape];
            if (now.placement != before.placement)
            {
                for (auto index = Zero<ASizeT>(); index < planted.places.size(); ++index)
                {
                    const auto& plant = planted.places[index];
                    place(*planted.standing[index], plantTransform(
                        now.placement, now.plants[plant.kind].plant.form,
                        *planted.kinds[plant.kind].forms[plant.variant], plant
                    ));
                }
                movedOut.insert(movedOut.end(), planted.standing.begin(), planted.standing.end());
            }
            for (auto kind = Zero<ASizeT>(); kind < planted.kinds.size(); ++kind)
            {
                if (now.plants[kind].plant != before.plants[kind].plant)
                {
                    shadePlants(now.plants[kind], planted, kind);
                }
            }
        }
    }

    const Mesh* SceneCompiler::meshOf(const FormModel& form, std::vector<std::shared_ptr<const Mesh>>& holder) const
    {
        if (!isGenerated(form))
        {
            return resources->getMesh(form.mesh);
        }
        auto mesh = form.kind == FormKind::Tree ? resources->getTree(compileTree(form.tree)).mesh
                                                : resources->getLandscape(compileLandscape(form.landscape)).mesh;
        if (std::ranges::find(holder, mesh) == holder.end())
        {
            holder.push_back(mesh);
        }
        return mesh.get();
    }

    void SceneCompiler::setMaterial(const ASizeT index, const ObjectModel& object)
    {
        // the old products go as the new shaders replace them, the inner shaders they sample only after them
        std::vector<std::unique_ptr<const MaterialShader>> inner;
        std::vector<UInt_32> held;
        auto own = ownMaterial(index, object);
        waters.resize(objects.size());
        waters[index].reset();
        if (own.wavy())
        {
            auto& waves = own.channelOverride(MaterialChannel::Bump)->waves;
            auto& water = waters[index].emplace();
            water.conditions = wavesOn(index, waves);
            if (std::isfinite(water.conditions.fetch))
            {
                waves.fetch = water.conditions.fetch;
            }
        }
        shade(
            *objects[index], own, numberedMaterials(index, object), object.temperature, inner,
            held
        );
        objectShaders[index] = std::move(inner);
        holdSpectra(objectSpectra[index], std::move(held));
    }

    void SceneCompiler::shade(
        SceneObject& target, const MaterialModel& material, const std::vector<MaterialModel>& numbered,
        const TemperatureModel& temperature, std::vector<std::unique_ptr<const MaterialShader>>& inner,
        std::vector<UInt_32>& held
    )
    {
        const auto hold = [&held](const ObjectShader::Material& compiled)
        {
            for (const auto* spectrum : {
                     &compiled.diffusionSpectrum, &compiled.reflectanceSpectrum, &compiled.specularSpectrum,
                     &compiled.emittanceSpectrum, &compiled.translucencySpectrum, &compiled.transmittanceSpectrum,
                     &compiled.subsurfaceSpectrum
                 })
            {
                for (const auto taken : {spectrum->index, spectrum->beyond})
                {
                    if (taken != ObjectShader::ChannelSpectrum::None)
                    {
                        held.push_back(taken);
                    }
                }
            }
            for (const auto taken : {compiled.edgeSpectrum, compiled.edgeBeyond})
            {
                if (taken != ObjectShader::ChannelSpectrum::None)
                {
                    held.push_back(taken);
                }
            }
        };
        auto own = compileMaterial(material, inner);
        hold(own);
        target.setMaterial(std::move(own));
        std::vector<ObjectShader::Material> operands;
        for (const auto& each : numbered)
        {
            operands.push_back(compileMaterial(each, inner));
            hold(operands.back());
        }
        target.setOperandMaterials(std::move(operands));
        target.setTemperature(compileTemperature(temperature, inner));
    }

    ObjectTemperature SceneCompiler::compileTemperature(
        const TemperatureModel& model, std::vector<std::unique_ptr<const MaterialShader>>& inner
    )
    {
        ObjectTemperature temperature;
        if (model.celsius)
        {
            temperature.kelvin = kelvinOf(*model.celsius);
            temperature.conductance = model.conductance;
        }
        if (model.pattern)
        {
            temperature.pattern = compileChannel(*model.pattern, inner);
            temperature.span = model.span;
        }
        return temperature;
    }

    std::vector<MaterialModel>
    SceneCompiler::numberedMaterials(const ASizeT index, const ObjectModel& object) const
    {
        if (object.form.kind != FormKind::Mesh && !isGenerated(object.form))
        {
            return operandMaterials(object.form);
        }
        // the mesh that it has now: a tree's by how it fell, a landscape's with its pits
        const auto* const mesh = meshIn(*objects[index]->getForm());
        if (!mesh)
        {
            return {};
        }
        auto materials = numberedMaterials(*mesh, object.meshMaterials);
        if (const auto landscape = std::ranges::find(landscapes, index, &CompiledLandscape::object);
            landscape != landscapes.end() && landscape->cut)
        {
            std::ranges::move(cutMaterials(landscape->cuts), std::back_inserter(materials));
        }
        if (const auto tree = std::ranges::find(trees, index, &CompiledTree::object);
            tree != trees.end() && tree->moss > Zero<Float>())
        {
            return mossyParts(*mesh, materials, tree->moss, tree->thickness, object.form.tree.seed);
        }
        return materials;
    }

    MaterialModel SceneCompiler::ownMaterial(const ASizeT index, const ObjectModel& object) const
    {
        const auto tree = std::ranges::find(trees, index, &CompiledTree::object);
        return tree != trees.end() ? mossy(object.material, tree->moss, tree->thickness, object.form.tree.seed)
                                   : object.material;
    }

    std::shared_ptr<const WaterWaves> SceneCompiler::wavesOf(const WaveConditions& conditions)
    {
        std::erase_if(seas, [](const CompiledSea& sea) { return sea.waves.expired(); });
        const auto known = std::ranges::find(seas, conditions, &CompiledSea::conditions);
        if (known != seas.end())
        {
            return known->waves.lock();
        }
        auto waves = std::make_shared<const WaterWaves>(conditions);
        seas.push_back({conditions, waves, {}});
        return waves;
    }

    std::shared_ptr<const WaterFoam> SceneCompiler::foamOf(const WaveConditions& conditions)
    {
        const auto waves = wavesOf(conditions);
        auto& sea = *std::ranges::find(seas, conditions, &CompiledSea::conditions);
        auto foam = sea.foam.lock();
        if (!foam)
        {
            foam = std::make_shared<const WaterFoam>(waves, conditions.wind);
            sea.foam = foam;
        }
        return foam;
    }

    WaveConditions SceneCompiler::wavesOn(const ASizeT index, const WavesModel& waves) const
    {
        auto conditions = waveConditions(waves, unitsPerMeter);
        const auto& object = *objects[index];
        if (!waves.fetch && object.isFinite())
        {
            // (the still water's, whose size the waves don't change)
            const auto* const wavy = dynamic_cast<const WavyForm*>(object.getForm());
            const auto& form = wavy ? wavy->getBody() : *object.getForm();
            const auto bounds = transform(form.getBounding(), transformMatrix(object.getTransform()));
            const auto size = bounds.maximum - bounds.minimum;
            const auto wind = conditions.direction * Pi<Float>() / static_cast<Float>(180);
            // (rounded, so that a pool that is moved keeps its waves)
            const auto along = (x(size) * vectorization::abs(vectorization::sin(wind))
                + z(size) * vectorization::abs(vectorization::cos(wind))) / unitsPerMeter;
            constexpr auto Rounding = static_cast<Float>(1000);
            conditions.fetch = max(std::round(along * Rounding) / Rounding, One<Float>() / Rounding);
        }
        return conditions;
    }

    void SceneCompiler::raiseWaves(
        const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<SceneObject*>& movedOut
    )
    {
        waters.resize(objects.size());
        for (auto index = Zero<ASizeT>(); index < objects.size(); ++index)
        {
            auto* const object = objects[index];
            if (!object)
            {
                continue;
            }
            const auto& objectModel = model.objects[index];
            const auto* const standing = dynamic_cast<const WavyForm*>(object->getForm());
            if (!objectModel.material.wavy())
            {
                if (standing)
                {
                    object->setForm(compileForm(objectModel.form, meshLookup()));
                    addMoved(movedOut, object);
                    addChanged(changedOut, index);
                }
                continue;
            }
            const auto& waves = objectModel.material.channelOverride(MaterialChannel::Bump)->waves;
            if (!waters[index] || waters[index]->conditions != wavesOn(index, waves))
            {
                setMaterial(index, objectModel);
            }
            auto& water = *waters[index];
            const auto modelMatrix = transformMatrix(object->getTransform());
            const auto same = [&modelMatrix](const MFloat4x4& other)
            {
                return allTrue(modelMatrix.row0 == other.row0) && allTrue(modelMatrix.row1 == other.row1)
                    && allTrue(modelMatrix.row2 == other.row2) && allTrue(modelMatrix.row3 == other.row3);
            };
            if (water.raised && standing && same(water.modelMatrix))
            {
                continue;
            }
            const auto top = WavyForm::topOf(standing ? standing->getBody() : *object->getForm(), modelMatrix);
            water.modelMatrix = modelMatrix;
            water.raised = top.has_value();
            if (!top && !standing)
            {
                continue;
            }
            auto form = compileForm(objectModel.form, meshLookup());
            object->setForm(
                top ? std::make_unique<WavyForm>(std::move(form), *top, wavesOf(water.conditions), modelMatrix)
                    : std::move(form)
            );
            addMoved(movedOut, object);
            addChanged(changedOut, index);
        }
    }

    std::vector<MaterialModel> SceneCompiler::numberedMaterials(
        const Mesh& mesh, const std::vector<MeshMaterialModel>& replacements
    )
    {
        std::vector<MaterialModel> materials;
        for (auto& [name, material] : meshMaterials(mesh, replacements))
        {
            materials.push_back(std::move(material));
        }
        return materials;
    }

    void SceneCompiler::holdSpectra(std::vector<UInt_32>& holder, std::vector<UInt_32> held)
    {
        // the new ones first: a table that the former materials held too stays
        const auto entry = [this](const UInt_32 index)
        {
            return std::ranges::find(spectra, index, &CompiledSpectrum::index);
        };
        for (const auto index : held)
        {
            ++entry(index)->holders;
        }
        for (const auto index : holder)
        {
            if (const auto found = entry(index); --found->holders == Zero<ASizeT>())
            {
                freeSpectra.push_back(index);
                spectra.erase(found);
            }
        }
        holder = std::move(held);
    }

    void SceneCompiler::compileBeyondVisible(const MaterialModel& material, ObjectShader::Material& compiled)
    {
        // (the metal's tables compile with the observer's image too: its sensor may change without a compilation)
        if (const auto metal = material.measuredMetal())
        {
            compiled.specularSpectrum.beyond = colorSpectrumIndex(*metalReflectanceBeyond(*metal), false);
            compiled.specularSpectrum.nearInfrared = true;
            compiled.specularSpectrum.ultraviolet = true;
            compiled.edgeBeyond = colorSpectrumIndex(*metalEdgeReflectanceBeyond(*metal), false);
        }
        const auto channel = material.beyondVisibleChannel();
        const auto nearInfrared = material.beyondVisible.tellsNearInfrared();
        const auto ultraviolet = material.beyondVisible.tellsUltraviolet();
        if (!channel || !(nearInfrared || ultraviolet))
        {
            return;
        }
        auto& spectrum = *channel == MaterialChannel::Specular        ? compiled.specularSpectrum
                         : *channel == MaterialChannel::Transmittance ? compiled.transmittanceSpectrum
                                                                      : compiled.diffusionSpectrum;
        spectrum.beyond = colorSpectrumIndex(material.beyondVisible.table(), false);
        spectrum.nearInfrared = nearInfrared;
        spectrum.ultraviolet = ultraviolet;
    }

    namespace
    {
        // A solid noise as the raytracer has it (values that a model from code may have kept in their range)
        [[nodiscard]] std::unique_ptr<const ObjectShader::MaterialShader>
        compileSolidNoise(const SolidNoiseModel& noise)
        {
            constexpr auto LeastSize = static_cast<Float>(1e-6);
            const auto sizes = max(noise.size, Float3(LeastSize));
            const auto octaves = OctaveNoise(
                static_cast<UInt_32>(noise.seed),
                static_cast<ASizeT>(std::clamp(noise.octaves, 1, SolidNoiseModel::MaxOctaves)),
                std::clamp(noise.detail, Zero<Float>(), One<Float>()), noise.shape
            );
            if (noise.tubeRadius)
            {
                return std::make_unique<const TubeNoiseShader>(sizes, max(*noise.tubeRadius, LeastSize), octaves);
            }
            return std::make_unique<const SolidNoiseShader>(sizes, octaves);
        }

        // Where a layer lies, as the raytracer has it
        [[nodiscard]] LayerPlace compileLayerPlace(const LayerPlaceModel& model) noexcept
        {
            constexpr auto Unlimited = std::numeric_limits<Float>::infinity();
            const auto radians = [](const Float degrees)
            {
                return degrees * Pi<Float>() / static_cast<Float>(180);
            };
            auto place = LayerPlace();
            place.setHeights(model.lowest.value_or(-Unlimited), model.highest.value_or(Unlimited), model.heightBlend);
            place.setSlopes(
                radians(model.flattest),
                model.steepest < static_cast<Float>(180) ? radians(model.steepest) : Pi<Float>(),
                radians(model.slopeBlend)
            );
            place.setPatches(model.cover, model.patchSize, model.patchSoftness, static_cast<UInt_32>(model.seed));
            return place;
        }
    }

    ObjectShader::Material SceneCompiler::compileMaterial(
        const MaterialModel& material, std::vector<std::unique_ptr<const MaterialShader>>& inner
    )
    {
        ObjectShader::Material compiled;
        compiled.diffusion = compileChannel(
            material.effectiveChannel(MaterialChannel::Diffusion), inner, SpectrumUse::Reflectance,
            &compiled.diffusionSpectrum
        );
        // a thin surface's two colours together are all it sends on: no more than arrives
        if (material.twoSided())
        {
            constexpr auto Tolerance = static_cast<Float>(1e-3);
            const auto pair = std::pair(material.color, *material.transmitted);
            if (const auto most = twoSidedColors(pair.first, pair.second).most;
                most > One<Float>() + Tolerance && std::ranges::find(brightTwoSided, pair) == brightTwoSided.end())
            {
                brightTwoSided.push_back(pair);
                Log.warn([most]
                {
                    return std::format(
                        "A translucent material's colour and transmitted colour add up to {:.3f} (at most 1: it can't "
                        "send on more light than arrives); kept at 1",
                        most
                    );
                });
            }
        }
        compiled.reflectance = compileChannel(
            material.effectiveChannel(MaterialChannel::Reflectance), inner, SpectrumUse::Reflectance,
            &compiled.reflectanceSpectrum
        );
        compiled.specular = compileChannel(
            material.effectiveChannel(MaterialChannel::Specular), inner, SpectrumUse::Reflectance,
            &compiled.specularSpectrum
        );
        // a measured metal's F0 is the specular channel's spectrum, its reflectance at F82-tint's edge another one
        if (const auto metal = material.measuredMetal())
        {
            compiled.edgeSpectrum = colorSpectrumIndex(*metalEdgeReflectance(*metal), false);
        }
        compiled.roughness = compileChannel(material.effectiveChannel(MaterialChannel::Roughness), inner);
        // a dielectric's own absorption comes with its distance in w: the raytracer upsamples the colour the light
        // has after it, or takes a measured colour's spectrum; an override's lengths come without (w 0)
        if (material.type == MaterialType::Dielectric && !material.channelOverride(MaterialChannel::Transmittance))
        {
            compiled.transmittance = std::make_unique<Resources::ConstMaterialShader>(
                convert<Float4>(material.absorptionLengths(), material.absorptionDistance)
            );
            if (material.absorptionColor.space == ColorSpace::Spectrum && material.absorptionColor.spectrum)
            {
                compiled.transmittanceSpectrum = {colorSpectrumIndex(*material.absorptionColor.spectrum, false), true};
            }
        }
        else
        {
            compiled.transmittance = compileChannel(material.effectiveChannel(MaterialChannel::Transmittance), inner);
        }
        compiled.refractionEta = std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, material.effectiveIor())
        );
        compiled.dispersion = material.dispersion();
        compiled.emittance = compileChannel(
            material.effectiveChannel(MaterialChannel::Emittance), inner, SpectrumUse::Light,
            &compiled.emittanceSpectrum
        );
        // an emissive material's brightness scales what it emits, a spectrum alone too
        if (const auto brightness = std::max(material.brightness, Zero<Float>());
            material.type == MaterialType::Emissive && brightness != One<Float>())
        {
            compiled.emittance = scaledBy(brightness, std::move(compiled.emittance), inner);
            compiled.emittanceSpectrum.scale = brightness;
        }
        // the other types don't scatter below the surface: no channel to sample
        if (material.scatters() && !material.channelOverride(MaterialChannel::Subsurface)
            && material.scatteringTint.space == ColorSpace::Spectrum && material.scatteringTint.spectrum)
        {
            // a measured tint: its spectrum, scaled by the distance in w (the RGB lengths for what takes RGB)
            compiled.subsurface = std::make_unique<Resources::ConstMaterialShader>(
                convert<Float4>(material.scatteringLengths(), material.scatteringDistance)
            );
            compiled.subsurfaceSpectrum = {colorSpectrumIndex(*material.scatteringTint.spectrum, false), true};
        }
        else if (material.scatters() || material.channelOverride(MaterialChannel::Subsurface))
        {
            compiled.subsurface = compileChannel(material.effectiveChannel(MaterialChannel::Subsurface), inner);
        }
        compiled.subsurfaceMethod = material.subsurfaceMethod == ScatteringMethod::RandomWalk
                                        ? SubsurfaceMethod::RandomWalk
                                        : SubsurfaceMethod::Profile;
        compiled.subsurfaceAnisotropy =
            std::clamp(material.anisotropy, -MaterialModel::MaxAnisotropy, MaterialModel::MaxAnisotropy);
        // nor do they let diffuse light through to their other side
        // a leaf's measured sides: the raytracer takes the far side's share from what passes and the diffusion's
        // spectrum, all that is sent on (the share as a table of its own would be averaged apart from the sum); the
        // share's colour for what takes RGB
        const auto measuredSides = material.twoSided() && !material.channelOverride(MaterialChannel::Diffusion)
            && !material.channelOverride(MaterialChannel::Translucency) && compiled.diffusionSpectrum.alone;
        if (measuredSides)
        {
            const auto sides = twoSidedColors(material.color, *material.transmitted);
            compiled.translucency = std::make_unique<Resources::ConstMaterialShader>(constantValue(sides.translucency));
            compiled.translucencySpectrum = {colorSpectrumIndex(*sides.transmitted, false), true};
            compiled.translucencyWhole = compiled.diffusionSpectrum.index;
        }
        else if (material.type == MaterialType::Translucent || material.channelOverride(MaterialChannel::Translucency))
        {
            compiled.translucency = compileChannel(
                material.effectiveChannel(MaterialChannel::Translucency), inner, SpectrumUse::Reflectance,
                &compiled.translucencySpectrum
            );
        }
        compileBeyondVisible(material, compiled);
        compiled.heat = material.heatProperties();
        if (material.type == MaterialType::Emissive)
        {
            compiled.heat.wattsPerLumen = lampHeat(material.color, material.heat.efficacy).bodyWattsPerLumen;
        }
        if (material.heat.temperature)
        {
            compiled.temperature = compileTemperature(*material.heat.temperature, inner);
        }
        // a dielectric's thin film: its channel's share of the thickness
        if (material.filmed())
        {
            compiled.filmThickness = scaledBy(
                material.filmThickness, compileChannel(material.effectiveChannel(MaterialChannel::Film), inner), inner
            );
            compiled.filmIndex = material.filmIor;
        }
        // the bumps' normals from the height that the bump channel gives, whatever shader it is
        if (material.bumpy())
        {
            compiled.normal = std::make_unique<BumpShader>(
                compileChannel(material.effectiveChannel(MaterialChannel::Bump), inner),
                material.wavy() ? One<Float>() : material.bumpHeight
            );
        }
        // the foam of the waves that break lies on the water: white, and without its mirroring
        if (material.wavy() && material.type != MaterialType::Emissive)
        {
            const auto foam =
                foamOf(waveConditions(material.channelOverride(MaterialChannel::Bump)->waves, unitsPerMeter));
            if (foam->any())
            {
                compiled.diffusion = std::make_unique<FoamShader>(
                    std::move(compiled.diffusion), foam, oneW(Float4(FoamShader::Reflectance))
                );
                compiled.specular =
                    std::make_unique<FoamShader>(std::move(compiled.specular), foam, OneW<Float4>());
            }
        }
        // most plastics are plastic alone: no channel to sample
        if (material.partlyMetal())
        {
            compiled.metalness = compileChannel(material.effectiveChannel(MaterialChannel::Metalness), inner);
        }
        return compiled;
    }

    void SceneCompiler::updateScatteringGroups(const SceneModel& model) const
    {
        // the scattering materials of the finite objects: the object by the model's index and which of its materials
        // (0 its own, from 1 those its form's operands name), the material and the object's bounds in the world
        struct Medium
        {
            ASizeT object;
            ASizeT material;
        };
        std::vector<Medium> scattering;
        std::vector<MaterialModel> materials;
        std::vector<AxisAlignedBoundingBox> bounds;
        for (auto index = Zero<ASizeT>(); index < objects.size(); ++index)
        {
            auto* object = objects[index];
            if (!object)
            {
                continue;
            }
            // the former groups go: their other members get theirs anew below, or were deleted with them
            const auto& compiledOperands = object->getOperandMaterials();
            for (auto material = Zero<ASizeT>(); material <= compiledOperands.size(); ++material)
            {
                object->setScatteringGroup(nullptr, material);
            }
            if (object->getForm()->isInfinite())
            {
                continue;
            }
            if (object->getSubsurfaceShader())
            {
                scattering.push_back({index, Zero<ASizeT>()});
                materials.push_back(ownMaterial(index, model.objects[index]));
                bounds.push_back(worldBounds(*object));
            }
            const auto scatters = [](const auto& operand) { return operand.subsurface != nullptr; };
            if (std::ranges::none_of(compiledOperands, scatters))
            {
                continue;
            }
            auto operands = numberedMaterials(index, model.objects[index]);
            for (auto operand = Zero<ASizeT>(); operand < compiledOperands.size() && operand < operands.size();
                 ++operand)
            {
                if (compiledOperands[operand].subsurface)
                {
                    scattering.push_back({index, operand + One<ASizeT>()});
                    materials.push_back(std::move(operands[operand]));
                    bounds.push_back(worldBounds(*object));
                }
            }
        }
        if (scattering.size() < 2)
        {
            return;
        }

        // the connected components of touching objects of equal materials (union-find over the scattering materials;
        // those of one object need no group: its light crosses all of it anyway)
        std::vector<ASizeT> parents(scattering.size());
        std::iota(parents.begin(), parents.end(), Zero<ASizeT>());
        const auto root = [&parents](ASizeT member)
        {
            while (parents[member] != member)
            {
                parents[member] = parents[parents[member]];
                member = parents[member];
            }
            return member;
        };
        for (auto first = Zero<ASizeT>(); first < scattering.size(); ++first)
        {
            for (auto second = first + One<ASizeT>(); second < scattering.size(); ++second)
            {
                if (root(first) != root(second) && scattering[first].object != scattering[second].object
                    && touching(bounds[first], bounds[second]) && materials[first] == materials[second])
                {
                    parents[root(second)] = root(first);
                }
            }
        }

        std::vector<std::shared_ptr<ObjectShader::ScatteringGroup>> groups(scattering.size());
        for (auto member = Zero<ASizeT>(); member < scattering.size(); ++member)
        {
            auto& group = groups[root(member)];
            if (!group)
            {
                group = std::make_shared<ObjectShader::ScatteringGroup>();
            }
            // an object once, also where two of its operands' materials are the group's
            if (const auto* const object = static_cast<const ObjectGeometry*>(objects[scattering[member].object]);
                std::ranges::find(*group, object, &ObjectShader::ScatteringMember::object) == group->end())
            {
                group->push_back({object, Zero<UInt_32>()});
            }
        }
        for (auto member = Zero<ASizeT>(); member < scattering.size(); ++member)
        {
            if (const auto& group = groups[root(member)]; group->size() > One<ASizeT>())
            {
                objects[scattering[member].object]->setScatteringGroup(group, scattering[member].material);
            }
        }
        // which of each member's materials is its group's, once the objects know their groups: the rays don't search
        for (const auto& group : groups)
        {
            if (!group || group->size() <= One<ASizeT>())
            {
                continue;
            }
            for (auto& member : *group)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast): the objects above
                member.material = static_cast<const ObjectShader*>(member.object)->getGroupMaterial(*group);
            }
        }
    }

    void SceneCompiler::setTextureTransform(SceneObject& object, const TextureTransformModel& transform) noexcept
    {
        object.resetTextureMatrix();
        if (transform != TextureTransformModel{})
        {
            object.scaleTexture(transform.scale);
            object.rotateTexture(transform.rotation);
            object.translateTexture(transform.translation);
        }
    }

    std::unique_ptr<SceneObject> SceneCompiler::createEmitter(
        const LightModel& light, const LightInfo& info, const std::optional<GlowingForm>& glowing
    ) const
    {
        auto emitter = std::make_unique<SceneObject>(lightId(light, lights.size()));
        if (light.type == LightType::Sphere)
        {
            emitter->setForm(std::make_unique<Sphere>());
        }
        else if (light.type == LightType::Spot)
        {
            emitter->setForm(spotEmitterForm(light));
        }
        else if (light.type == LightType::Disc)
        {
            emitter->setForm(std::make_unique<Disc>());
        }
        else if (light.type == LightType::Tube)
        {
            emitter->setForm(std::make_unique<CappedCone>(One<Float>(), One<Float>()));
        }
        else if (light.type == LightType::Box)
        {
            emitter->setForm(std::make_unique<Box>());
        }
        else if (light.type == LightType::Photometric)
        {
            // its opening: one with a height the light's form, an ellipse a scaled disc, a rectangle a thin box
            if (info.form)
            {
                emitter->setForm(info.form->form.get());
            }
            else if (info.shape->kind == ShapeLightKind::Ellipse)
            {
                emitter->setForm(std::make_unique<Disc>());
            }
            else
            {
                emitter->setForm(std::make_unique<Box>());
            }
        }
        emitter->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
        emitter->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
        ));
        setEmitterMaterial(*emitter, light, info, glowing);
        emitter->setLightEmitter(&info);
        if (light.type == LightType::Form)
        {
            setEmitterForm(*emitter, light, info, glowing);
        }
        if (light.type == LightType::Photometric && info.form)
        {
            placeOpeningSolid(*emitter, light, info.photometric->profile.get());
        }
        else if (light.type == LightType::Photometric)
        {
            placeOpeningEmitter(*emitter, light, *info.shape);
        }
        else
        {
            placeEmitter(*emitter, light);
        }
        return emitter;
    }

    void SceneCompiler::setEmitterForm(
        SceneObject& emitter, const LightModel& light, const LightInfo& info, const std::optional<GlowingForm>& glowing
    ) const
    {
        emitter.setForm(info.form ? info.form->form.get() : glowing ? glowing->form.get() : lightMesh(light));
        emitter.setLightEmitter(info.form ? &info : nullptr);
    }

    void SceneCompiler::setEmitterMaterial(
        SceneObject& emitter, const LightModel& light, const LightInfo& info, const std::optional<GlowingForm>& glowing
    ) const
    {
        ObjectTemperature temperature;
        if (light.temperature)
        {
            temperature.kelvin = kelvinOf(*light.temperature);
        }
        else
        {
            temperature.power = emitterPower(light, info, glowing);
        }
        emitter.setTemperature(std::move(temperature));
        // a form light's geometry is built already: its area, not another one's (5 to 100 ms for a CSG form)
        const auto opening = light.type == LightType::Photometric && info.isShape();
        // an opening with a height glows all around, by the direction (Raytracer::trace)
        const auto solid = light.type == LightType::Photometric && info.form && info.photometric->solid;
        const auto radiance = solid      ? openingSolidRadiance(light, info.photometric->solid->referenceArea)
                              : info.form ? areaEmitterRadiance(light, info.form->emittingArea)
                              : glowing ? areaEmitterRadiance(light, glowing->area)
                              : opening ? openingEmitterRadiance(light, *info.shape)
                                        : emitterRadiance(light, lightMesh(light), meshLookup());
        if (opening && info.shape->twoSided)
        {
            // a photometric light's opening whose profile sends light behind it glows from both sides
            // (Raytracer::trace: by the direction, PhotometricLightGeometry::radianceFactors): a disc as it is, a
            // thin box from its two large faces
            if (info.shape->kind == ShapeLightKind::Ellipse)
            {
                emitter.setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(radiance));
                emitter.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
                return;
            }
            const auto faces = LightModel::faceBit(1, true) | LightModel::faceBit(1, false);
            emitter.setEmittanceShader(
                std::make_unique<Resources::BoxFacesMaterialShader>(faces, radiance, Zero<Float4>())
            );
            emitter.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
            return;
        }
        if (light.type == LightType::Box)
        {
            // the box glows from the light's emitting faces only; the others are the housing
            const auto faces = light.emittingFaces & LightModel::AllFaces;
            emitter.setEmittanceShader(
                std::make_unique<Resources::BoxFacesMaterialShader>(faces, radiance, Zero<Float4>())
            );
            emitter.setDiffusionShader(
                std::make_unique<Resources::BoxFacesMaterialShader>(faces, Zero<Float4>(), HousingDiffusion)
            );
            return;
        }
        if (light.type == LightType::Spot)
        {
            // the opening glows (Raytracer::trace: by the direction, SpotLightGeometry::openingView); the housing and
            // the opening's back are black
            // a tilted shutter's cap faces along its normal
            if (const auto capNormal = spotCapNormal(light))
            {
                emitter.setEmittanceShader(
                    std::make_unique<Resources::TopCapMaterialShader>(radiance, Zero<Float4>(), *capNormal)
                );
                emitter.setDiffusionShader(
                    std::make_unique<Resources::TopCapMaterialShader>(Zero<Float4>(), SpotHousingDiffusion, *capNormal)
                );
                return;
            }
            emitter.setEmittanceShader(std::make_unique<Resources::TopCapMaterialShader>(radiance, Zero<Float4>()));
            emitter.setDiffusionShader(
                std::make_unique<Resources::TopCapMaterialShader>(Zero<Float4>(), SpotHousingDiffusion)
            );
            return;
        }
        if ((light.type == LightType::Disc && !light.twoSided)
            || (light.type == LightType::Form && light.form.kind == FormKind::Disc) || opening)
        {
            // a disc glowing from its front (+y): its back is black paint (a photometric light's opening alike, the
            // disc and the thin box)
            emitter.setEmittanceShader(std::make_unique<Resources::TopCapMaterialShader>(radiance, Zero<Float4>()));
            emitter.setDiffusionShader(
                std::make_unique<Resources::TopCapMaterialShader>(Zero<Float4>(), SpotHousingDiffusion)
            );
            return;
        }
        emitter.setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(radiance));
        emitter.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
    }

    Float SceneCompiler::emitterPower(
        const LightModel& light, const LightInfo& info, const std::optional<GlowingForm>& glowing
    ) const
    {
        constexpr auto Four = static_cast<Float>(4);
        auto area = Zero<Float>();
        switch (light.type)
        {
        case LightType::Sphere: area = Four * Pi<Float>() * light.radius * light.radius;
            break;
        case LightType::Box: area = scenemodel::emittingArea(light.size, LightModel::AllFaces);
            break;
        case LightType::Disc: area = Two<Float>() * Pi<Float>() * light.radius * light.radius;
            break;
        case LightType::Tube: area = Two<Float>() * Pi<Float>() * light.radius * (light.radius + light.length);
            break;
        case LightType::Spot: area = info.spot ? hullArea(*info.spot) : Zero<Float>();
            break;
        case LightType::Photometric:
            area = info.form    ? info.form->emittingArea
                   : info.shape ? info.shape->emittingArea() * (info.shape->twoSided ? One<Float>() : Two<Float>())
                                : Zero<Float>();
            break;
        case LightType::Form:
            if (info.form || glowing)
            {
                area = info.form ? info.form->emittingArea : glowing->area;
            }
            else if (const auto luminance = emittedLuminance(light, lightMesh(light), meshLookup());
                     luminance > Zero<Float>())
            {
                // a mesh that only glows: the area that its light is spread over
                area = Four * Pi<Float>() * light.brightness / luminance;
            }
            break;
        default: break;
        }
        return lampPower(light, area, &info);
    }

    LightInfo SceneCompiler::compiledLight(
        const LightModel& light, const LightModel* const previous, LightInfo* const previousInfo
    ) const
    {
        const auto* const mesh = lightMesh(light);
        // a photometric light's profile, which tells its opening too
        const auto profile = light.type == LightType::Photometric ? resources->getProfile(light.profile) : nullptr;
        const auto sameShape = previous && light.type == LightType::Form && sameFormLightShape(*previous, light);
        auto info = compileLight(light, mesh, meshLookup(), profile, sameShape ? &previousInfo->form : nullptr);
        if (light.type == LightType::Form && isMesh(light.form))
        {
            if (!mesh)
            {
                Log.error([mesh = light.form.mesh]
                {
                    return "Form light: mesh '" + mesh + "' not found in data/meshes";
                });
            }
            else if (!info.form)
            {
                const auto name = light.form.kind == FormKind::Mesh ? "mesh '" + light.form.mesh + "'"
                    : light.form.kind == FormKind::Tree             ? std::string{"tree"}
                                                                    : std::string{"landscape"};
                Log.warn([name, faces = mesh->getFaceCount()]
                {
                    return "Form light: " + name + " (" + std::to_string(faces)
                        + " faces) can't be a light's shape: it glows without shadow rays";
                });
            }
        }
        if (info.photometric && !info.photometric->profile)
        {
            Log.error([name = light.profile]
            {
                return "Photometric light: no profile '" + name + "', it stays dark";
            });
        }
        if (previous && sameButEmission(*previous, light))
        {
            // the images' tables and the facets' weights stay with them
            info.surface = std::move(previousInfo->surface);
            if (info.spot && previousInfo->spot)
            {
                info.spot->gobo = previousInfo->spot->gobo;
            }
            return info;
        }
        auto surface = compileLightSurface(light, [this](const std::string& name) -> const raytracer::HDRImage*
        {
            const auto* const image = resources->getTexture(name);
            if (!image)
            {
                Log.error([name]
                {
                    return "Light: image '" + name + "' not found in data/textures";
                });
            }
            return image;
        });
        if (surface)
        {
            // the light is placed and sized: its points by its images' brightness
            surface->spreadByImages(info);
            // a form light's facets by its image's brightness on them
            raytracer::weighFacetsByImage(info, *surface);
        }
        else if (sameShape)
        {
            // (those that an image before gave them go with it)
            raytracer::weighFacetsByImage(info, raytracer::LightSurface{});
        }
        info.surface = std::move(surface);
        if (info.spot && light.spot.gobo)
        {
            info.spot->gobo = resources->getGobo(light.spot.gobo->texture);
            if (!info.spot->gobo)
            {
                Log.error([texture = light.spot.gobo->texture]
                {
                    return "Spot light: gobo '" + texture + "' not found in data/gobos";
                });
            }
        }
        return info;
    }

    std::optional<GlowingForm> SceneCompiler::glowingFormOf(const LightModel& light, const LightInfo& info) const
    {
        if (light.type != LightType::Form || info.form
            || !isCSG(light.form))
        {
            return std::nullopt;
        }
        auto glowing = glowingForm(light, meshLookup());
        if (glowing)
        {
            Log.warn([]
            {
                return std::string("Form light: facets don't stand for its CSG form's surface (their area changes with "
                                   "their number): it glows without shadow rays");
            });
        }
        else
        {
            Log.warn([]
            {
                return std::string("Form light: its CSG form can't be a light (it isn't finite, a mesh of it isn't "
                                   "closed, or a layer has more than ")
                    + std::to_string(MostFacetedOperands) + " operands): it emits nothing";
            });
        }
        return glowing;
    }

    MeshLookup SceneCompiler::meshLookup() const
    {
        return [this](const FormModel& form) { return meshOf(form, borrowedMeshes); };
    }

    const Mesh* SceneCompiler::lightMesh(const LightModel& light) const
    {
        if (light.type != LightType::Form || !isMesh(light.form))
        {
            return nullptr;
        }
        const auto* const mesh = meshOf(light.form, borrowedMeshes);
        return mesh && mesh->getFaceCount() > Zero<ASizeT>() ? mesh : nullptr;
    }

    void SceneCompiler::setBackground(const BackgroundModel& background)
    {
        // without the portals of the background before: their tables of its brightness are built once, with the
        // new background's portals below, not for the old ones first
        scene->setEnvironmentPortals({});
        auto light = Zero<Float>();
        std::vector<UInt_32> held;
        const auto stars = placedStars(background);
        skyLightInfos.clear();
        skyBodies = nullptr;
        if (background.kind != BackgroundKind::Sky)
        {
            surfaceNoises.clear();
        }
        auto layers = cloudLayersOf(background);
        auto passage = One<Float>();
        if (background.kind == BackgroundKind::Environment)
        {
            if (const auto* image = resources->getTexture(background.texture))
            {
                const auto orientation = orientationOf(background.rotation);
                const auto* const current = dynamic_cast<const EnvironmentShader*>(scene->environment());
                auto shader = current && current->shows(*image, background.projection, background.horizonRadius)
                                  ? std::make_unique<EnvironmentShader>(*current, orientation, background.brightness)
                                  : std::make_unique<EnvironmentShader>(
                                        *image, background.projection, background.horizonRadius, orientation,
                                        background.brightness
                                    );
                light = shader->irradiance(OneY<Float4>()) / Pi<Float>();
                scene->setBackgroundShader(std::move(shader));
            }
            else
            {
                Log.error([texture = background.texture]
                {
                    return "Background: texture '" + texture + "' not found in data/textures";
                });
                scene->setBackgroundShader(std::make_unique<RGBBackgroundShader>(Zero<RGBS>()));
            }
        }
        else if (background.kind == BackgroundKind::Sky && !background.air)
        {
            light = setSpace(background, stars);
        }
        else if (background.kind == BackgroundKind::Sky)
        {
            auto compiled = compiledSky(background);
            const auto* const clouded = dynamic_cast<const CloudedSkyShader*>(scene->environment());
            auto shader = std::make_unique<SkyShader>(
                compiled.lights, background.turbidity, groundOf(background), background.brightness,
                clouded ? &clouded->getClearSky() : dynamic_cast<const SkyShader*>(scene->environment())
            );
            const auto brightness = std::max(background.brightness, Zero<Float>());
            shader->setNight(
                sky::Heavens(stars, std::move(compiled.bodies), brightness),
                brightness * std::max(background.airglow, Zero<Float>())
            );
            if (layers.empty())
            {
                light = shader->daylight(OneY<Float4>()) / Pi<Float>();
                skyLightInfos = shader->directionalLights();
                scene->setBackgroundShader(std::move(shader));
            }
            else
            {
                auto withClouds = std::make_unique<CloudedSkyShader>(
                    std::move(shader), std::move(layers), unitsPerMeter, clouded
                );
                light = withClouds->daylight(OneY<Float4>()) / Pi<Float>();
                skyLightInfos = withClouds->directionalLights();
                const auto& ofSun = skyLightInfos.front().shade;
                passage = ofSun ? ofSun->mean() : withClouds->getClouds().meanTransmittance();
                scene->setBackgroundShader(std::move(withClouds));
            }
        }
        else
        {
            const auto brightness = std::max(background.brightness, Zero<Float>());
            const auto rgb = constantValue(background.color) * Float4(brightness);
            std::unique_ptr<const raytracer::SceneShader::BackgroundShader> shader;
            if (const auto source = emittedSpectrum(background.color))
            {
                // light of its own spectrum, at luminance 1 as its colour, times the brightness
                const auto index = colorSpectrumIndex(*source, true);
                shader = std::make_unique<ColorSpectrumBackgroundShader>(index, brightness);
                held.push_back(index);
            }
            else if (background.color.space == ColorSpace::Spectrum && background.color.spectrum)
            {
                // the light of D65 through a measured colour, at its colour's luminance as the RGB background's, times
                // the brightness
                const auto index = colorSpectrumIndex(*background.color.spectrum, true);
                shader = std::make_unique<ColorSpectrumBackgroundShader>(index, brightness);
                held.push_back(index);
            }
            else
            {
                shader = std::make_unique<RGBBackgroundShader>(RGBS(rgb));
            }
            if (background.environmentLight)
            {
                auto environment = std::make_unique<ColorEnvironmentShader>(std::move(shader), rgb);
                light = environment->irradiance(OneY<Float4>()) / Pi<Float>();
                shader = std::move(environment);
            }
            scene->setBackgroundShader(std::move(shader));
        }
        // the suns and moons in place (a rebuild adds them after the lights)
        for (auto index = Zero<ASizeT>(); index < std::min(skyLights.size(), skyLightInfos.size()); ++index)
        {
            *skyLights[index] = skyLightInfos[index];
        }
        // the portals of an environment light: each rectangle's middle, its edges along the turned x and y axes
        std::vector<EnvironmentPortal> portals;
        if (background.isEnvironmentLight())
        {
            portals.reserve(background.portals.size());
            if (background.portals.size() > EnvironmentPortals::MaxPortals)
            {
                Log.warn([count = background.portals.size()]
                {
                    return "Background: " + std::to_string(count) + " portals, the first "
                        + std::to_string(EnvironmentPortals::MaxPortals) + " count";
                });
            }
            for (const auto& portal : background.portals)
            {
                const auto orientation = orientationOf(portal.rotation);
                const auto halfSize = Half<Float2>() * portal.size;
                portals.emplace_back(
                    convert<Float4>(portal.position, One<Float>()),
                    normalize3(zeroW(orientation * OneX<Float4>())), normalize3(zeroW(orientation * OneY<Float4>())),
                    x(halfSize), y(halfSize)
                );
            }
        }
        scene->setEnvironmentPortals(portals);
        holdSpectra(backgroundSpectra, std::move(held));
        std::lock_guard lock(infosMutex);
        environmentBrightness = light;
        starBrightness = stars ? stars->meanLuminance() : Zero<Float>();
        cloudPassage = passage;
    }

    std::vector<std::shared_ptr<const sky::CloudLayer>>
    SceneCompiler::cloudLayersOf(const BackgroundModel& background)
    {
        std::vector<std::shared_ptr<const sky::CloudLayer>> layers;
        if (background.hasAir())
        {
            for (const auto& clouds : background.clouds)
            {
                const auto parameters = compileClouds(clouds, background);
                // (its noises take 10 milliseconds: other layers of the seed have them)
                std::shared_ptr<const sky::CloudNoises> noises;
                std::shared_ptr<const sky::CloudLayer> found;
                for (const auto& known : {std::cref(cloudLayers), std::cref(layers)})
                {
                    for (const auto& layer : known.get())
                    {
                        noises = layer->getParameters().seed == parameters.seed ? layer->getNoises() : noises;
                        found = layer->shows(parameters) ? layer : found;
                    }
                }
                if (!found)
                {
                    noises = noises ? noises : std::make_shared<const sky::CloudNoises>(parameters.seed);
                    found = std::make_shared<const sky::CloudLayer>(parameters, std::move(noises));
                }
                layers.push_back(std::move(found));
            }
        }
        cloudLayers = layers;
        // (one without clouds, of a cover of 0, changes nothing)
        std::erase_if(layers, [](const std::shared_ptr<const sky::CloudLayer>& layer) { return layer->empty(); });
        return layers;
    }

    CompiledSky SceneCompiler::compiledSky(const BackgroundModel& background)
    {
        std::map<UInt_32, std::shared_ptr<const raytracer::WispNoise>> used;
        auto compiled = compileSky(background, [&](const UInt_32 seed)
        {
            auto& noise = used[seed];
            noise = noise ? noise : surfaceNoise(seed);
            return noise;
        });
        surfaceNoises = std::move(used);
        if (!compiled.bodies.empty())
        {
            skyBodies = std::make_shared<const sky::Heavens>(std::nullopt, compiled.bodies);
        }
        return compiled;
    }

    std::shared_ptr<const raytracer::WispNoise> SceneCompiler::surfaceNoise(const UInt_32 seed) const
    {
        const auto found = surfaceNoises.find(seed);
        return found != surfaceNoises.end() ? found->second : std::make_shared<const raytracer::WispNoise>(seed);
    }

    Float SceneCompiler::setSpace(const BackgroundModel& background, const std::optional<sky::PlacedStars>& stars)
    {
        auto compiled = compiledSky(background);
        const auto brightness = std::max(background.brightness, Zero<Float>());
        // the suns' and the moons' light: a moon that gives less than a thousandth of it stays dark
        constexpr auto LeastShare = static_cast<Float>(1e-3);
        std::vector<Float> luminances;
        for (const auto& skyLight : compiled.lights)
        {
            skyLightInfos.push_back(sky::lightWithoutAir(skyLight, brightness));
            luminances.push_back(sky::luminanceOf(*skyLightInfos.back().spectrum) * skyLightInfos.back().intensity);
        }
        const auto all = std::reduce(luminances.begin(), luminances.end());
        auto facingUp = Zero<Float>();
        auto mean = Zero<Float4>();
        for (auto index = Zero<ASizeT>(); index < skyLightInfos.size(); ++index)
        {
            auto& info = skyLightInfos[index];
            if (compiled.lights[index].isBody && luminances[index] < LeastShare * all)
            {
                info.intensity = Zero<Float>();
                continue;
            }
            facingUp += luminances[index] * max(y(info.direction), Zero<Float>());
            mean += sky::displayRGB(*info.spectrum)
                * Float4(info.intensity / (static_cast<Float>(4) * Pi<Float>()));
        }

        auto heavens = sky::Heavens(stars, std::move(compiled.bodies), brightness);
        std::unique_ptr<const raytracer::SceneShader::BackgroundShader> shader;
        if (heavens.empty())
        {
            shader = std::make_unique<RGBBackgroundShader>(Zero<RGBS>());
        }
        else
        {
            shader = std::make_unique<SpaceShader>(std::move(heavens));
        }
        const auto ofStars = stars ? stars->meanRGB() : Zero<Float4>();
        lightOfSpace = ofStars + mean;
        if (background.environmentLight)
        {
            auto environment = std::make_unique<ColorEnvironmentShader>(std::move(shader), ofStars);
            facingUp += environment->irradiance(OneY<Float4>());
            shader = std::move(environment);
        }
        scene->setBackgroundShader(std::move(shader));
        return facingUp / Pi<Float>();
    }

    std::optional<sky::PlacedStars> SceneCompiler::placedStars(const BackgroundModel& background)
    {
        if (background.kind != BackgroundKind::Sky || !background.stars)
        {
            starField.reset();
            return {};
        }
        // (the field takes milliseconds: turned and brightened stars keep it)
        const auto& stars = *background.stars;
        const auto seed = static_cast<UInt_32>(stars.seed);
        if (!starField || !starField->shows(seed, stars.galaxy))
        {
            starField = std::make_shared<const sky::StarField>(seed, stars.galaxy);
        }
        const auto brightness =
            std::max(stars.brightness, Zero<Float>()) * std::max(background.brightness, Zero<Float>());
        return sky::PlacedStars(starField, starOrientation(background, stars), brightness);
    }

    void SceneCompiler::setAmbientLight(const AmbientLightModel& ambientIn, const BackgroundModel& background)
    {
        const auto ambient = resolvedAmbient(ambientIn, background, scene->environment(), lightOfSpace);
        const auto radiance = RGBS(ambientRadiance(ambient));
        std::vector<UInt_32> held;
        if (const auto source = emittedSpectrum(ambient.color))
        {
            // light of its own spectrum, at luminance 1: scaled to the brightness as the RGB radiance
            const auto index = colorSpectrumIndex(*source, true);
            scene->setAmbientLight(radiance, index, std::max(ambient.brightness, Zero<Float>()));
            held.push_back(index);
        }
        else if (ambient.color.space == ColorSpace::Spectrum && ambient.color.spectrum)
        {
            // the light of D65 through a measured colour, at its colour's luminance: scaled to the brightness as the
            // RGB radiance (a colour of luminance 1 times it)
            const auto luminance = y(spectrumXYZ(*ambient.color.spectrum));
            const auto index = colorSpectrumIndex(*ambient.color.spectrum, true);
            scene->setAmbientLight(
                radiance, index,
                luminance > Zero<Float>() ? std::max(ambient.brightness, Zero<Float>()) / luminance : Zero<Float>()
            );
            held.push_back(index);
        }
        else
        {
            scene->setAmbientLight(radiance);
        }
        holdSpectra(ambientSpectra, std::move(held));
        std::lock_guard lock(infosMutex);
        ambientBrightness = std::max(ambient.brightness, Zero<Float>());
    }

    std::shared_ptr<const Form> SceneCompiler::sharedForm(const FormModel& model) const
    {
        const auto held = std::make_shared<HeldForm>();
        const Form* found = nullptr;
        if (isMesh(model))
        {
            const auto* const mesh = meshOf(model, held->meshes);
            found = mesh && mesh->getFaceCount() > Zero<ASizeT>() ? mesh : nullptr;
        }
        else
        {
            held->form = compileForm(model, [&](const FormModel& operand) { return meshOf(operand, held->meshes); });
            found = held->form.get();
        }
        return {held, found};
    }

    std::shared_ptr<const Form> SceneCompiler::fogForm(const FogModel& fog) const
    {
        // the generated meshes it borrows go with it: a fog's form changes in place, without a rebuild
        if (auto form = sharedForm(fog.form); form && form->isSolid())
        {
            return form;
        }
        Log.warn([name = fog.name]
        {
            return "Fog '" + name + "': its form is no solid (a mesh that isn't closed or is missing, a disc): no fog";
        });
        return nullptr;
    }

    void SceneCompiler::setFogForm(const FogModel& fog, FogVolume& volume)
    {
        auto found = std::ranges::find(fogForms, fog.form, &CompiledFogForm::model);
        if (found == fogForms.end())
        {
            found = fogForms.insert(found, CompiledFogForm{fog.form, fogForm(fog), nullptr});
        }
        volume.form = found->form;
        if (fog.softness > Zero<Float>() && volume.form && !volume.form->isInfinite())
        {
            if (!found->depth)
            {
                found->depth = std::make_shared<const FormDepth>(volume.form);
            }
            volume.formDepth = found->depth;
        }
    }

    void SceneCompiler::setFogs(const std::vector<FogModel>& fogs)
    {
        std::vector<FogVolume> volumes;
        std::vector<UInt_32> held;
        volumes.reserve(fogs.size());
        fogBounds.clear();
        fogBounds.reserve(fogs.size());
        // the forms that no fog has any more
        std::erase_if(fogForms, [&fogs](const CompiledFogForm& compiled)
        {
            return std::ranges::none_of(fogs, [&compiled](const FogModel& fog)
            {
                return fog.shape == FogShape::Form && fog.form == compiled.model;
            });
        });
        auto visible = Zero<ASizeT>();
        for (const auto& fog : fogs)
        {
            FogVolume volume;
            volume.shape = fog.shape;
            volume.distance = fog.distance;
            volume.albedo = clamp(constantValue(fog.color), Zero<Float4>(), One<Float4>());
            if (fog.color.space == ColorSpace::Spectrum && fog.color.spectrum)
            {
                volume.albedoSpectrum = colorSpectrumIndex(*fog.color.spectrum, false);
                held.push_back(volume.albedoSpectrum);
            }
            volume.heatShare = dropletHeatShare(fog.dropletSize);
            volume.anisotropy = fog.anisotropy;
            volume.center = convert<Float4>(fog.position, One<Float>());
            volume.orientation = orientationOf(fog.rotation);
            volume.halfExtents = convert<Float4>(abs(fog.size) * Half<Float3>(), Zero<Float>());
            volume.softness = fog.softness;
            if (fog.shape == FogShape::Form)
            {
                setFogForm(fog, volume);
                volume.halfExtents = volume.form
                    ? convert<Float4>(abs(fittedScale(fog.form, *volume.form, fog.scale)), Zero<Float>())
                    : Zero<Float4>();
            }
            volume.falloffHeight = fog.falloffHeight;
            volume.baseHeight = fog.baseHeight;
            volume.wisps = fog.wisps;
            volume.wispSize = fog.wispSize;
            volume.wispSeed = static_cast<UInt_32>(fog.wispSeed);
            visible += volume.isVisible() ? One<ASizeT>() : Zero<ASizeT>();
            CompiledObjectInfo info;
            info.compiled = fog.shape != FogShape::Form || volume.form;
            if (const auto bounds = volume.bounds())
            {
                info.boundsMin = convert<Float3>(bounds->minimum);
                info.boundsMax = convert<Float3>(bounds->maximum);
            }
            else
            {
                info.infinite = info.compiled;
            }
            fogBounds.push_back(std::move(info));
            volumes.push_back(volume);
        }
        if (visible > Fog::MaxVolumes)
        {
            Log.warn([visible]
            {
                return "Scene: " + std::to_string(visible) + " fogs, the first " + std::to_string(Fog::MaxVolumes)
                    + " count";
            });
        }
        scene->setFog(volumes);
        holdSpectra(fogSpectra, std::move(held));
    }

    // Whether it is a sky without air: space, or that of a moon
    [[nodiscard]] static bool isSpace(const BackgroundModel& background) noexcept
    {
        return background.kind == BackgroundKind::Sky && !background.air;
    }

    std::optional<Float> SceneCompiler::skyTemperature(
        const HeatModel& heat, const BackgroundModel& background
    ) noexcept
    {
        constexpr auto ClearSky = static_cast<Float>(40);
        // the cosmic microwave background's (Fixsen 2009)
        constexpr auto Space = static_cast<Float>(2.7255);
        if (!heat.sky && isSpace(background))
        {
            return AbsoluteZero + Space;
        }
        return !heat.sky && background.hasAir()
                   ? std::optional(
                         max(heat.air - ClearSky, AbsoluteZero + One<Float>())
                     )
                   : heat.sky;
    }

    Float SceneCompiler::airPressure(const HeatModel& heat, const BackgroundModel& background) noexcept
    {
        return max(
            heat.pressure.value_or(isSpace(background) ? Zero<Float>() : HeatModel::EarthsPressure), Zero<Float>()
        );
    }

    Float SceneCompiler::airTemperature(const HeatModel& heat, const BackgroundModel& background)
    {
        if (!isSpace(background) || airPressure(heat, background) > Zero<Float>())
        {
            return heat.air;
        }
        // what a ball takes up of each sun over a quarter of its surface: T^4 = Ts^4 sin^2(r) / 4
        constexpr auto Coldest = static_cast<Float>(50);
        const auto places = celestialPlaces(background);
        auto fourth = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < places.suns.size(); ++index)
        {
            const auto& sun = index == Zero<ASizeT>() ? background.sun : background.suns[index - One<ASizeT>()];
            const auto squared = sun.temperature * sun.temperature;
            const auto sine = std::sin(places.suns[index].angularRadius * Pi<Float>() / static_cast<Float>(180));
            fourth += max(sun.brightness, Zero<Float>()) * squared * squared * sine * sine
                * static_cast<Float>(0.25);
        }
        return AbsoluteZero + max(std::sqrt(std::sqrt(fourth)), Coldest);
    }

    Float SceneCompiler::whiteIlluminance(const HeatModel& heat, const BackgroundModel& background) noexcept
    {
        if (heat.whiteIlluminance)
        {
            return max(*heat.whiteIlluminance, Zero<Float>());
        }
        constexpr auto Indoors = static_cast<Float>(500);
        const auto shines = [](const SunModel& sun) { return sun.brightness > Zero<Float>(); };
        const auto lit = background.hasAir()
            || (isSpace(background) && (shines(background.sun) || std::ranges::any_of(background.suns, shines)));
        return lit && background.brightness > Zero<Float>()
                   ? static_cast<Float>(SkyShader::WhiteIlluminance) / background.brightness
                   : Indoors;
    }

    void SceneCompiler::setHeat(const HeatModel& heat, const BackgroundModel& background)
    {
        HeatSurroundings surroundings;
        surroundings.air = kelvinOf(airTemperature(heat, background));
        if (const auto sky = skyTemperature(heat, background))
        {
            surroundings.sky = kelvinOf(*sky);
        }
        surroundings.withoutAir = isSpace(background);
        surroundings.heavens = skyBodies;
        // Thinner air takes less: a turbulent flow by the 0.8th power of its density (the Reynolds number's), warm
        // air's own by its square's cube root (the Rayleigh number's)
        const auto pressure = airPressure(heat, background);
        const auto density = pressure / HeatModel::EarthsPressure;
        const auto normal = density == One<Float>();
        surroundings.convection = HeatSurroundings::ConvectionPerWind * max(heat.wind, Zero<Float>())
            * (normal ? density : std::pow(density, static_cast<Float>(0.8)));
        surroundings.buoyancy = normal ? density : std::cbrt(density * density);
        surroundings.illuminance = whiteIlluminance(heat, background);
        surroundings.unitsPerMeter = max(heat.unitsPerMeter, std::numeric_limits<Float>::min());
        if (pressure > Zero<Float>())
        {
            surroundings.waterVapour = waterVapour(surroundings.air, heat.humidity / static_cast<Float>(100));
        }
        if (background.kind == BackgroundKind::Sky)
        {
            // (without air the day is the suns' alone)
            surroundings.dailySwing =
                background.air ? Half<Float>() * max(heat.dailyRange, Zero<Float>()) : Zero<Float>();
            surroundings.hour = background.time;
            // the suns every half an hour back
            constexpr ASizeT Times = 48;
            constexpr auto Hours = static_cast<Float>(24);
            std::vector<std::vector<sky::SkyLight>> times;
            times.reserve(Times);
            auto then = background;
            for (auto index = Zero<ASizeT>(); index < Times; ++index)
            {
                const auto time = background.time - Half<Float>() * static_cast<Float>(index);
                const auto yesterday = index > Zero<ASizeT>() && time < Zero<Float>();
                then.day = yesterday ? background.day - One<Float>() : background.day;
                then.time = yesterday ? time + Hours : time;
                times.push_back(compileSuns(then, [this](const UInt_32 seed) { return surfaceNoise(seed); }));
            }
            raytracer::CloudCourse clouds;
            if (const auto* const clouded = dynamic_cast<const CloudedSkyShader*>(scene->environment()))
            {
                clouds.clouds = clouded->shareClouds();
                clouds.shades = clouded->getShades();
                clouds.shades.resize(std::min(clouds.shades.size(), times.front().size()));
                surroundings.clouds = std::make_shared<const raytracer::CloudWarmth>(clouds.clouds);
                // the wind of those that shade the most
                const auto taken = [](const CloudsModel& layer)
                {
                    const auto parts = max(layer.thickness, Zero<Float>()) / max(layer.distance, Epsilon<Float>());
                    return layer.cover * (One<Float>() - std::exp(-parts));
                };
                const auto& densest = *std::ranges::max_element(background.clouds, {}, taken);
                const auto parameters = compileClouds(densest, background);
                clouds.wind = Float4(x(parameters.wind), Zero<Float>(), y(parameters.wind), Zero<Float>())
                    * Float4(densest.windSpeed * surroundings.unitsPerMeter);
                // the time in which 8 of them pass a place, carried by the wind or by the sun's way over the sky
                constexpr auto SunsTurn = static_cast<Float>(7.27e-5);
                constexpr auto Clouds = static_cast<Float>(8);
                clouds.lasting = Clouds * parameters.size
                    / max(vectorization::abs(densest.windSpeed) + parameters.height * SunsTurn, Epsilon<Float>());
            }
            if (!times.front().empty())
            {
                surroundings.skyCourse = std::make_shared<const raytracer::SkyCourse>(
                    std::move(times), background.air ? std::optional(background.turbidity) : std::nullopt,
                    groundOf(background), background.brightness, std::move(clouds)
                );
            }
        }
        scene->setHeatSurroundings(surroundings);
    }

    namespace
    {
        // The area of the ellipsoid in the bounds (Thomsen's formula, within 1.1 %): a sphere's own, a flat form's two
        // sides, of a box two thirds
        [[nodiscard]] Float ellipsoidArea(const AxisAlignedBoundingBox& bounds) noexcept
        {
            constexpr auto Exponent = 1.6075;
            const auto halves = Half<Float4>() * (bounds.maximum - bounds.minimum);
            const auto a = std::pow(static_cast<double>(x(halves)), Exponent);
            const auto b = std::pow(static_cast<double>(y(halves)), Exponent);
            const auto c = std::pow(static_cast<double>(z(halves)), Exponent);
            return static_cast<Float>(4.0 * Pi<double>() * std::pow((a * b + a * c + b * c) / 3.0, 1.0 / Exponent));
        }
    }

    void SceneCompiler::setPlumes(const SceneModel& model)
    {
        auto surroundings = scene->getHeatSurroundings();
        std::vector<raytracer::HeatPlume> plumes;
        // wind carries the warm air away, and without air (no buoyancy) none rises
        if (!(model.heat.wind > Zero<Float>()) && surroundings.buoyancy > Zero<Float>())
        {
            const auto air = surroundings.air;
            const auto perSquareMeter = One<Float>() / (surroundings.unitsPerMeter * surroundings.unitsPerMeter);
            // what a surface of the temperature gives to the air around its bounds
            const auto add = [&](const SceneObject& object, const SurfaceBalance& balance, const Float kelvin)
            {
                const auto bounds = worldBounds(object);
                if (!(kelvin > air) || !object.isFinite())
                {
                    return;
                }
                const auto extent = zeroW(bounds.maximum - bounds.minimum);
                const auto middle = Half<Float4>() * (bounds.maximum + bounds.minimum);
                constexpr auto Lift = static_cast<Float>(0.01);
                raytracer::HeatPlume plume;
                plume.top = blend<false, true, false, false>(middle, bounds.maximum);
                plume.source = plume.top + OneY<Float4>() * Float4(Lift * max(extent));
                plume.excess = kelvin - air;
                plume.power = balance.convected(kelvin) * plume.excess * ellipsoidArea(bounds) * perSquareMeter;
                plume.diameter = std::sqrt(x(extent) * z(extent)) / surroundings.unitsPerMeter;
                plumes.push_back(plume);
            };
            // (their sides')
            auto still = SurfaceBalance{air, air};
            still.setBuoyancy(Zero<Float>(), surroundings.buoyancy);
            for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
            {
                const auto& temperature = model.objects[index].temperature;
                if (!objects[index] || !temperature.celsius)
                {
                    continue;
                }
                auto balance = still;
                balance.inside = kelvinOf(*temperature.celsius);
                if (!temperature.conductance)
                {
                    add(*objects[index], balance, balance.inside);
                    continue;
                }
                balance.conductance = *temperature.conductance;
                balance.emissivity = objects[index]->getHeatProperties().emissivity;
                add(*objects[index], balance, balance.temperature(Zero<Float>()));
            }
            for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
            {
                const auto& light = model.lights[index];
                if (emitters[index])
                {
                    const auto& temperature = emitters[index]->getTemperature();
                    auto balance = still;
                    balance.emissivity = emitters[index]->getHeatProperties().emissivity;
                    add(
                        *emitters[index], balance,
                        temperature.kelvin.value_or(
                            balance.temperature(temperature.power * surroundings.illuminance)
                        )
                    );
                }
                else if (light.type == LightType::Point)
                {
                    raytracer::HeatPlume plume;
                    plume.top = convert<Float4>(light.position);
                    plume.source = plume.top;
                    plume.power = lampPower(light, One<Float>(), lights[index]) * surroundings.illuminance * perSquareMeter;
                    plumes.push_back(plume);
                }
            }
        }
        const auto warm = std::ranges::any_of(
            plumes, [](const raytracer::HeatPlume& plume) { return plume.power > Zero<Float>(); }
        );
        surroundings.plumes = warm ? std::make_shared<const raytracer::HeatPlumes>(
                                         plumes, surroundings.air, surroundings.unitsPerMeter
                                     )
                                   : nullptr;
        scene->setHeatSurroundings(surroundings);
    }

    void SceneCompiler::updateGlows(const std::span<const ASizeT> changed)
    {
        if (!scene->getFog())
        {
            if (!objectGlows.empty())
            {
                objectGlows.clear();
                for (auto& planted : plants)
                {
                    planted.glows.clear();
                }
                scene->setGlows({});
            }
            return;
        }
        // (the plants of one form share its glowing part)
        raytracer::FormParts parts;
        const auto update = [this, &parts](const ASizeT index)
        {
            if (objects[index])
            {
                objectGlows[index] =
                    raytracer::objectGlows(*objects[index], scene->getColorSpectra(), objectGlows[index], parts);
            }
        };
        auto same = changed.empty();
        if (objectGlows.size() != objects.size())
        {
            same = false;
            objectGlows.assign(objects.size(), {});
            for (auto index = Zero<ASizeT>(); index < objects.size(); ++index)
            {
                update(index);
            }
        }
        else
        {
            std::ranges::for_each(changed, update);
        }
        for (auto& planted : plants)
        {
            // new ones, or those of a landscape that changed
            if (planted.glows.size() == planted.standing.size()
                && std::ranges::find(changed, planted.landscape) == changed.end())
            {
                continue;
            }
            same = false;
            planted.glows.resize(planted.standing.size());
            for (auto index = Zero<ASizeT>(); index < planted.standing.size(); ++index)
            {
                planted.glows[index] = raytracer::objectGlows(
                    *planted.standing[index], scene->getColorSpectra(), planted.glows[index], parts
                );
            }
        }
        if (same)
        {
            return;
        }
        SceneShader::GlowList glows;
        const auto add = [&glows](const std::vector<SceneShader::GlowList>& ofObjects)
        {
            for (const auto& object : ofObjects)
            {
                glows.insert(glows.end(), object.begin(), object.end());
            }
        };
        add(objectGlows);
        for (const auto& planted : plants)
        {
            add(planted.glows);
        }
        scene->setGlows(std::move(glows));
    }

    Float SceneCompiler::environmentLight() const
    {
        std::lock_guard lock(infosMutex);
        return environmentBrightness;
    }

    Float SceneCompiler::starLight() const
    {
        std::lock_guard lock(infosMutex);
        return starBrightness;
    }

    Float SceneCompiler::throughClouds() const
    {
        std::lock_guard lock(infosMutex);
        return cloudPassage;
    }

    Float SceneCompiler::ambientLight() const
    {
        std::lock_guard lock(infosMutex);
        return ambientBrightness;
    }

    UInt_32 SceneCompiler::colorSpectrumIndex(const SpectrumTable& table, const bool light)
    {
        return colorSpectrumIndex(Color::ofSpectrum(std::make_shared<const SpectrumTable>(table)), light);
    }

    UInt_32 SceneCompiler::colorSpectrumIndex(const Color& source, const bool light)
    {
        // a linear search: a scene has few spectra (one file's, shared by many objects, compiles once); colours
        // compare their tables by content
        for (const auto& compiled : spectra)
        {
            if (compiled.light == light && compiled.source == source)
            {
                return compiled.index;
            }
        }
        auto spectrum = compiledSpectrum(source, light);
        auto index = Zero<UInt_32>();
        if (freeSpectra.empty())
        {
            index = scene->addColorSpectrum(std::move(spectrum), light);
        }
        else
        {
            index = freeSpectra.back();
            freeSpectra.pop_back();
            scene->setColorSpectrum(index, std::move(spectrum), light);
        }
        // held once the object's materials are compiled (holdSpectra)
        spectra.push_back({source, light, index});
        return index;
    }

    std::unique_ptr<const SceneCompiler::MaterialShader> SceneCompiler::compileChannel(
        const ChannelModel& channel, std::vector<std::unique_ptr<const MaterialShader>>& inner, const SpectrumUse use,
        ObjectShader::ChannelSpectrum* const spectrum
    )
    {
        // a measured spectrum where the use takes one (else its colour under D65)
        const auto measured = [use](const ChannelModel& constant)
        {
            return use != SpectrumUse::None && constant.color.space == ColorSpace::Spectrum && constant.color.spectrum;
        };
        switch (channel.kind)
        {
        case ChannelKind::Constant:
            if (measured(channel))
            {
                // the spectrum alone (as light: D65 through it), its colour for what takes RGB
                *spectrum = {colorSpectrumIndex(*channel.color.spectrum, use == SpectrumUse::Light), true};
            }
            else if (const auto source = use == SpectrumUse::Light ? emittedSpectrum(channel.color) : std::nullopt)
            {
                // light of its own spectrum alone, at luminance 1 as its colour
                *spectrum = {colorSpectrumIndex(*source, true), true};
            }
            return std::make_unique<Resources::ConstMaterialShader>(constantValue(channel.color));

        case ChannelKind::Texture:
            {
                const auto* image = channel.linear
                                        ? resources->getLinearTexture(channel.texture)
                                        : resources->getTexture(channel.texture);
                if (!image)
                {
                    Log.error([texture = channel.texture]
                    {
                        return "Texture '" + texture + "' not found in data/textures, sampling grey instead";
                    });
                    return std::make_unique<Resources::ConstMaterialShader>(zeroW(Half<Float4>()));
                }
                if (channel.imageChannel != ImageChannel::All)
                {
                    return std::make_unique<HDRImageChannelShader>(*image, channel.imageChannel, channel.wrap);
                }
                return std::make_unique<HDRImageShader>(*image, channel.wrap);
            }

        case ChannelKind::Noise:
            {
                auto generator = noiseGenerator(channel.noise, channel.seed);
                switch (std::clamp(channel.octaves, 1, 8))
                {
                case 1: return std::make_unique<NoiseGeneratorMap<1>>(std::move(generator));
                case 2: return std::make_unique<NoiseGeneratorMap<2>>(std::move(generator));
                case 3: return std::make_unique<NoiseGeneratorMap<3>>(std::move(generator));
                case 4: return std::make_unique<NoiseGeneratorMap<4>>(std::move(generator));
                case 5: return std::make_unique<NoiseGeneratorMap<5>>(std::move(generator));
                case 6: return std::make_unique<NoiseGeneratorMap<6>>(std::move(generator));
                case 7: return std::make_unique<NoiseGeneratorMap<7>>(std::move(generator));
                default: return std::make_unique<NoiseGeneratorMap<8>>(std::move(generator));
                }
            }

        case ChannelKind::SolidNoise: return compileSolidNoise(channel.solidNoise);

        case ChannelKind::Waves:
            return std::make_unique<WaterWavesShader>(wavesOf(waveConditions(channel.waves, unitsPerMeter)));

        case ChannelKind::Normals: return std::make_unique<IntersectionNormalShader>();

        case ChannelKind::Product:
            {
                // the constant factors multiply into one, the measured spectra into one, the others multiply
                // pairwise; the inner shaders live here
                auto constant = zeroW(One<Float4>());
                auto hasConstant = false;
                std::optional<SpectrumTable> measuredFactors;
                std::unique_ptr<const MaterialShader> product;
                for (const auto& factor : channel.factors)
                {
                    if (factor.kind == ChannelKind::Constant && measured(factor))
                    {
                        measuredFactors = measuredFactors ? productOf(*measuredFactors, *factor.color.spectrum)
                                                          : *factor.color.spectrum;
                        continue;
                    }
                    if (factor.kind == ChannelKind::Constant)
                    {
                        constant = constant * constantValue(factor.color);
                        hasConstant = true;
                        continue;
                    }
                    auto shader = compileChannel(factor, inner);
                    if (!product)
                    {
                        product = std::move(shader);
                        continue;
                    }
                    inner.push_back(std::move(product));
                    inner.push_back(std::move(shader));
                    product = std::make_unique<MultiplyingMaterialShader>(
                        std::multiplies<Float4>{}, *inner[inner.size() - 2], *inner.back()
                    );
                }
                if (measuredFactors)
                {
                    const auto color = spectrumXYZ(*measuredFactors);
                    if (!product && !hasConstant)
                    {
                        // the spectra alone, as a constant of them
                        *spectrum = {colorSpectrumIndex(*measuredFactors, use == SpectrumUse::Light), true};
                        return std::make_unique<Resources::ConstMaterialShader>(
                            convert<Float4>(xyzToLinearSRGB(color))
                        );
                    }
                    // they multiply the others as a reflectance (the others upsampled as the channel's use has them),
                    // their colour the others' RGB
                    *spectrum = {
                        colorSpectrumIndex(*measuredFactors, false), false,
                        convert<Float4>(xyzToLinearSRGB(color), One<Float>())
                    };
                }
                if (!product)
                {
                    return std::make_unique<Resources::ConstMaterialShader>(constant);
                }
                if (!hasConstant)
                {
                    return product;
                }
                inner.push_back(std::move(product));
                return std::make_unique<Resources::MultiplyByConstMaterialShader>(constant, *inner.back());
            }

        case ChannelKind::Layers:
            {
                // measured colours take their RGB here: the layers mix as colours
                if (channel.layers.empty())
                {
                    break;
                }
                auto ground = compileChannel(channel.layers.front(), inner);
                std::vector<LayeredShader::Layer> layers;
                for (const auto& layer : channel.layers | std::views::drop(1))
                {
                    layers.push_back({compileChannel(layer, inner), compileLayerPlace(layer.place)});
                }
                return std::make_unique<LayeredShader>(std::move(ground), std::move(layers));
            }
        }
        return std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>());
    }

    std::shared_ptr<const NoiseGenerator> SceneCompiler::noiseGenerator(const NoiseKind kind, const int seed)
    {
        const auto key = std::pair{kind, seed};
        if (const auto found = noiseGenerators.find(key); found != noiseGenerators.end())
        {
            if (auto generator = found->second.lock())
            {
                return generator;
            }
        }
        // the entries of the generators that went with their shaders, before the map grows
        std::erase_if(noiseGenerators, [](const auto& entry) { return entry.second.expired(); });
        // allocated as before (not with the shared pointer's block)
        std::shared_ptr<const NoiseGenerator> generator;
        if (kind == NoiseKind::Perlin)
        {
            generator = std::make_unique<PerlinNoiseGenerator>(static_cast<UInt_64>(seed));
        }
        else
        {
            generator = std::make_unique<SimplexNoiseGenerator>(static_cast<unsigned>(seed));
        }
        noiseGenerators[key] = generator;
        return generator;
    }

    namespace
    {
        // What the scene knows of the object, null for one that wasn't compiled
        [[nodiscard]] CompiledObjectInfo infoOf(const SceneObject* const object)
        {
            CompiledObjectInfo info;
            if (!object)
            {
                return info;
            }
            const auto* form = object->getForm();
            info.compiled = true;
            const auto* const mesh = meshIn(*form);
            info.faces = mesh ? mesh->getFaceCount() : form->getFaceCount();
            info.infinite = form->isInfinite();
            if (!info.infinite)
            {
                const auto bounds =
                    static_cast<const GeometryNode&>(*object).includeInBounding(AxisAlignedBoundingBox{});
                info.boundsMin = convert<Float3>(bounds.minimum);
                info.boundsMax = convert<Float3>(bounds.maximum);
            }
            if (mesh)
            {
                if (const auto* graph = mesh->getGraph())
                {
                    info.treeNodes = graph->nodeCount();
                    info.treeDepth = graph->depth();
                }
                info.meshMaterials = meshMaterials(*mesh);
                // the maps the mesh took from its file's materials (not those that didn't load)
                const auto& described = mesh->getMaterials();
                info.meshMaps.resize(described.size());
                for (auto material = Zero<ASizeT>(); material < described.size(); ++material)
                {
                    if (mesh->getCutout(material + One<ASizeT>()))
                    {
                        info.meshMaps[material].cutout = meshTextureName(described[material].opacityTexture);
                    }
                    if (mesh->getNormalMap(material + One<ASizeT>()))
                    {
                        info.meshMaps[material].normalMap = meshTextureName(described[material].normalTexture);
                    }
                }
            }
            return info;
        }

        [[nodiscard]] std::vector<CompiledObjectInfo> infosOf(const std::vector<SceneObject*>& compiledObjects)
        {
            std::vector<CompiledObjectInfo> compiled;
            compiled.reserve(compiledObjects.size());
            std::ranges::transform(compiledObjects, std::back_inserter(compiled), infoOf);
            return compiled;
        }
    }

    CompiledObjectInfo SceneCompiler::compiledInfo(const ASizeT index) const
    {
        auto info = infoOf(objects[index]);
        if (const auto found = std::ranges::find(landscapes, index, &CompiledLandscape::object);
            found != landscapes.end())
        {
            const auto& landscape = found->landscape;
            info.landscape = CompiledLandscapeInfo{
                .lowest = landscape.lowest,
                .highest = landscape.highest,
                .clearingHeights = landscape.clearingHeights,
                .bytes = landscape.mesh->getMemory().total(),
                .seconds = landscape.seconds,
                .cutsMissing = !found->cut && !found->cuts.empty(),
                .plants = {},
            };
        }
        if (const auto found = std::ranges::find(plants, index, &CompiledPlants::landscape); found != plants.end())
        {
            for (const auto& kind : found->kinds)
            {
                auto& plant = info.landscape->plants.emplace_back();
                plant.count = kind.count;
                plant.dead = kind.dead;
                plant.snapped = kind.snapped;
                plant.uprooted = kind.uprooted;
                for (const auto& form : kind.forms)
                {
                    if (const auto* const mesh = dynamic_cast<const Mesh*>(form.get()))
                    {
                        ++plant.meshes;
                        plant.bytes += mesh->getMemory().total();
                        for (auto& material : meshMaterials(*mesh))
                        {
                            if (std::ranges::find(plant.meshMaterials, material.name, &MeshMaterialModel::name)
                                == plant.meshMaterials.end())
                            {
                                plant.meshMaterials.push_back(std::move(material));
                            }
                        }
                    }
                }
            }
            info.landscape->plantSeconds = found->seconds;
        }
        if (const auto found = std::ranges::find(trees, index, &CompiledTree::object); found != trees.end())
        {
            const auto& tree = found->tree;
            info.tree = CompiledTreeInfo{
                tree.branches, tree.leaves, tree.limited, tree.mesh->getMemory().total(), tree.seconds,
                found->shown.damage.fall, found->shown.damage.decay,
                found->parameters.damage.fall != found->shown.damage.fall
            };
        }
        return info;
    }

    void SceneCompiler::publishInfos()
    {
        std::vector<CompiledObjectInfo> compiled;
        compiled.reserve(objects.size());
        for (auto index = Zero<ASizeT>(); index < objects.size(); ++index)
        {
            compiled.push_back(compiledInfo(index));
        }
        {
            std::lock_guard lock(infosMutex);
            infos = std::move(compiled);
        }
        publishLightInfos();
    }

    void SceneCompiler::publishInfos(const std::span<const ASizeT> changed)
    {
        // the others are as they were: their forms' faces, trees and materials change with a rebuild alone, or as what
        // generates them changes
        std::vector<CompiledObjectInfo> compiled;
        compiled.reserve(changed.size());
        std::ranges::transform(changed, std::back_inserter(compiled), [this](const ASizeT index)
        {
            return compiledInfo(index);
        });
        {
            std::lock_guard lock(infosMutex);
            for (auto place = Zero<ASizeT>(); place < changed.size(); ++place)
            {
                infos[changed[place]] = std::move(compiled[place]);
            }
        }
        publishLightInfos();
    }

    void SceneCompiler::publishLightInfos()
    {
        auto compiledEmitters = infosOf(emitters);
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            if (const auto& spot = lights[index]->spot)
            {
                compiledEmitters[index].gobo = spot->gobo;
            }
            if (const auto& photometric = lights[index]->photometric)
            {
                compiledEmitters[index].profile = photometric->profile;
            }
            if (emitters[index])
            {
                const auto& temperature = emitters[index]->getTemperature();
                const auto& surroundings = scene->getHeatSurroundings();
                auto balance = SurfaceBalance{
                    surroundings.air, surroundings.air, surroundings.convection, Zero<Float>(),
                    emitters[index]->getHeatProperties().emissivity
                };
                // (its sides')
                balance.setBuoyancy(Zero<Float>(), surroundings.buoyancy);
                compiledEmitters[index].celsius = celsiusOf(
                    temperature.kelvin.value_or(balance.temperature(temperature.power * surroundings.illuminance))
                );
            }
        }
        std::lock_guard lock(infosMutex);
        emitterInfos = std::move(compiledEmitters);
        volumeInfos = fogBounds;
    }
}
