#include "scenemodel_tests.h"

#include <raytracing/geometry/forms/form_facets.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

namespace scenemodel::test
{
    namespace
    {
        template <typename FormType>
        FormType compiledAs(const FormModel& model)
        {
            const auto form = compileForm(model);
            const auto* found = dynamic_cast<const FormType*>(form.get());
            Assert::IsNotNull(found, L"the form's type", LINE_INFO());
            return *found;
        }

        // The material a ray from the point down along -z or -y meets on the form
        UInt_32 materialAt(const raytracer::Form& form, const Float4& point, const Float4& direction)
        {
            raytracer::FacetIntersection hit;
            const auto distance = form.findNearestIntersection(
                primitives::RayCast{
                    primitives::Ray{point, direction}, primitives::cullingOrientationToMask(-1), Size2(0, 0),
                    static_cast<Float>(100)
                },
                nullptr, hit
            );
            Assert::IsTrue(distance < static_cast<Float>(100), L"a hit", LINE_INFO());
            return hit.material;
        }

        // A material told apart by its roughness
        MaterialModel roughMaterial(const double roughness)
        {
            MaterialModel material;
            material.roughness = static_cast<Float>(roughness);
            return material;
        }
    }

    TEST_CLASS (FormCompilationTest)
    {
        public
        :
        // A placement's scale and anchor count on it
        TEST_METHOD(aTubePathIsCapsulesBetweenItsPoints)
        {
            // the default N: 2 high with its tube, 1.5 wide, 0.3 deep
            const auto model = FormModel::of(FormKind::TubePath);
            const auto form = compileForm(model);
            Assert::IsTrue(form != nullptr && form->isSolid() && !form->isInfinite(), L"a finite solid", LINE_INFO());
            const auto& bounds = form->getBounding();
            const auto tolerance = static_cast<Float>(1e-4);
            // the slanted stroke's box is its capsule's own box turned: a little wider than the tube
            const auto loose = static_cast<Float>(0.1);
            Assert::IsTrue(
                x(bounds.minimum) <= static_cast<Float>(-0.75) + tolerance
                    && x(bounds.minimum) > static_cast<Float>(-0.75) - loose,
                L"left", LINE_INFO()
            );
            Assert::IsTrue(
                x(bounds.maximum) >= static_cast<Float>(0.75) - tolerance
                    && x(bounds.maximum) < static_cast<Float>(0.75) + loose,
                L"right", LINE_INFO()
            );
            Assert::IsTrue(
                y(bounds.minimum) <= NegativeOne<Float>() + tolerance && y(bounds.minimum) > NegativeOne<Float>() - loose,
                L"bottom", LINE_INFO()
            );
            Assert::IsTrue(
                y(bounds.maximum) >= One<Float>() - tolerance && y(bounds.maximum) < One<Float>() + loose, L"top",
                LINE_INFO()
            );
            Assert::IsTrue(
                z(bounds.minimum) <= static_cast<Float>(-0.15) + tolerance
                    && z(bounds.minimum) > static_cast<Float>(-0.15) - loose,
                L"back", LINE_INFO()
            );
            Assert::IsTrue(
                z(bounds.maximum) >= static_cast<Float>(0.15) - tolerance
                    && z(bounds.maximum) < static_cast<Float>(0.15) + loose,
                L"front", LINE_INFO()
            );
            Assert::AreEqual(Two<ASizeT>(), operandBits(model), L"three segments", LINE_INFO());

            // its surface: the facets' points lie the tube's radius from the path
            const auto facets = raytracer::formFacets(*form, 24);
            Assert::IsTrue(facets.size() > 100, L"facets of its surface", LINE_INFO());
            const auto distanceFromPath = [&model](const Float4& point)
            {
                auto nearest = Infinity<Float>();
                for (auto index = One<ASizeT>(); index < model.path.size(); ++index)
                {
                    const auto from = zeroW(convert<Float4>(model.path[index - 1]));
                    const auto along = zeroW(convert<Float4>(model.path[index])) - from;
                    const auto at = std::clamp(
                        dot3(zeroW(point) - from, along) / dot3(along, along), Zero<Float>(), One<Float>()
                    );
                    nearest = std::min(nearest, length3(zeroW(point) - from - along * Float4(at)));
                }
                return nearest;
            };
            for (const auto& facet : facets)
            {
                for (const auto& corner : {facet.v0, facet.v1, facet.v2})
                {
                    Assert::AreEqual(
                        model.tubeRadius, distanceFromPath(corner), static_cast<Float>(2e-3), L"on the tube",
                        LINE_INFO()
                    );
                }
            }

            auto single = model;
            single.path.resize(1);
            Assert::IsTrue(compileForm(single) == nullptr, L"one point is no path", LINE_INFO());
            auto point = model;
            point.path = {Float3(Half<Float>()), Float3(Half<Float>())};
            const auto sphere = compileForm(point);
            Assert::IsTrue(sphere != nullptr, L"two points at one place", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.3), x(extents(sphere->getBounding())), tolerance, L"a sphere", LINE_INFO()
            );
        }

