#pragma once

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class Form;

    // How deep the points of a finite solid lie inside it, for a fog's soft edge (FogVolume::formDepth): the distance
    // to the nearest point of its surface in the form's own space, per that of its deepest point, as a table over its
    // box. The surface comes from the form's spans along the table's lines in all three directions, which the nearest
    // points are found among (a jump flood, Rong and Tan 2006), so any solid has one: CSG forms and closed meshes too.
    // Parts thinner than the table's cells (a 44th of the box) may be missing. A few milliseconds to build.
    class FormDepth
    {
    public:
        // The table's points per axis
        static constexpr ASizeT Resolution = 48;

        // The form: a solid that isn't infinite
        explicit FormDepth(const std::shared_ptr<const Form>& form);

        // At 8 points in the form's space: 1 at its deepest point, 0 at its surface, negative outside
        [[nodiscard]] Float8 at(const Float3x8& points) const noexcept;

    private:
        // rows along x, planes of rows along y
        std::vector<Float8, AlignedAllocator<Float8>> depths;
        Float3x8 origin;
        Float3x8 pointsPerLength;
    };
}
