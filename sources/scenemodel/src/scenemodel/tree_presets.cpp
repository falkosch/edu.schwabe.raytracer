#include "scenemodel/tree_presets.h"
#include "../stdafx.h"

namespace scenemodel
{
    using raytracer::BranchArrangement;
    using raytracer::CrownShape;
    using raytracer::LeafShape;

    namespace
    {
        // Bark of the colour with grooves along the trunk: how far they lie apart, how long and how deep they are
        [[nodiscard]] MaterialModel
        bark(const Color& color, const Float_64 width, const Float_64 length, const Float_64 depth)
        {
            MaterialModel material;
            material.color = color;
            material.bumpHeight = static_cast<Float>(depth);
            SolidNoiseModel grooves;
            grooves.size = Float3(static_cast<Float>(width), static_cast<Float>(length), static_cast<Float>(width));
            grooves.shape = raytracer::NoiseShape::Ridged;
            material.channelOverride(MaterialChannel::Bump) = ChannelModel::solidNoiseOf(grooves);
            return material;
        }

        [[nodiscard]] MeshMaterialModel leavesOf(const Color& color, const Float_64 translucency)
        {
            MaterialModel material;
            material.type = MaterialType::Translucent;
            material.color = color;
            material.translucency = static_cast<Float>(translucency);
            return {TreeModel::LeavesMaterial, material};
        }

        [[nodiscard]] Color colorOf(const Float_64 red, const Float_64 green, const Float_64 blue) noexcept
        {
            return Color::linearSRGB(static_cast<Float>(red), static_cast<Float>(green), static_cast<Float>(blue));
        }

        // A tree without what makes the default one a broadleaf: straight and bare, its leaves as they grow
        [[nodiscard]] TreeModel plainTree()
        {
            TreeModel tree;
            tree.forks = 0;
            tree.bend = Zero<Float>();
            tree.wobble = static_cast<Float>(10);
            tree.branches.clear();
            tree.leaves.bare = Zero<Float>();
            tree.leaves.width = static_cast<Float>(0.6);
            tree.leaves.bend = Zero<Float>();
            return tree;
        }

        [[nodiscard]] TreeModel conifer()
        {
            auto tree = plainTree();
            tree.height = static_cast<Float>(12);
            tree.trunkRadius = static_cast<Float>(0.16);
            tree.wobble = static_cast<Float>(3);
            tree.crown = CrownShape::Cone;
            tree.branches = {
                {
                    .count = 100,
                    .perWhorl = 5,
                    .bare = static_cast<Float>(0.1),
                    .length = static_cast<Float>(0.25),
                    .lengthVariation = static_cast<Float>(0.15),
                    .angle = static_cast<Float>(105),
                    .tipAngle = static_cast<Float>(35),
                    .angleVariation = static_cast<Float>(8),
                    .turn = static_cast<Float>(40),
                    .bend = static_cast<Float>(0.15),
                    .wobble = static_cast<Float>(12),
                },
                {
                    .count = 26,
                    .arrangement = BranchArrangement::Flat,
                    .bare = static_cast<Float>(0.1),
                    .length = static_cast<Float>(0.42),
                    .lengthVariation = static_cast<Float>(0.1),
                    .angle = static_cast<Float>(55),
                    .tipAngle = static_cast<Float>(45),
                    .angleVariation = static_cast<Float>(8),
                    .bend = static_cast<Float>(-0.1),
                    .wobble = static_cast<Float>(10),
                },
            };
            tree.leaves.shape = LeafShape::Needle;
            tree.leaves.count = 90;
            // (each stands for a few: as many as there are would take gigabytes)
            tree.leaves.size = static_cast<Float>(0.1);
            tree.leaves.width = static_cast<Float>(0.16);
            tree.leaves.facing = Zero<Float>();
            return tree;
        }

        [[nodiscard]] TreeModel birch()
        {
            auto tree = plainTree();
            tree.height = static_cast<Float>(11);
            tree.trunkRadius = static_cast<Float>(0.11);
            tree.wobble = static_cast<Float>(12);
            tree.crown = CrownShape::BluntFlame;
            tree.branches = {
                {
                    .count = 44,
                    .bare = static_cast<Float>(0.3),
                    .length = static_cast<Float>(0.28),
                    .lengthVariation = static_cast<Float>(0.2),
                    .angle = static_cast<Float>(55),
                    .tipAngle = static_cast<Float>(30),
                    .angleVariation = static_cast<Float>(8),
                    .bend = static_cast<Float>(-0.15),
                    .wobble = static_cast<Float>(25),
                },
                {
                    .count = 18,
                    .bare = static_cast<Float>(0.2),
                    .length = static_cast<Float>(0.45),
                    .lengthVariation = static_cast<Float>(0.25),
                    .tipAngle = static_cast<Float>(35),
                    .angleVariation = static_cast<Float>(15),
                    .bend = static_cast<Float>(-0.75),
                    .wobble = static_cast<Float>(25),
                },
            };
            tree.leaves.count = 28;
            tree.leaves.size = static_cast<Float>(0.08);
            tree.leaves.width = static_cast<Float>(0.75);
            tree.leaves.bend = static_cast<Float>(-0.6);
            tree.leaves.facing = static_cast<Float>(0.2);
            return tree;
        }

