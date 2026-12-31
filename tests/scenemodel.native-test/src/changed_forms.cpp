#include "changed_forms.h"

namespace scenemodel::test
{
    std::vector<FormModel> plainAndChangedForms()
    {
        std::vector<FormModel> forms;
        const auto add = [&](const FormKind kind, auto&& change)
        {
            forms.push_back(FormModel::of(kind));
            auto changed = FormModel::of(kind);
            change(changed);
            forms.push_back(changed);
        };
        add(FormKind::Sphere, [](FormModel&) {});
        add(FormKind::Box, [](FormModel& form) { form.boxMapping = raytracer::BoxTextureMapping::Spherical; });
        add(FormKind::Plane, [](FormModel&) {});
        add(FormKind::Disc, [](FormModel&) {});
        add(FormKind::Cylinder, [](FormModel&) {});
        const auto changeRadii = [](FormModel& form)
        {
            form.bottomRadius = static_cast<Float>(0.25);
            form.topRadius = static_cast<Float>(0.75);
        };
        add(FormKind::Cone, changeRadii);
        add(FormKind::RoundCone, changeRadii);
        add(FormKind::Capsule, [](FormModel& form) { form.radius = static_cast<Float>(0.25); });
        add(FormKind::RoundBox, [](FormModel& form)
        {
            form.size = Float3(Two<Float>(), One<Float>(), Half<Float>());
            form.rounding = static_cast<Float>(0.1);
        });
        add(FormKind::RoundedCylinder, [](FormModel& form)
        {
            form.radius = Half<Float>();
            form.rounding = static_cast<Float>(0.1);
        });
        add(FormKind::Torus, [](FormModel& form) { form.tubeRadius = static_cast<Float>(0.125); });
        add(FormKind::CappedTorus, [](FormModel& form)
        {
            form.tubeRadius = static_cast<Float>(0.125);
            form.angle = static_cast<Float>(90);
        });
        add(FormKind::Link, [](FormModel& form)
        {
            form.tubeRadius = static_cast<Float>(0.125);
            form.width = static_cast<Float>(0.75);
        });
        add(FormKind::Pyramid, [](FormModel& form)
        {
            form.bottomSize = Float2(Two<Float>(), One<Float>());
            form.topSize = Float2(One<Float>(), Half<Float>());
        });
        for (const auto kind : {
                 FormKind::Wedge, FormKind::TriangularPrism, FormKind::HexagonalPrism, FormKind::Octahedron,
                 FormKind::QuarticSphere
             })
        {
            add(kind, [](FormModel&) {});
        }
        add(FormKind::Goursat, [](FormModel& form) { form.hollowness = static_cast<Float>(-0.25); });
        add(FormKind::Lathe, [](FormModel& form)
        {
            // a barrel, its ends closed level to the axis
            form.profile = {
                Float2(Half<Float>(), NegativeOne<Float>()), Float2(One<Float>(), Zero<Float>()),
                Float2(Half<Float>(), One<Float>())
            };
            form.smoothing = static_cast<Float>(20);
        });
        add(FormKind::TubePath, [](FormModel& form)
        {
            // a thin L out of the plane
            form.path = {
                Float3(Zero<Float>(), One<Float>(), Zero<Float>()), Float3(Zero<Float>()),
                Float3(Half<Float>(), Zero<Float>(), static_cast<Float>(0.25))
            };
            form.tubeRadius = static_cast<Float>(0.05);
        });
        add(FormKind::Landscape, [](FormModel& form)
        {
            // small and coarse, a clearing of each shape in it
            auto& landscape = form.landscape;
            landscape.seed = 7;
            landscape.size = Float2(static_cast<Float>(4), static_cast<Float>(3));
            landscape.height = Half<Float>();
            landscape.featureSize = Two<Float>();
            landscape.roughness = static_cast<Float>(0.4);
            landscape.ridges = static_cast<Float>(0.75);
            landscape.warp = static_cast<Float>(0.2);
            landscape.edge = static_cast<Float>(0.4);
            landscape.erosion = static_cast<Float>(3);
            landscape.steepest = static_cast<Float>(35);
            landscape.depth = static_cast<Float>(0.25);
            landscape.resolution = 12;
            ClearingModel yard;
            yard.position = Float2(One<Float>(), Half<Float>());
            yard.size = Float2(One<Float>(), Half<Float>());
            yard.rotation = static_cast<Float>(30);
            yard.margin = static_cast<Float>(0.1);
            yard.blend = static_cast<Float>(0.25);
            yard.height = static_cast<Float>(0.2);
            ClearingModel pond;
            pond.shape = ClearingShape::Disc;
            pond.position = Float2(NegativeOne<Float>(), Zero<Float>());
            pond.radius = Half<Float>();
            ClearingModel field;
            field.shape = ClearingShape::Outline;
            field.points = {Float2(Zero<Float>()), Float2(One<Float>(), Zero<Float>()), Float2(One<Float>())};
            ClearingModel house;
            house.shape = ClearingShape::Objects;
            house.objects = {"object"};
            landscape.clearings = {yard, pond, field, house};
            LandscapeCutModel tunnel;
            tunnel.solid.form = FormModel::of(FormKind::Cylinder);
            tunnel.solid.placement.rotation = Float3(static_cast<Float>(90), Zero<Float>(), Zero<Float>());
            tunnel.solid.placement.scale = Float3(static_cast<Float>(0.2), Two<Float>(), static_cast<Float>(0.2));
            tunnel.solid.count = {2, 1, 1};
            tunnel.solid.spacing = Float3(Half<Float>(), Zero<Float>(), Zero<Float>());
            tunnel.solid.material = MaterialModel{};
            tunnel.solid.material->type = MaterialType::Plastic;
            LandscapeCutModel cellar;
            cellar.shape = CutShape::Objects;
            cellar.objects = {"house", "shed"};
            cellar.margin = static_cast<Float>(0.02);
            cellar.solid.material = MaterialModel{};
            landscape.cuts = {tunnel, cellar};
        });
        add(FormKind::Tree, [](FormModel& form)
        {
            // small and bare enough for the tests that compile it, two levels of branches unlike each other
            auto& tree = form.tree;
            tree.seed = 7;
            tree.height = static_cast<Float>(3);
            tree.trunkRadius = static_cast<Float>(0.1);
            tree.flare = static_cast<Float>(0.25);
            tree.stems = 2;
            tree.stemVariation = static_cast<Float>(0.4);
            tree.lean = static_cast<Float>(10);
            tree.leanVariation = static_cast<Float>(5);
            tree.forks = 2;
            tree.forkAngle = static_cast<Float>(30);
            tree.bend = static_cast<Float>(-0.25);
            tree.wobble = static_cast<Float>(15);
            tree.crown = raytracer::CrownShape::BluntFlame;
            tree.thinning = static_cast<Float>(1.5);
            TreeBranchesModel limbs;
            limbs.count = 4;
            limbs.perWhorl = 2;
            limbs.arrangement = raytracer::BranchArrangement::Flat;
            limbs.bare = static_cast<Float>(0.2);
            limbs.length = Half<Float>();
            limbs.lengthVariation = static_cast<Float>(0.1);
            limbs.angle = static_cast<Float>(70);
            limbs.tipAngle = static_cast<Float>(30);
            limbs.angleVariation = static_cast<Float>(8);
            limbs.turn = static_cast<Float>(90);
            limbs.bend = static_cast<Float>(0.5);
            limbs.wobble = static_cast<Float>(20);
            TreeBranchesModel twigs;
            twigs.count = 3;
            tree.branches = {limbs, twigs};
            tree.leaves.shape = raytracer::LeafShape::Lobed;
            tree.leaves.count = 5;
            tree.leaves.share = static_cast<Float>(0.75);
            tree.leaves.arrangement = raytracer::BranchArrangement::Flat;
            tree.leaves.bare = static_cast<Float>(0.3);
            tree.leaves.size = static_cast<Float>(0.2);
            tree.leaves.sizeVariation = static_cast<Float>(0.1);
            tree.leaves.width = static_cast<Float>(0.9);
            tree.leaves.angle = static_cast<Float>(40);
            tree.leaves.angleVariation = static_cast<Float>(5);
            tree.leaves.bend = static_cast<Float>(0.4);
            tree.leaves.facing = static_cast<Float>(0.8);
            tree.detail = 6;
        });
        add(FormKind::CSG, [](FormModel& form)
        {
            // the union of a thin torus and the default CSG form, turned and placed by its bottom
            form.operation = raytracer::CSGOperation::Union;
            form.operands[0].form = FormModel::of(FormKind::Torus);
            form.operands[0].form.tubeRadius = static_cast<Float>(0.125);
            auto& nested = form.operands[1].form;
            auto& placement = form.operands[1].placement;
            nested = FormModel::of(FormKind::CSG);
            placement.scale = Float3(Half<Float>());
            placement.rotation = Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30));
            placement.anchor = Anchor::Bottom;
            // in brass, its crater red
            form.operands[1].material = MaterialModel{};
            form.operands[1].material->type = MaterialType::Metal;
            form.operands[1].material->color =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.6), static_cast<Float>(0.3));
            nested.operands[1].material = MaterialModel{};
            nested.operands[1].material->color = Color::linearSRGB(Half<Float>(), Zero<Float>(), Zero<Float>());
        });
        add(FormKind::CSGLayer, [](FormModel& form)
        {
            // a ring standing on the plate, the holes on a grid of 3 x 2 x 1, the default CSG form and a mesh as
            // cutouts
            FormOperandModel ring{FormModel::of(FormKind::Torus), {}};
            ring.placement.translation = Float3(Zero<Float>(), static_cast<Float>(0.15), Zero<Float>());
            ring.placement.anchor = Anchor::Bottom;
            form.operands.push_back(ring);
            auto& holes = form.cutouts.front();
            holes.count = {3, 2, 1};
            holes.spacing = Float3(static_cast<Float>(0.6), static_cast<Float>(0.1), Zero<Float>());
            holes.material = MaterialModel{};
            holes.material->type = MaterialType::Plastic;
            holes.material->roughness = static_cast<Float>(0.4);
            FormOperandModel bite{FormModel::of(FormKind::CSG), {}};
            bite.placement.scale = Float3(static_cast<Float>(0.2));
            form.cutouts.push_back(bite);
            FormOperandModel bunny{FormModel::of(FormKind::Mesh), {}};
            bunny.form.mesh = "bunny_low";
            bunny.form.fit = static_cast<Float>(0.3);
            bunny.placement.translation = Float3(Half<Float>(), Zero<Float>(), Half<Float>());
            form.cutouts.push_back(bunny);
        });
        return forms;
    }
}
