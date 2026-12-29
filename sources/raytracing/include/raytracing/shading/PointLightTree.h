#pragma once

#include "PointLightLanes.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // A tree over the scene's point lights (PointLightLanes's plain ones but the spots: a position and an emittance),
    // for the picks among many of them at a hit (SceneShader::sampleLighting, manyLightSamples): 8 wide, each child
    // the box of its lights as a sphere and their power, the leaves' children the lights themselves. A pick descends
    // by the children's weights as the hit sees them (the power times the best cosine to the hit's normal per the
    // squared distance: a light's own unshadowed diffuse light, a node's a bound but for the distances within its
    // box), by one variable stretched again at every level, and tells its light and the share of the picks that light
    // gets: weighing every light one by one, as without the tree, takes a pass over all of them per hit. The tree's
    // order is a line of the lights, so picks by variables in rising order come in that order, the same light's in a
    // row. None with fewer than MinLights such lights.
    class PointLightTree
    {
    public:
        using SpectrumList = PointLightLanes::SpectrumList;

        static constexpr ASizeT Width = Float8::SIZE;

        // The least number of lights that get a tree
        static constexpr ASizeT MinLights = 256;

        static constexpr UInt_32 LeafFlag = 0x80000000u;

        // A picked light, lights.size() and no share where the point sees none
        struct Pick
        {
            ASizeT light;
            Float share;
        };

        // One point's picks: the weights of the nodes that the last way down went through, for the next to take where
        // it goes the same way (rising variables mostly share the upper nodes)
        class Descent
        {
        public:
            Descent(const Float4& point, const Float4& normal) noexcept;

        private:
            friend class PointLightTree;

            // the levels whose nodes are kept: 8 children each, so all of any tree there is
            static constexpr ASizeT KeptLevels = 8;

            Float3x8 point;
            Float3 normal;
            Float8 weights[KeptLevels];
            Float sums[KeptLevels];
            UInt_32 nodes[KeptLevels];
        };

        // No tree
        PointLightTree() noexcept;

        // The tree of the lights that the lanes hold as plain point lights (no spots), with their emitted spectra
        // (SpectralContext::lightEmittance); none for fewer than minLights
        PointLightTree(
            const std::vector<std::unique_ptr<LightInfo>>& lights, const PointLightLanes& lanes,
            const SpectrumList& lightEmittance, ASizeT minLights = MinLights
        );

        // Whether there is none
        [[nodiscard]] bool empty() const noexcept;

        // The number of its lights
        [[nodiscard]] ASizeT size() const noexcept;

        // The indices of the lights that it doesn't hold, rising
        [[nodiscard]] const std::vector<UInt_32>& others() const noexcept;

        // The light a point picks by a variable in [0, 1)
        [[nodiscard]] Pick pick(Descent& descent, Float xi) const noexcept;

        // The light a point with a normal picks by a variable in [0, 1)
        [[nodiscard]] Pick pick(const Float4& point, const Float4& normal, Float xi) const noexcept;

    private:
        // 8 children: their centers, squared radii (0: a light) and powers (0: none), and the links to them (a node's
        // index, or a light's with the leaf flag)
        struct Node
        {
            Float3x8 centers;
            Float8 radiiSquared;
            Float8 powers;
            UInt_32 links[Width];

            Node() noexcept;
        };

        std::vector<Node, AlignedAllocator<Node>> nodes;
        std::vector<UInt_32> otherLights;
        ASizeT lightCount;
        ASizeT allLights;
    };
}
