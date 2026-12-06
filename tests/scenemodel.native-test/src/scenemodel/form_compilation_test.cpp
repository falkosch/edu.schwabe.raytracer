#include "scenemodel_tests.h"

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>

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
    }

    TEST_CLASS (FormCompilationTest)
    {
        public
        :
        // A placement's scale and anchor count on it
        TEST_METHOD(formsReachFromMinusOneToOneAroundTheirOrigin)
        {
            for (const auto kind : {
                     FormKind::Sphere, FormKind::Box, FormKind::Disc, FormKind::Cylinder, FormKind::Cone,
                     FormKind::Capsule, FormKind::RoundCone, FormKind::RoundBox, FormKind::RoundedCylinder,
                     FormKind::Torus, FormKind::CappedTorus, FormKind::Link, FormKind::Pyramid,
                     FormKind::Wedge, FormKind::HexagonalPrism, FormKind::Octahedron, FormKind::QuarticSphere,
                     FormKind::Goursat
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
        }

        TEST_METHOD(parametersReachTheForms)
        {
            const auto cylinder = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cylinder));
            Assert::AreEqual(One<Float>(), cylinder.topRadius, L"a cylinder is as wide at its top", LINE_INFO());
            const auto cone = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cone));
            Assert::AreEqual(Zero<Float>(), cone.topRadius, L"a cone ends in its apex", LINE_INFO());

            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), One<Float>(), static_cast<Float>(0.6));
            model.rounding = static_cast<Float>(0.1);
            const auto box = compiledAs<raytracer::RoundBox>(model);
            Assert::AreEqual(Half<Float>(), y(box.halfExtents), L"half the size", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), box.radius, L"rounding", LINE_INFO());

            model = FormModel::of(FormKind::CappedTorus);
            model.angle = static_cast<Float>(180);
            model.tubeRadius = static_cast<Float>(0.2);
            const auto torus = compiledAs<raytracer::CappedTorus>(model);
            Assert::AreEqual(
                Half<Float>() * Pi<Float>(), torus.halfAngle, static_cast<Float>(1e-6), L"half the angle", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(0.2), torus.tubeRadius, L"tube radius", LINE_INFO());

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.8);
            const auto link = compiledAs<raytracer::Link>(model);
            Assert::AreEqual(static_cast<Float>(0.4), link.halfWidth, L"half the width", LINE_INFO());

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), One<Float>());
            model.topSize = Float2(Half<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::AreEqual(Half<Float>(), y(pyramid.bottomHalfSize), L"half the bottom along z", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), x(pyramid.topHalfSize), L"half the top along x", LINE_INFO());

            model = FormModel::of(FormKind::Goursat);
            model.hollowness = static_cast<Float>(0.2);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::Goursat>(model).hollowness, L"hollowness", LINE_INFO()
            );
            model.hollowness = One<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.9), compiledAs<raytracer::Goursat>(model).hollowness, L"at most", LINE_INFO()
            );
        }

        // What an editor or a file can combine
        TEST_METHOD(parametersThatDontFitTogetherAreTakenAsFarAsTheyDo)
        {
            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), static_cast<Float>(0.4), Two<Float>());
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::RoundBox>(model).radius, L"half the smallest side",
                LINE_INFO()
            );

            model = FormModel::of(FormKind::RoundedCylinder);
            model.radius = static_cast<Float>(0.3);
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.3), compiledAs<raytracer::RoundedCylinder>(model).rounding,
                L"the cylinder's radius", LINE_INFO()
            );

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.4);
            model.tubeRadius = Half<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.1), compiledAs<raytracer::Link>(model).tubeRadius, L"a quarter of the width",
                LINE_INFO()
            );

            model = FormModel::of(FormKind::Cone);
            model.bottomRadius = Zero<Float>();
            Assert::IsTrue(
                compiledAs<raytracer::CappedCone>(model).bottomRadius > Zero<Float>(), L"some cone", LINE_INFO()
            );

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::IsTrue(y(pyramid.bottomHalfSize) > Zero<Float>(), L"some depth", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(pyramid.bottomHalfSize), L"its width as it is", LINE_INFO());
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
            Assert::IsNull(compileForm(model).get(), L"a mesh", LINE_INFO());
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
