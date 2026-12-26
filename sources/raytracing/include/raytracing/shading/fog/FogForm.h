#pragma once

#include "FogSpans.h"
#include "FogVolume.h"

#include <primitives.h>
#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class Form;

    // The form of a volume of fog (FogShape::Form) in its place
    class FogForm
    {
    public:
        explicit FogForm(const FogVolume& volume) noexcept;

        // The volume with the box around its form in place of it, everywhere for an infinite form: what a ray is
        // tested against first, in the lanes with the other volumes
        [[nodiscard]] FogVolume boxOf(const FogVolume& volume) const noexcept;

        // Adds the parts of the ray inside the form, no farther than the reach
        void cross(const Ray& ray, Float reach, FogSpans& spansOut) const noexcept;

    private:
        std::shared_ptr<const Form> form;
        Float4 center;
        // takes vectors into the form's space
        MFloat4x4 toForm;
    };
}
