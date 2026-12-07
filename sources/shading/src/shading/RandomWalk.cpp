#include "shading/RandomWalk.h"

#include "shading/HenyeyGreensteinLobe.h"
#include "shading/sampling.h"
#include "shading/tangent_frame.h"

#include <limits>

namespace shading
{
    namespace
    {
        // the seeds of a step's random numbers from the walk's: the wavelength and the distance, the direction, the
        // choice between the medium's and the guide's
        [[nodiscard]] Float4 stepPoint(const UInt_32 seed, const ASizeT value) noexcept
        {
            return sequencePoint2D(deriveSeed(seed, static_cast<UInt_32>(value)), Zero<ASizeT>());
        }

        // the unit direction of the cosine to the axis, at the turn xi (in [0, 1)) around it
        [[nodiscard]] Float4 aroundAxis(const Float4& axis, const Float cosine, const Float xi) noexcept
        {
            const auto sine = vectorization::sqrt(max(One<Float>() - cosine * cosine, Zero<Float>()));
            Float4 sinPhi, cosPhi;
            sincos(Float4(xi) * (Two<Float4>() * Pi<Float4>()), sinPhi, cosPhi);
            const auto around = Float4(sine) * blend<false, true, false, false>(cosPhi, sinPhi);
            return blend<false, false, true, true>(around, zeroW(Float4(cosine))) * tangentFrame(axis);
        }

        // the seeds of the steps' choices between the medium's and the guide's sampling, after those of their
        // wavelengths, distances and directions
        constexpr ASizeT ChoiceSeeds = RandomWalkMedium::MaxBounces + RandomWalkMedium::MaxBounces;

        // the densities' ratio stays a number over hundreds of steps
        constexpr auto MaxRatio = static_cast<Float>(1e30);
    }

    RandomWalk::RandomWalk(
        const RandomWalkMedium& medium, const RandomWalkMedium& similar, const DwivediGuide& guide,
        const Float4& axis, const Float4& direction, const Kind kind, const Float farShare, const UInt_32 seed
    ) noexcept
        : medium(medium), similar(similar), guide(guide), axis(axis), direction(direction), kind(kind),
          ownShare(kind == Kind::Far ? farShare : kind == Kind::Near ? One<Float>() - farShare : One<Float>()),
          otherShare(kind == Kind::Unguided ? Zero<Float>() : One<Float>() - ownShare), seed(seed),
          bounce(Zero<ASizeT>()), roulette(RandomWalkMedium::RouletteBounces), carried(medium.entryThroughput), densityRatio(One<Float>()), picks(Zero<Float8>()),
          distance(Zero<Float>())
    {
    }

    const RandomWalkMedium& RandomWalk::mediumAt() const noexcept
    {
        return bounce > RandomWalkMedium::SimilarityBounces ? similar : medium;
    }

    Float8 RandomWalk::throughput() const noexcept
    {
        return carried / Float8(ownShare + otherShare * densityRatio);
    }

    bool RandomWalk::step(Float4& stepDirection, Float& stepDistance) noexcept
    {
        if (bounce >= RandomWalkMedium::MaxBounces)
        {
            return false;
        }
        if (bounce >= roulette)
        {
            // whatever the walk's kind: its weight against the other kind stays (the choice's other number)
            if (y(stepPoint(seed, ChoiceSeeds + bounce)) < Half<Float>())
            {
                return false;
            }
            carried = carried * Two<Float8>();
            roulette *= 4;
        }
        const auto current = throughput();
        if (!(x1(maxv(current)) > Cutoff))
        {
            return false;
        }
        const auto& at = mediumAt();
        // every step its own random numbers: a walk has as many dimensions as steps
        const auto xi = stepPoint(seed, bounce + bounce);
        const auto lane = at.pickLane(current, x(xi), picks);
        if (lane >= Float8::SIZE)
        {
            return false;
        }
        auto extinction = at.sigmaT[lane];
        sampling = Sampling::Medium;
        if (turns)
        {
            const auto turn = stepPoint(seed, bounce + bounce - One<ASizeT>());
            if (kind != Kind::Unguided && at.anisotropy == Zero<Float>())
            {
                sampling = Sampling::Guided;
                const auto intoDepth = kind == Kind::Far;
                const auto choice = x(stepPoint(seed, ChoiceSeeds + bounce));
                if (choice < (intoDepth ? FarGuidedShare : NearGuidedShare))
                {
                    const auto cosine = guide.sampleCosine(lane, x(turn));
                    direction = aroundAxis(intoDepth ? -axis : axis, cosine, y(turn));
                    extinction = guide.extinction(lane, cosine);
                }
                else
                {
                    direction = HenyeyGreensteinLobe(direction, Zero<Float>()).sample(turn);
                }
            }
            else
            {
                direction = HenyeyGreensteinLobe(direction, at.anisotropy).sample(turn);
            }
        }
        distance = -vectorization::log(max(One<Float>() - y(xi), std::numeric_limits<Float>::min())) / extinction;
        stepDirection = direction;
        stepDistance = distance;
        return true;
    }

    void RandomWalk::weigh(const Float ended, const bool scatters) noexcept
    {
        const auto& at = mediumAt();
        if (sampling == Sampling::Medium)
        {
            carried = carried * (scatters ? at.scatteringWeight(ended, picks) : at.boundaryWeight(ended, picks));
            return;
        }
        // the step's value, and its density by either kind of walk: the mean over the wavelengths' picks of the
        // medium's own and the guide's along that kind's axis, by the kind's shares
        const auto evenly = Float8(One<Float>() / (Two<Float>() * Two<Float>() * Pi<Float>()));
        const auto transmittance = exp(at.sigmaT * Float8(-ended)) * evenly;
        const auto value = scatters ? at.sigmaS * transmittance : transmittance;
        const auto unguided = scatters ? at.sigmaT * transmittance : transmittance;
        const auto cosine = dot3(direction, axis);
        const auto nearDensity = horizontalSum(
            picks * (unguided * Float8(One<Float>() - NearGuidedShare)
                     + guide.density(cosine, ended, scatters) * Float8(NearGuidedShare))
        );
        const auto farDensity = horizontalSum(
            picks * (unguided * Float8(One<Float>() - FarGuidedShare)
                     + guide.density(-cosine, ended, scatters) * Float8(FarGuidedShare))
        );
        const auto own = kind == Kind::Far ? farDensity : nearDensity;
        const auto other = kind == Kind::Far ? nearDensity : farDensity;
        if (!(own > Zero<Float>()))
        {
            carried = Zero<Float8>();
            return;
        }
        carried = value * carried / Float8(own);
        densityRatio = min(densityRatio * (other / own), MaxRatio);
    }

    void RandomWalk::scatter() noexcept
    {
        weigh(distance, true);
        ++bounce;
        turns = true;
    }

    void RandomWalk::cross(const Float crossed) noexcept
    {
        weigh(crossed, false);
        ++bounce;
        turns = false;
    }
}