        [[nodiscard]] TreeModel bush()
        {
            auto tree = plainTree();
            tree.height = static_cast<Float>(1.6);
            tree.trunkRadius = static_cast<Float>(0.018);
            tree.stems = 14;
            tree.lean = static_cast<Float>(28);
            tree.leanVariation = static_cast<Float>(20);
            tree.bend = static_cast<Float>(0.2);
            tree.wobble = static_cast<Float>(35);
            tree.crown = CrownShape::Hemisphere;
            tree.branches = {
                {
                    .count = 16,
                    .bare = static_cast<Float>(0.15),
                    .length = static_cast<Float>(0.35),
                    .lengthVariation = static_cast<Float>(0.25),
                    .tipAngle = static_cast<Float>(35),
                    .angleVariation = static_cast<Float>(15),
                    .bend = static_cast<Float>(0.2),
                    .wobble = static_cast<Float>(30),
                },
            };
            tree.leaves.count = 26;
            tree.leaves.size = static_cast<Float>(0.07);
            tree.leaves.facing = static_cast<Float>(0.6);
            return tree;
        }

        [[nodiscard]] TreeModel fern()
        {
            auto tree = plainTree();
            tree.height = static_cast<Float>(0.9);
            tree.trunkRadius = static_cast<Float>(0.004);
            tree.flare = One<Float>();
            tree.stems = 14;
            tree.lean = static_cast<Float>(38);
            tree.leanVariation = static_cast<Float>(12);
            tree.bend = static_cast<Float>(-0.45);
            tree.wobble = static_cast<Float>(8);
            tree.crown = CrownShape::Flame;
            tree.branches = {
                {
                    .count = 56,
                    .perWhorl = 2,
                    .arrangement = BranchArrangement::Flat,
                    .bare = static_cast<Float>(0.15),
                    .length = static_cast<Float>(0.2),
                    .lengthVariation = static_cast<Float>(0.05),
                    .angle = static_cast<Float>(75),
                    .angleVariation = static_cast<Float>(3),
                    .bend = static_cast<Float>(-0.05),
                },
            };
            tree.leaves.count = 16;
            tree.leaves.arrangement = BranchArrangement::Flat;
            tree.leaves.size = static_cast<Float>(0.022);
            tree.leaves.width = Half<Float>();
            tree.leaves.angle = static_cast<Float>(65);
            tree.leaves.angleVariation = static_cast<Float>(5);
            tree.leaves.facing = Zero<Float>();
            // (its stalks are thin)
            tree.detail = 8;
            return tree;
        }

        [[nodiscard]] TreeModel grass()
        {
            auto tree = plainTree();
            tree.height = static_cast<Float>(0.35);
            tree.trunkRadius = static_cast<Float>(0.002);
            tree.stems = 80;
            tree.lean = static_cast<Float>(15);
            tree.leanVariation = static_cast<Float>(15);
            tree.bend = static_cast<Float>(-0.3);
            tree.leaves.shape = LeafShape::Needle;
            tree.leaves.count = 6;
            tree.leaves.size = static_cast<Float>(0.2);
            tree.leaves.width = static_cast<Float>(0.03);
            tree.leaves.angle = static_cast<Float>(20);
            tree.detail = 6;
            return tree;
        }

        [[nodiscard]] PlantModel plantOf(TreeModel tree, MaterialModel bark, MeshMaterialModel leaves)
        {
            PlantModel plant;
            // the bark follows the branches, its sizes the trunk's
            if (auto& bumps = bark.channelOverride(MaterialChannel::Bump); bumps)
            {
                bumps->solidNoise.tubeRadius = tree.trunkRadius;
            }
            plant.form.kind = FormKind::Tree;
            plant.form.tree = std::move(tree);
            plant.material = std::move(bark);
            plant.meshMaterials = {std::move(leaves)};
            return plant;
        }
    }

    PlantModel treePreset(const TreePreset preset)
    {
        switch (preset)
        {
        case TreePreset::Broadleaf:
            return plantOf(
                TreeModel(), bark(colorOf(0.13, 0.095, 0.065), 0.06, 0.5, 0.03),
                leavesOf(colorOf(0.12, 0.24, 0.045), 0.45)
            );
        case TreePreset::Conifer:
            return plantOf(
                conifer(), bark(colorOf(0.12, 0.075, 0.05), 0.05, 0.15, 0.02),
                leavesOf(colorOf(0.05, 0.115, 0.045), 0.2)
            );
        case TreePreset::Birch:
            {
                // white, with dark bands around the trunk where the bark splits
                auto trunk = bark(colorOf(0.65, 0.62, 0.55), 0.3, 0.05, 0.004);
                LayerPlaceModel bands;
                bands.cover = static_cast<Float>(0.2);
                bands.patchSize = static_cast<Float>(0.12);
                bands.patchSoftness = static_cast<Float>(0.1);
                auto dark = ChannelModel::constant(colorOf(0.06, 0.05, 0.045));
                dark.place = bands;
                trunk.channelOverride(MaterialChannel::Diffusion) =
                    ChannelModel::layered({ChannelModel::constant(trunk.color), std::move(dark)});
                return plantOf(birch(), std::move(trunk), leavesOf(colorOf(0.19, 0.31, 0.06), 0.5));
            }
        case TreePreset::Bush:
            return plantOf(
                bush(), bark(colorOf(0.14, 0.1, 0.07), 0.01, 0.06, 0.003), leavesOf(colorOf(0.1, 0.2, 0.05), 0.4)
            );
        case TreePreset::Fern:
            {
                MaterialModel stalks;
                stalks.color = colorOf(0.16, 0.2, 0.06);
                return plantOf(fern(), std::move(stalks), leavesOf(colorOf(0.13, 0.28, 0.05), 0.5));
            }
        case TreePreset::Grass:
            {
                MaterialModel stalks;
                stalks.color = colorOf(0.12, 0.2, 0.05);
                return plantOf(grass(), std::move(stalks), leavesOf(colorOf(0.13, 0.24, 0.05), 0.5));
            }
        }
        return {};
    }
}
