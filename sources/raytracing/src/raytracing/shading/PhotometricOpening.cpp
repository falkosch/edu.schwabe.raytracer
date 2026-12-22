#include "raytracing/shading/PhotometricOpening.h"
#include "../../stdafx.h"

namespace raytracer
{
    PhotometricOpening PhotometricOpening::of(
        const Float width, const Float length, const Float height, const Float metresPerUnit, const bool since2002
    ) noexcept
    {
        // once per file: the signs, case by case
        const auto zero = Zero<Float>();
        const auto across = vectorization::abs(width) * metresPerUnit;
        const auto along = vectorization::abs(length) * metresPerUnit;
        const auto high = vectorization::abs(height) * metresPerUnit;
        const auto shaped = [high](const PhotometricOutline outline, const Float alongC0, const Float acrossC0)
        {
            return PhotometricOpening{outline, alongC0, acrossC0, high};
        };
        // since 2002 a negative height turns one negative extent into a lying cylinder's
        const auto lying = since2002 && height < zero;
        if (width > zero && length > zero)
        {
            return shaped(PhotometricOutline::Rectangle, along, across);
        }
        if (width < zero && length < zero)
        {
            return shaped(PhotometricOutline::Ellipse, along, across);
        }
        if ((width < zero && length > zero) || (width > zero && length < zero))
        {
            return shaped(lying ? PhotometricOutline::Rectangle : PhotometricOutline::Ellipse, along, across);
        }
        if (width < zero && length == zero && !lying)
        {
            // a circle by its diameter alone: the forms before 2002, which later files still use
            return shaped(PhotometricOutline::Ellipse, across, across);
        }
        if (!since2002 && height < zero && width == zero && length > zero)
        {
            // a lying cylinder of the height's diameter along the length
            return shaped(PhotometricOutline::Rectangle, along, high);
        }
        if (!since2002 && height < zero && width > zero && length == zero)
        {
            return shaped(PhotometricOutline::Rectangle, high, across);
        }
        return shaped(PhotometricOutline::None, zero, zero);
    }
}
