#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The pass index (SceneObject::getPassIndex) of the object each pixel's primary ray hits first, laid out like the
    // image (the bottom row first); 0 where the ray leaves the scene. One sub-sample per pixel writes it: the middle
    // one of its first round (the center one for an odd number of sub-samples per row).
    class PassIndexMap
    {
    public:
        PassIndexMap();

        explicit PassIndexMap(const Size2& resolution);

        const Size2& getResolution() const;

        UInt_32& operator[](ASizeT index);

        UInt_32 operator[](ASizeT index) const;

        // The pass index of the pixel in the column and row (0 at the bottom); 0 outside the map
        UInt_32 at(ASizeT column, ASizeT row) const;

    private:
        Size2 resolution;

        std::vector<UInt_32> indices;
    };
}