        TEST_METHOD(formsReachFromMinusOneToOneAroundTheirOrigin)
        {
            for (const auto kind : {
                     FormKind::Sphere, FormKind::Box, FormKind::Disc, FormKind::Cylinder, FormKind::Cone,
                     FormKind::Capsule, FormKind::RoundCone, FormKind::RoundBox, FormKind::RoundedCylinder,
                     FormKind::Torus, FormKind::CappedTorus, FormKind::Link, FormKind::Pyramid,
                     FormKind::Wedge, FormKind::HexagonalPrism, FormKind::Octahedron, FormKind::QuarticSphere,
                     FormKind::Goursat, FormKind::Lathe
                 })
            {
                const auto form = compileForm(FormModel::of(kind));
                const auto name = L"kind " + std::to_wstring(static_cast<int>(kind));
                Assert::IsTrue(form != nullptr, name.c_str(), LINE_INFO());
                const auto bounding = form->getBounding();
                Assert::AreEqual(
                    One<Float>(), max3(bounding.maximum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
                Assert::AreEqual(
                    One<Float>(), max3(-bounding.minimum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
                Assert::AreEqual(
                    y(bounding.maximum), -y(bounding.minimum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
            }
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Plane))->isInfinite(), L"the plane", LINE_INFO());
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Mesh)) == nullptr, L"meshes are loaded", LINE_INFO());
            Assert::IsTrue(
                compileForm(FormModel::of(FormKind::Landscape)) == nullptr, L"landscapes generated", LINE_INFO()
            );
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Tree)) == nullptr, L"trees grown", LINE_INFO());
        }

        TEST_METHOD(parametersReachTheForms)
        {
            const auto cylinder = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cylinder));
            Assert::AreEqual(
                One<Float>(), cylinder.geometry.topRadius, L"a cylinder is as wide at its top", LINE_INFO()
            );
            const auto cone = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cone));
            Assert::AreEqual(Zero<Float>(), cone.geometry.topRadius, L"a cone ends in its apex", LINE_INFO());

            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), One<Float>(), static_cast<Float>(0.6));
            model.rounding = static_cast<Float>(0.1);
            const auto box = compiledAs<raytracer::RoundBox>(model);
            Assert::AreEqual(Half<Float>(), y(box.geometry.halfExtents), L"half the size", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), box.geometry.radius, L"rounding", LINE_INFO());

            model = FormModel::of(FormKind::CappedTorus);
            model.angle = static_cast<Float>(180);
            model.tubeRadius = static_cast<Float>(0.2);
            const auto torus = compiledAs<raytracer::CappedTorus>(model);
            Assert::AreEqual(
                Half<Float>() * Pi<Float>(), torus.geometry.halfAngle, static_cast<Float>(1e-6), L"half the angle",
                LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(0.2), torus.geometry.tubeRadius, L"tube radius", LINE_INFO());

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.8);
            const auto link = compiledAs<raytracer::Link>(model);
            Assert::AreEqual(static_cast<Float>(0.4), link.geometry.halfWidth, L"half the width", LINE_INFO());

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), One<Float>());
            model.topSize = Float2(Half<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::AreEqual(
                Half<Float>(), y(pyramid.geometry.bottomHalfSize), L"half the bottom along z", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.25), x(pyramid.geometry.topHalfSize), L"half the top along x", LINE_INFO()
            );

            model = FormModel::of(FormKind::Goursat);
            model.hollowness = static_cast<Float>(0.2);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::Goursat>(model).geometry.hollowness, L"hollowness",
                LINE_INFO()
            );
            model.hollowness = One<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.9), compiledAs<raytracer::Goursat>(model).geometry.hollowness, L"at most",
                LINE_INFO()
            );
        }

        // What an editor or a file can combine
        TEST_METHOD(parametersThatDontFitTogetherAreTakenAsFarAsTheyDo)
        {
            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), static_cast<Float>(0.4), Two<Float>());
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::RoundBox>(model).geometry.radius,
                L"half the smallest side", LINE_INFO()
            );

            model = FormModel::of(FormKind::RoundedCylinder);
            model.radius = static_cast<Float>(0.3);
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.3), compiledAs<raytracer::RoundedCylinder>(model).geometry.rounding,
                L"the cylinder's radius", LINE_INFO()
            );

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.4);
            model.tubeRadius = Half<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.1), compiledAs<raytracer::Link>(model).geometry.tubeRadius,
                L"a quarter of the width", LINE_INFO()
            );

            model = FormModel::of(FormKind::Cone);
            model.bottomRadius = Zero<Float>();
            Assert::IsTrue(
                compiledAs<raytracer::CappedCone>(model).geometry.bottomRadius > Zero<Float>(), L"some cone",
                LINE_INFO()
            );

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::IsTrue(y(pyramid.geometry.bottomHalfSize) > Zero<Float>(), L"some depth", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(pyramid.geometry.bottomHalfSize), L"its width as it is", LINE_INFO());
        }

        TEST_METHOD(csgFormsCombineTheirPlacedOperands)
        {
            const auto form = compileForm(FormModel::of(FormKind::CSG));
            const auto* node = dynamic_cast<const raytracer::CSGNode*>(form.get());
            Assert::IsNotNull(node, L"a CSG node", LINE_INFO());
            Assert::IsTrue(node->getOperation() == raytracer::CSGOperation::Difference, L"a difference", LINE_INFO());
            Assert::IsFalse(node->getFirst().isPlaced(), L"the sphere where it is", LINE_INFO());
            Assert::IsTrue(node->getSecond().isPlaced(), L"the bite placed", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(1.3), x(node->getSecond().getBounding().maximum), static_cast<Float>(1e-5),
                L"the bite from 0.7 by its radius 0.6", LINE_INFO()
            );
            Assert::AreEqual(One<ASizeT>(), csgDepth(FormModel::of(FormKind::CSG)), L"one deep", LINE_INFO());
            Assert::AreEqual(Zero<ASizeT>(), csgDepth(FormModel::of(FormKind::Sphere)), L"no CSG form", LINE_INFO());
        }

        // A lathe's profile as given, its bounds wherever the profile reaches, the bottom anchor by them
        // An operand before its form's operands, the first before the second; the innermost one's material counts
        TEST_METHOD(numbersTheOperandsMaterials)
        {
            // the death star in material 1, its crater in 2, in a union with a sphere at x = 3 in material 3
            auto model = FormModel::of(FormKind::CSG);
            model.operation = raytracer::CSGOperation::Union;
            model.operands[0] = FormOperandModel{FormModel::of(FormKind::CSG), {}};
            model.operands[0].material = roughMaterial(0.1);
            model.operands[0].form.operands[1].material = roughMaterial(0.2);
            model.operands[1] = FormOperandModel{FormModel::of(FormKind::Sphere), {}};
            model.operands[1].placement.translation = Float3(static_cast<Float>(3), Zero<Float>(), Zero<Float>());
            model.operands[1].material = roughMaterial(0.3);
            const auto materials = operandMaterials(model);
            Assert::AreEqual(ASizeT{3}, materials.size(), L"three", LINE_INFO());
            for (auto index = Zero<ASizeT>(); index < materials.size(); ++index)
            {
                Assert::AreEqual(static_cast<Float>(0.1 * static_cast<double>(index + 1)), materials[index].roughness,
                                 static_cast<Float>(1e-6), L"in order", LINE_INFO());
            }
            Assert::IsTrue(operandMaterials(FormModel::of(FormKind::Sphere)).empty(), L"none of a sphere", LINE_INFO());

            const auto form = compileForm(model);
            const auto down = -OneZ<Float4>();
            const auto point = [](const double x, const double y)
            {
                return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(3), One<Float>());
            };
            Assert::AreEqual(Two<UInt_32>(), materialAt(*form, point(0.7, 0.3), down), L"the crater", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), materialAt(*form, point(-0.5, 0), down), L"the death star", LINE_INFO());
            Assert::AreEqual(static_cast<UInt_32>(3), materialAt(*form, point(3, 0), down), L"the sphere",
                             LINE_INFO());
        }

        TEST_METHOD(numbersALayersCopiesAlike)
        {
            // a box in material 1, its top bitten by two spheres in material 2 (one cutout on a grid of 2)
            auto model = FormModel::of(FormKind::CSGLayer);
            model.operands = {FormOperandModel{FormModel::of(FormKind::Box), {}}};
            model.operands[0].material = roughMaterial(0.1);
            FormOperandModel bites{FormModel::of(FormKind::Sphere), {}};
            bites.placement.scale = Float3(static_cast<Float>(0.4));
            bites.placement.translation = OneY<Float3>();
            bites.count = {2, 1, 1};
            bites.spacing = OneX<Float3>();
            bites.material = roughMaterial(0.2);
            model.cutouts = {bites};
            Assert::AreEqual(ASizeT{2}, operandMaterials(model).size(), L"the box's and the bites'", LINE_INFO());

            const auto form = compileForm(model);
            const auto down = -OneY<Float4>();
            const auto point = [](const double x)
            {
                return Float4(static_cast<Float>(x), static_cast<Float>(3), Zero<Float>(), One<Float>());
            };
            Assert::AreEqual(Two<UInt_32>(), materialAt(*form, point(-0.5), down), L"a bite", LINE_INFO());
            Assert::AreEqual(Two<UInt_32>(), materialAt(*form, point(0.5), down), L"the other bite", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), materialAt(*form, point(0), down), L"the box", LINE_INFO());
        }

        TEST_METHOD(lathesTurnTheirProfile)
        {
            auto model = FormModel::of(FormKind::Lathe);
            model.profile = {Float2(Half<Float>(), Zero<Float>()), Float2(One<Float>(), Two<Float>())};
            model.smoothing = static_cast<Float>(400);
            const auto lathe = compiledAs<raytracer::Lathe>(model);
            Assert::AreEqual(static_cast<ASizeT>(3), lathe.getFaceCount(), L"its side and two caps", LINE_INFO());
            const auto bounds = lathe.getBounding();
            Assert::AreEqual(Zero<Float>(), y(bounds.minimum), L"its bottom", LINE_INFO());
            Assert::AreEqual(Two<Float>(), y(bounds.maximum), L"its top", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(bounds.maximum), L"its widest", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), bottomLift(model, lathe, Two<Float3>()), L"on its bottom", LINE_INFO());
            model.profile[0] = Float2(Half<Float>(), NegativeOne<Float>());
            Assert::AreEqual(Two<Float>(), bottomLift(model, *compileForm(model), Two<Float3>()), L"below its origin",
                             LINE_INFO());
        }

        TEST_METHOD(csgFormsAndTheirOperandsStandOnTheirBottom)
        {
            // the box and the sphere standing on it: from -1 to 3, off its origin
            auto model = FormModel::of(FormKind::CSG);
            model.operation = raytracer::CSGOperation::Union;
            model.operands[0] = {FormModel::of(FormKind::Box), {}};
            model.operands[1] = {FormModel::of(FormKind::Sphere), {}};
            model.operands[1].placement.translation = Float3(Zero<Float>(), One<Float>(), Zero<Float>());
            model.operands[1].placement.anchor = Anchor::Bottom;
            const auto form = compileForm(model);
            Assert::AreEqual(static_cast<Float>(3), y(form->getBounding().maximum), L"the sphere's top", LINE_INFO());
            // lifted by its bottom's depth, not by half its height
            Assert::AreEqual(One<Float>(), bottomLift(model, *form, One<Float3>()), L"its bottom", LINE_INFO());
            Assert::AreEqual(Two<Float>(), bottomLift(model, *form, Two<Float3>()), L"scaled", LINE_INFO());
            Assert::AreEqual(
                Half<Float>(), bottomLift(FormModel::of(FormKind::Sphere), raytracer::Sphere(), Float3(Half<Float>())),
                L"a form by half its height", LINE_INFO()
            );

            // a lens of two spheres 1.6 apart, 1.2 across: bounded by the overlap of their boxes, 2 high
            auto lens = FormModel::of(FormKind::CSG);
            lens.operation = raytracer::CSGOperation::Intersection;
            lens.operands[0] = {FormModel::of(FormKind::Sphere), {}};
            lens.operands[1] = {FormModel::of(FormKind::Sphere), {}};
            lens.operands[0].placement.translation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-0.8));
            lens.operands[1].placement.translation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(0.8));
            const auto lensForm = compileForm(lens);
            Assert::AreEqual(NegativeOne<Float>(), y(lensForm->getBounding().minimum), L"its bounds", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), bottomLift(lens, *lensForm, One<Float3>()),
                             static_cast<Float>(2e-3), L"the lens stands on its rim", LINE_INFO());
            // also as an operand of a union
            auto both = FormModel::of(FormKind::CSG);
            both.operation = raytracer::CSGOperation::Union;
            both.operands[0] = {lens, {}};
            both.operands[1] = {lens, {}};
            both.operands[1].placement.translation = Float3(One<Float>(), Zero<Float>(), Zero<Float>());
            Assert::AreEqual(static_cast<Float>(0.6), bottomLift(both, *compileForm(both), One<Float3>()),
                             static_cast<Float>(2e-3), L"two lenses", LINE_INFO());
            // as the operand of another, standing on its origin
            auto outer = FormModel::of(FormKind::CSG);
            outer.operation = raytracer::CSGOperation::Union;
            outer.operands[1] = {model, {}};
            outer.operands[1].placement.anchor = Anchor::Bottom;
            Assert::AreEqual(
                static_cast<Float>(4), y(compileForm(outer)->getBounding().maximum), L"the nested sphere's top",
                LINE_INFO()
            );
        }

        TEST_METHOD(csgFormsTakeTwoSolids)
        {
            auto model = FormModel::of(FormKind::CSG);
            model.operands[1].form = FormModel::of(FormKind::Disc);
            Assert::IsNull(compileForm(model).get(), L"a disc", LINE_INFO());
            model.operands[1].form = FormModel::of(FormKind::Mesh);
            model.operands[1].form.mesh = "teapot";
            Assert::IsNull(compileForm(model).get(), L"a mesh without the resources", LINE_INFO());
            model.operands.pop_back();
            Assert::IsNull(compileForm(model).get(), L"one operand", LINE_INFO());
            model = FormModel::of(FormKind::CSG);
            model.operands[1].form = FormModel::of(FormKind::Plane);
            Assert::IsNotNull(compileForm(model).get(), L"a half-space", LINE_INFO());
        }

        TEST_METHOD(csgLayersRepeatTheirOperandsOnTheirGrids)
        {
            // the perforated plate: the box and 4 x 4 holes
            const auto model = FormModel::of(FormKind::CSGLayer);
            const auto form = compileForm(model);
            const auto* layer = dynamic_cast<const raytracer::CSGLayer*>(form.get());
            Assert::IsNotNull(layer, L"a CSG layer", LINE_INFO());
            const auto operands = layer->getOperands();
            Assert::AreEqual(ASizeT{17}, operands.size(), L"the plate and its holes", LINE_INFO());
            Assert::AreEqual(ASizeT{17}, layerOperandCount(model), L"counted", LINE_INFO());
            Assert::IsFalse(operands[0].isCutout(), L"the plate first", LINE_INFO());
            Assert::IsTrue(operands[1].isCutout(), L"then the holes", LINE_INFO());
            // around the placement's translation, 0.5 apart: the first at -0.75 on x and z
            const auto& first = operands[1].getBounding();
            Assert::AreEqual(static_cast<Float>(-0.9), x(first.minimum), static_cast<Float>(1e-5), L"x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-0.9), z(first.minimum), static_cast<Float>(1e-5), L"z", LINE_INFO());
            const auto& last = operands[16].getBounding();
            Assert::AreEqual(static_cast<Float>(0.9), x(last.maximum), static_cast<Float>(1e-5), L"x", LINE_INFO());
            Assert::IsTrue(&operands[1].getForm() != &operands[2].getForm(), L"each with a form of its own",
                           LINE_INFO());
            Assert::IsTrue(operands[1].hasMatrices(), L"stretched: matrices", LINE_INFO());
            Assert::AreEqual(ASizeT{5}, operandBits(model), L"the index of 17 solids", LINE_INFO());
            Assert::AreEqual(Zero<ASizeT>(), csgDepth(model), L"no CSG node", LINE_INFO());
            // its bounds are the plate's, off its origin where it stands on its bottom
            Assert::AreEqual(static_cast<Float>(0.15), bottomLift(model, *form, One<Float3>()),
                             static_cast<Float>(1e-6), L"half the plate's height", LINE_INFO());

            // round holes, moved and scaled alike along each axis: no matrices
            auto round = model;
            round.cutouts.front().form = FormModel::of(FormKind::Sphere);
            round.cutouts.front().placement.scale = Float3(static_cast<Float>(0.15));
            const auto roundForm = compileForm(round);
            const auto* roundLayer = dynamic_cast<const raytracer::CSGLayer*>(roundForm.get());
            Assert::IsNotNull(roundLayer, L"a CSG layer", LINE_INFO());
            Assert::IsFalse(roundLayer->getOperands()[1].hasMatrices(), L"moved and scaled", LINE_INFO());

            // without positives, nothing to show
            auto empty = model;
            empty.operands.clear();
            Assert::IsNull(compileForm(empty).get(), L"only cutouts", LINE_INFO());
        }

        TEST_METHOD(csgFormsBorrowClosedMeshes)
        {
            // the unit cube's mesh as "cube", a single square as "square"
            const auto cube = raytracer::Mesh::buildCubeMesh();
            const auto square = raytracer::Mesh::buildPlaneMesh();
            Assert::IsTrue(cube->isClosed(), L"the cube is closed", LINE_INFO());
            Assert::IsFalse(square->isClosed(), L"the square isn't", LINE_INFO());
            const MeshLookup meshes = [&](const FormModel& form) -> const raytracer::Mesh*
            {
                return form.kind == FormKind::Landscape || form.mesh == "cube" ? cube.get()
                    : form.mesh == "square" ? square.get() : nullptr;
            };

            // the death star with the cube fitted to 3 across instead of its sphere: a difference has the first
            // operand's bounds
            auto model = FormModel::of(FormKind::CSG);
            model.operands[0].form = FormModel::of(FormKind::Mesh);
            model.operands[0].form.mesh = "cube";
            model.operands[0].form.fit = static_cast<Float>(3);
            const auto form = compileForm(model, meshes);
            const auto* node = dynamic_cast<const raytracer::CSGNode*>(form.get());
            Assert::IsNotNull(node, L"a CSG node", LINE_INFO());
            Assert::IsTrue(&node->getFirst().getForm() == cube.get(), L"borrowed", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), x(form->getBounding().maximum), static_cast<Float>(1e-6),
                             L"fitted", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), bottomLift(model, *form, One<Float3>()),
                             static_cast<Float>(1e-6), L"standing on its bottom", LINE_INFO());

            model.operands[0].form.mesh = "square";
            Assert::IsNull(compileForm(model, meshes).get(), L"an open mesh", LINE_INFO());
            model.operands[0].form.mesh = "missing";
            Assert::IsNull(compileForm(model, meshes).get(), L"a mesh that doesn't load", LINE_INFO());

            // a landscape is a mesh as well
            model.operands[0].form = FormModel::of(FormKind::Landscape);
            const auto landscape = compileForm(model, meshes);
            Assert::IsTrue(
                &dynamic_cast<const raytracer::CSGNode&>(*landscape).getFirst().getForm() == cube.get(), L"a landscape",
                LINE_INFO()
            );

            // one with cuts is a CSG form of its own that borrows it, its walls' materials numbered
            auto& cutLandscape = model.operands[0].form;
            Assert::IsTrue(isMesh(cutLandscape) && !isCSG(cutLandscape), L"a mesh so far", LINE_INFO());
            LandscapeCutModel cellar;
            cellar.solid.form = FormModel::of(FormKind::CSG);
            cellar.solid.placement.scale = Float3(static_cast<Float>(0.2));
            cellar.solid.count = {3, 1, 1};
            cellar.solid.spacing = Float3(Half<Float>(), Zero<Float>(), Zero<Float>());
            cellar.solid.material = MaterialModel{};
            cellar.solid.material->type = MaterialType::Plastic;
            cutLandscape.landscape.cuts = {cellar};
            Assert::IsTrue(!isMesh(cutLandscape) && isCSG(cutLandscape) && isCutLandscape(cutLandscape), L"cut",
                           LINE_INFO());
            Assert::AreEqual(ASizeT{1}, csgDepth(cutLandscape), L"a node", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, layerOperandCount(cutLandscape), L"three cellars", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, operandBits(cutLandscape), L"its bit, two for the cellars, one of theirs",
                             LINE_INFO());
            const auto cut = compileForm(cutLandscape, meshes);
            const auto* const cutMesh = dynamic_cast<const raytracer::CutMesh*>(cut.get());
            Assert::IsNotNull(cutMesh, L"a cut mesh", LINE_INFO());
            Assert::IsTrue(&cutMesh->getMesh() == cube.get(), L"the borrowed one", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, cutMesh->getCuts().getOperands().size(), L"its cellars", LINE_INFO());
            Assert::AreEqual(operandBits(cutLandscape), cut->getOperandBits(), L"as many bits", LINE_INFO());
            Assert::AreEqual(UInt_32{1}, cutMesh->getCuts().getOperands()[2].getMaterial(), L"alike", LINE_INFO());
            const auto materials = operandMaterials(model);
            Assert::IsTrue(materials.size() == ASizeT{1} && materials[0].type == MaterialType::Plastic, L"the walls'",
                           LINE_INFO());
            Assert::AreEqual(Zero<Float>(), bottomLift(cutLandscape, *cut, One<Float3>()), L"by its sea", LINE_INFO());
            const auto ofCut = compileForm(model, meshes);
            Assert::IsNotNull(
                dynamic_cast<const raytracer::CutMesh*>(
                    &dynamic_cast<const raytracer::CSGNode&>(*ofCut).getFirst().getForm()
                ), L"an operand", LINE_INFO()
            );
            cutLandscape.landscape.cuts[0].solid.form = FormModel::of(FormKind::Mesh);
            cutLandscape.landscape.cuts[0].solid.form.mesh = "square";
            Assert::IsNull(compileForm(cutLandscape, meshes).get(), L"an open mesh cuts nothing", LINE_INFO());

            // the perforated plate's holes as cubes of 0.3, all copies of the one mesh
            auto layer = FormModel::of(FormKind::CSGLayer);
            layer.cutouts.front().form = FormModel::of(FormKind::Mesh);
            layer.cutouts.front().form.mesh = "cube";
            layer.cutouts.front().form.fit = static_cast<Float>(0.3);
            layer.cutouts.front().placement.scale = One<Float3>();
            const auto layerForm = compileForm(layer, meshes);
            const auto* compiledLayer = dynamic_cast<const raytracer::CSGLayer*>(layerForm.get());
            Assert::IsNotNull(compiledLayer, L"a CSG layer", LINE_INFO());
            const auto operands = compiledLayer->getOperands();
            Assert::AreEqual(ASizeT{17}, operands.size(), L"the plate and its holes", LINE_INFO());
            Assert::IsTrue(&operands[1].getForm() == cube.get() && &operands[16].getForm() == cube.get(),
                           L"the holes borrow the mesh", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-0.9), x(operands[1].getBounding().minimum), static_cast<Float>(1e-5),
                             L"the first hole's", LINE_INFO());
            layer.cutouts.front().form.mesh = "square";
            Assert::IsNull(compileForm(layer, meshes).get(), L"an open mesh in a layer", LINE_INFO());
        }

        TEST_METHOD(csgLayersTakeFiniteSolids)
        {
            auto model = FormModel::of(FormKind::CSGLayer);
            model.cutouts.front().form = FormModel::of(FormKind::Plane);
            Assert::IsNull(compileForm(model).get(), L"a plane", LINE_INFO());
            model.cutouts.front().form = FormModel::of(FormKind::Disc);
            Assert::IsNull(compileForm(model).get(), L"a disc", LINE_INFO());
            model.cutouts.front().form = FormModel::of(FormKind::CSG);
            const auto nested = compileForm(model);
            Assert::IsNotNull(nested.get(), L"a CSG form", LINE_INFO());
            Assert::AreEqual(ASizeT{5 + 1}, nested->getOperandBits(), L"the index's and the node's", LINE_INFO());
            Assert::AreEqual(ASizeT{5 + 1}, operandBits(model), L"as the model has them", LINE_INFO());
            model.cutouts.front().count = {1024, 1024, 2};
            Assert::IsNull(compileForm(model).get(), L"too many solids", LINE_INFO());
        }
    };
}
