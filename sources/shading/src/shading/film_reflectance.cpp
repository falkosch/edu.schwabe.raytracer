#include "shading/film_reflectance.h"

namespace shading
{
    using vectorization::abs;
    using vectorization::cos;
    using vectorization::exp;
    using vectorization::max;
    using vectorization::min;
    using vectorization::sqrt;

    namespace
    {
        // The least squared cosine of the film (times its index ratio's square) that the terms divide by: the limit at
        // the film's critical angle is reached well before
        constexpr auto LeastFilmCosineSquared = static_cast<Float>(1e-6);

        // Beyond this decay nothing measurable tunnels through the film (cosh stays far from overflowing its squares)
        constexpr auto MostDecay = static_cast<Float>(20);

        // (d^2 q^2 (1 + c) + e^2 (1 - c)) / (s^2 q^2 (1 + c) + f^2 (1 - c)): one polarisation's reflectance (see
        // filmReflectance), 0 where neither side has any (equal indices at a grazing angle)
        [[nodiscard]] Float8 polarized(
            const Float8& bareDifference, const Float8& bareSum, const Float8& filmDifference, const Float8& filmSum,
            const Float8& inPhase, const Float8& outOfPhase
        ) noexcept
        {
            const auto reflected = multiplyAdd(sqr(bareDifference), inPhase, sqr(filmDifference) * outOfPhase);
            const auto arriving = multiplyAdd(sqr(bareSum), inPhase, sqr(filmSum) * outOfPhase);
            return select(arriving != Zero<Float8>(), reflected / arriving, Zero<Float8>());
        }
    }

    Float8 filmReflectance(
        const Float8& negNdotI, const Float8& etaItoT, const Float8& etaTtoI, const Float8& filmRatioSquared,
        const Float8& phases
    ) noexcept
    {
        // The characteristic matrix of a layer without absorption (Born and Wolf, 1.6) gives, for the admittances a, b
        // and q of the two media and the film and the phase delta = phases q / 2 across it,
        //   R = ((a - b)^2 cos^2 delta + (a b / q - q)^2 sin^2 delta)
        //     / ((a + b)^2 cos^2 delta + (a b / q + q)^2 sin^2 delta)
        // which is Airy's sum in real numbers: one cosine, that of 2 delta, and one division per polarisation, each
        // term times q^2. The s-polarized admittances are the indices times the cosines, the p-polarized ones the
        // indices per the cosines (times both media's cosines here, so that nothing is divided by 0), all per I's index
        const auto cosI = min(max(negNdotI, Zero<Float8>()), One<Float8>());
        const auto sinSqrI = One<Float8>() - sqr(cosI);
        const auto cosSqrT = One<Float8>() - sqr(etaItoT) * sinSqrI;
        const auto cosT = sqrt(max(cosSqrT, Zero<Float8>()));
        const auto exactCosSqr = filmRatioSquared - sinSqrI;
        const auto least = Float8(LeastFilmCosineSquared);
        const auto filmCosSqr = select(abs(exactCosSqr) < least, least, exactCosSqr);
        const auto twiceDelta = phases * sqrt(abs(filmCosSqr));
        auto cosine = cos(twiceDelta);
        // a branch: only a film of an index below both media's meets it. There the cosine is the hyperbolic one, of the
        // wave that decays across the film, and q^2 is negative, both terms alike
        if (const auto evanescent = filmCosSqr < Zero<Float8>(); anyTrue(evanescent))
        {
            const auto growing = exp(min(twiceDelta, Float8(MostDecay)));
            cosine = select(evanescent, Half<Float8>() * (growing + One<Float8>() / growing), cosine);
        }
        const auto inPhase = filmCosSqr * (One<Float8>() + cosine);
        const auto outOfPhase = One<Float8>() - cosine;

        // s: a = cos I, b = the index ratio times cos T
        const auto b = etaTtoI * cosT;
        const auto ab = cosI * b;
        const auto rs = polarized(cosI - b, cosI + b, ab - filmCosSqr, ab + filmCosSqr, inPhase, outOfPhase);
        // p, times cos I cos T
        const auto bp = etaTtoI * cosI;
        const auto cosines = filmRatioSquared * cosI * cosT;
        const auto abp = etaTtoI * filmCosSqr / filmRatioSquared;
        const auto rp = polarized(cosT - bp, cosT + bp, abp - cosines, abp + cosines, inPhase, outOfPhase);
        return select(cosSqrT < Zero<Float8>(), One<Float8>(), Half<Float8>() * (rs + rp));
    }
}
