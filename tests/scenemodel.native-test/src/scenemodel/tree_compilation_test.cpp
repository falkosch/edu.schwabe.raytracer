#include "scenemodel_tests.h"

#include <scenemodel/tree_compilation.h>

namespace scenemodel::test
{
    TEST_CLASS (TreeCompilationTest)
    {
        public
        :
        TEST_METHOD(handsItsParametersOn)
        {
            TreeModel model;
            model.seed = 5;
            model.height = static_cast<Float>(3);
            model.trunkRadius = static_cast<Float>(0.3);
            model.flare = static_cast<Float>(0.7);
            model.stems = 4;
            model.stemVariation = static_cast<Float>(0.6);
            model.lean = static_cast<Float>(11);
            model.leanVariation = static_cast<Float>(12);
            model.forks = 3;
            model.forkAngle = static_cast<Float>(13);
            model.bend = static_cast<Float>(-0.4);
            model.wobble = static_cast<Float>(14);
            model.crown = raytracer::CrownShape::Flame;
            model.thinning = static_cast<Float>(1.7);
            TreeBranchesModel level;
            level.count = 21;
            level.perWhorl = 3;
            level.arrangement = raytracer::BranchArrangement::Flat;
            level.bare = static_cast<Float>(0.15);
            level.length = static_cast<Float>(0.45);
            level.lengthVariation = static_cast<Float>(0.25);
            level.angle = static_cast<Float>(61);
            level.tipAngle = static_cast<Float>(62);
            level.angleVariation = static_cast<Float>(6);
            level.turn = static_cast<Float>(63);
            level.bend = static_cast<Float>(0.35);
            level.wobble = static_cast<Float>(7);
            model.branches = {level};
            model.leaves.shape = raytracer::LeafShape::Needle;
            model.leaves.count = 8;
            model.leaves.share = static_cast<Float>(0.9);
            model.leaves.arrangement = raytracer::BranchArrangement::Flat;
            model.leaves.bare = static_cast<Float>(0.05);
            model.leaves.size = static_cast<Float>(0.02);
            model.leaves.sizeVariation = static_cast<Float>(0.3);
            model.leaves.width = static_cast<Float>(0.4);
            model.leaves.angle = static_cast<Float>(64);
            model.leaves.angleVariation = static_cast<Float>(9);
            model.leaves.bend = static_cast<Float>(0.55);
            model.leaves.facing = static_cast<Float>(0.65);
            model.detail = 10;

            raytracer::TreeParameters expected;
            expected.seed = 5;
            expected.height = model.height;
            expected.trunkRadius = model.trunkRadius;
            expected.flare = model.flare;
            expected.stems = 4;
            expected.stemVariation = model.stemVariation;
            expected.lean = model.lean;
            expected.leanVariation = model.leanVariation;
            expected.forks = 3;
            expected.forkAngle = model.forkAngle;
            expected.bend = model.bend;
            expected.wobble = model.wobble;
            expected.crown = model.crown;
            expected.thinning = model.thinning;
            raytracer::TreeBranches branches;
            branches.count = 21;
            branches.perWhorl = 3;
            branches.arrangement = level.arrangement;
            branches.bare = level.bare;
            branches.length = level.length;
            branches.lengthVariation = level.lengthVariation;
            branches.angle = level.angle;
            branches.tipAngle = level.tipAngle;
            branches.angleVariation = level.angleVariation;
            branches.turn = level.turn;
            branches.bend = level.bend;
            branches.wobble = level.wobble;
            expected.levels = {branches};
            expected.leaves.shape = model.leaves.shape;
            expected.leaves.count = 8;
            expected.leaves.share = model.leaves.share;
            expected.leaves.arrangement = model.leaves.arrangement;
            expected.leaves.bare = model.leaves.bare;
            expected.leaves.size = model.leaves.size;
            expected.leaves.sizeVariation = model.leaves.sizeVariation;
            expected.leaves.width = model.leaves.width;
            expected.leaves.angle = model.leaves.angle;
            expected.leaves.angleVariation = model.leaves.angleVariation;
            expected.leaves.bend = model.leaves.bend;
            expected.leaves.facing = model.leaves.facing;
            expected.detail = 10;
            Assert::IsTrue(expected == compileTree(model), L"all of them", LINE_INFO());

            // what it went through as the damage that it did
            model.condition.shade = static_cast<Float>(0.4);
            model.condition.yearsDead = static_cast<Float>(10);
            const auto damaged = compileTree(model).damage;
            Assert::AreEqual(5u, damaged.seed, L"by its seed", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), damaged.shaded, L"shade", LINE_INFO());
            Assert::IsTrue(damaged.decay > static_cast<Float>(0.1), L"dead", LINE_INFO());
        }

        TEST_METHOD(valuesOutOfRangeAreTakenAsFarAsTheyGo)
        {
            TreeModel model;
            model.stems = 0;
            model.forks = 100;
            model.bend = Two<Float>();
            model.detail = 0;
            model.branches = {TreeBranchesModel{}};
            model.branches[0].count = -1;
            model.branches[0].perWhorl = 0;
            model.branches[0].bare = Two<Float>();
            model.leaves.share = NegativeOne<Float>();
            const auto parameters = compileTree(model);
            Assert::AreEqual(1u, parameters.stems, L"a trunk", LINE_INFO());
            Assert::AreEqual(24u, parameters.forks, L"forks", LINE_INFO());
            Assert::AreEqual(One<Float>(), parameters.bend, L"straight up", LINE_INFO());
            Assert::AreEqual(1u, parameters.detail, L"detail", LINE_INFO());
            Assert::AreEqual(0u, parameters.levels[0].count, L"no branches", LINE_INFO());
            Assert::AreEqual(1u, parameters.levels[0].perWhorl, L"one per whorl", LINE_INFO());
            Assert::AreEqual(One<Float>(), parameters.levels[0].bare, L"bare", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), parameters.leaves.share, L"winter", LINE_INFO());
        }
    };
}
