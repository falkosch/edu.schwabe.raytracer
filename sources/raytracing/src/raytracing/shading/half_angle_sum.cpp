#include "raytracing/shading/half_angle_sum.h"

using namespace vectorization;

namespace raytracer
{
    Float4 halfAngleSum(const Float4& sines) noexcept
    {
        const auto cosines = sqrt(max(Zero<Float4>(), One<Float4>() - sqr(sines)));
        // the sum's cosine ca cb - sa sb and sine sa cb + ca sb, from one product
        const auto left = blend<false, true, true, false>(xxxx(cosines), xxxx(sines));
        const auto right = blend<false, true, false, true>(yyyy(cosines), yyyy(sines));
        const auto products = left * right;
        const auto sum = addSubtract(
            swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(products),
            swizzle<VectorIndices::Y, VectorIndices::W, VectorIndices::Y, VectorIndices::W>(products)
        );
        const auto cosSum = xxxx(sum);
        const auto sinSum = yyyy(sum);

        // Of the half angle's cosine and sine, the larger one is sqrt((1 + |cos|) / 2), without cancellation; the
        // other one follows from the sum's sine, 2 sin cos of the half. The cosine is the larger one up to a sum of
        // pi / 2.
        const auto larger = sqrt(Half<Float4>() * (One<Float4>() + abs(cosSum)));
        const auto smaller = max(sinSum / (larger + larger), Zero<Float4>());
        const auto cosSin = blend<false, true, false, true>(larger, smaller);
        const auto half = select(cosSum >= Zero<Float4>(), cosSin, yxwz(cosSin));

        // a negative sum: the first angle below the second one's negative, as their sines are
        const auto negative = xxxx(sines) < -yyyy(sines);
        return select(negative, OneX<Float4>(), blend<false, false, true, true>(half, Zero<Float4>()));
    }
}
