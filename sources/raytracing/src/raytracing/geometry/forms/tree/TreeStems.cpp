#include "raytracing/geometry/forms/tree/TreeStems.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/tree/lane_directions.h"
#include "raytracing/common/lane_random.h"

#include <shading/sampling.h>

namespace raytracer
{
    namespace
    {
        // The uses of a stem's random numbers (lane_random.h): two per ring for its wobble, one per fork
        constexpr UInt_32 WobbleUse = 0x100u;
        constexpr UInt_32 ForkUse = 0x10000u;
        // The number of a fork's stem among what grows on the stem it splits off
        constexpr UInt_32 ForkNumber = 0x40000000u;

        // How thick each of the two stems of a fork is by the one below it: their cross sections add up to a little
        // more than its own (r^n = r1^n + r2^n with n = 2.5, Runions et al. 2007)
        constexpr auto ForkThickness = static_cast<Float>(0.758);

        // The share of a trunk's length over which it flares, and by how much (Weber and Penn 1995)
        constexpr auto FlareReach = static_cast<Float>(0.125);

        [[nodiscard]] Float8 flared(const Float flare, const Float8& place) noexcept
        {
            const auto rise = max(One<Float8>() - place / Float8(FlareReach), Zero<Float8>());
            return One<Float8>()
                + Float8(flare / static_cast<Float>(99)) * (pow(Float8(static_cast<Float>(100)), rise) - One<Float8>());
        }

        [[nodiscard]] Float forkPlace(const StemHabit& habit, const UInt_32 fork) noexcept
        {
            return habit.firstFork + static_cast<Float>(fork) * habit.forkDistance;
        }
    }

    TreeStems::TreeStems(const ASizeT countIn, const UInt_32 segmentsIn, const UInt_32 sidesIn, const Float spacingIn)
        : count(countIn), stride((countIn + Float8::SIZE - One<ASizeT>()) / Float8::SIZE * Float8::SIZE),
          segments(segmentsIn), sides(sidesIn), spacing(spacingIn), shares(segmentsIn + One<UInt_32>()), seeds(stride),
          lengths(stride), vigors(stride), radii(stride), starts(stride), nextForks(stride)
    {
        for (auto ring = Zero<UInt_32>(); ring <= segments; ++ring)
        {
            const auto even = static_cast<Float>(ring) / static_cast<Float>(segments);
            shares[ring] = spacing == One<Float>() ? even : vectorization::pow(even, spacing);
        }
        // (pow of 1 may miss it)
        shares[segments] = One<Float>();
        const auto places = stride * shares.size();
        points.resize(places);
        directions.resize(places);
        uppers.resize(places);
        ringRadii.resize(places);
    }

    void TreeStems::begin(const ASizeT first, const StemStart& start) noexcept
    {
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            seeds[first + lane] = start.seeds[lane];
        }
        store(start.length, lengths.data() + first);
        store(start.vigor, vigors.data() + first);
        store(start.radius, radii.data() + first);
        points.set(first, start.point);
        directions.set(first, start.along);
        uppers.set(first, start.upper);
    }

    void TreeStems::grow(const ASizeT first, const StemHabit& habit) noexcept
    {
        const auto stemSeeds = UInt8_32(
            seeds[first], seeds[first + 1], seeds[first + 2], seeds[first + 3], seeds[first + 4], seeds[first + 5],
            seeds[first + 6], seeds[first + 7]
        );
        const auto length = Float8(lengths.data() + first);
        const auto start = Float8(starts.data() + first);
        const auto span = One<Float8>() - start;
        const auto forksFrom = Float8(nextForks.data() + first);
        auto point = points.at(first);
        auto direction = directions.at(first);
        auto upper = uppers.at(first);
        auto radius = Float8(radii.data() + first);
        // how far each of the stems turns in all
        const auto lean = habit.bend == Zero<Float>() ? Zero<Float8>() : atan2(
            Float8(habit.bend < Zero<Float>() ? NegativeOne<Float>() : One<Float>()) * direction.soaY,
            sqrt(max(One<Float8>() - sqr(direction.soaY), Zero<Float8>()))
        );
        const auto flare = [&habit](const Float8& place)
        {
            return habit.flare == Zero<Float>() ? One<Float8>() : flared(habit.flare, place);
        };
        store(radius * (One<Float8>() - start) * flare(start), ringRadii.data() + first);

        // what is left to turn at the rings between base and tip
        const auto inner = One<Float>() - shares[1];
        auto place = start;
        for (auto ring = One<UInt_32>(); ring <= segments; ++ring)
        {
            // the segment before the ring
            const auto step = shares[ring] - shares[ring - One<UInt_32>()];
            point += direction * (length * span * Float8(step));
            const auto placeBefore = place;
            place = start + span * Float8(shares[ring]);
            const auto at = static_cast<ASizeT>(ring) * stride + first;
            points.set(at, point);
            store(radius * (One<Float8>() - place) * flare(place), ringRadii.data() + at);
            if (ring == segments)
            {
                directions.set(at, direction);
                uppers.set(at, upper);
                break;
            }

            // the direction of the segment after it
            const auto turn = (shares[ring + One<UInt_32>()] - shares[ring]) / inner;
            const auto before = direction;
            if (habit.bend != Zero<Float>())
            {
                const auto towards = Float3x8(
                    Zero<Float8>(), Float8(habit.bend < Zero<Float>() ? NegativeOne<Float>() : One<Float>()),
                    Zero<Float8>()
                );
                Float8 sines;
                Float8 cosines;
                sincos(Float8(std::abs(habit.bend) * turn) * lean, sines, cosines);
                direction = normalize(direction * cosines + across(towards, direction, Zero<Float3x8>()) * sines);
            }
            if (habit.wobble != Zero<Float>())
            {
                const auto far = Float8(habit.wobble * vectorization::sqrt(turn));
                const auto use = WobbleUse + Two<UInt_32>() * ring;
                direction = normalize(
                    direction + upper * (far * laneVariation(stemSeeds, use))
                    + cross(direction, upper) * (far * laneVariation(stemSeeds, use + One<UInt_32>()))
                );
            }
            for (auto fork = Zero<UInt_32>(); fork < habit.forks; ++fork)
            {
                const auto where = Float8(forkPlace(habit, fork));
                const auto here = (place >= where) & (forksFrom <= Float8(static_cast<Float>(fork)));
                const auto forks = ring == One<UInt_32>() ? here : here & (placeBefore < where);
                if (!anyTrue(forks))
                {
                    continue;
                }
                Float8 sines;
                Float8 cosines;
                sincos(Float8(Two<Float>() * Pi<Float>()) * laneRandom(stemSeeds, ForkUse + fork), sines, cosines);
                const auto side = upper * cosines + cross(direction, upper) * sines;
                const auto turned = normalize(
                    direction * Float8(vectorization::cos(habit.forkAngle))
                    + across(side, direction, side) * Float8(vectorization::sin(habit.forkAngle))
                );
                direction = select(forks, turned, direction);
                radius = select(forks, radius * Float8(ForkThickness), radius);
            }
            upper = across(upper, direction, upper);
            // halfway between the two segments
            const auto middle = normalize(before + direction);
            directions.set(at, middle);
            uppers.set(at, across(upper, middle, upper));
        }
    }

    void TreeStems::beginFork(
        const ASizeT stem, const ASizeT from, const UInt_32 fork, const StemHabit& habit
    ) noexcept
    {
        const auto start = starts[from];
        const auto where = forkPlace(habit, fork);
        // the ring where the other one turned (grow)
        auto ring = One<UInt_32>();
        while (ring + One<UInt_32>() < segments && !(start + (One<Float>() - start) * shares[ring] >= where))
        {
            ++ring;
        }
        const auto at = static_cast<ASizeT>(ring) * stride + from;
        const auto point = points.one(at);
        const auto direction = normalize3(point - points.one(at - stride));
        const auto beside = uppers.one(at - stride);
        const auto upper = normalize3(beside - direction * Float4(dot3(beside, direction)));
        const auto seed = seeds[from];
        const auto angle =
            Two<Float>() * Pi<Float>() * laneRandom(UInt8_32(seed), ForkUse + fork)[Zero<ASizeT>()];
        const auto side = upper * Float4(vectorization::cos(angle))
            + cross3(direction, upper) * Float4(vectorization::sin(angle));
        const auto turned = normalize3(
            direction * Float4(vectorization::cos(habit.forkAngle)) - side * Float4(vectorization::sin(habit.forkAngle))
        );
        points.setOne(stem, point);
        directions.setOne(stem, turned);
        uppers.setOne(stem, normalize3(upper - turned * Float4(dot3(upper, turned))));
        seeds[stem] = shading::deriveSeed(~seed, ForkNumber + fork);
        lengths[stem] = lengths[from];
        vigors[stem] = vigors[from];
        starts[stem] = start + (One<Float>() - start) * shares[ring];
        nextForks[stem] = static_cast<Float>(fork + One<UInt_32>());
        // the radius that the other one's here would have come from at the base
        const auto flare = habit.flare == Zero<Float>() ? One<Float>() : x1(flared(habit.flare, Float8(starts[stem])));
        radii[stem] = ringRadii[at] / (flare * (One<Float>() - starts[stem])) * ForkThickness;
    }

    ASizeT TreeStems::getCount() const noexcept { return count; }
    ASizeT TreeStems::getStride() const noexcept { return stride; }
    UInt_32 TreeStems::getSegments() const noexcept { return segments; }
    UInt_32 TreeStems::getSides() const noexcept { return sides; }
    Float TreeStems::getSpacing() const noexcept { return spacing; }
    const TreeStems::Values& TreeStems::getShares() const noexcept { return shares; }
    const std::vector<UInt_32>& TreeStems::getSeeds() const noexcept { return seeds; }
    const TreeStems::Values& TreeStems::getLengths() const noexcept { return lengths; }
    const TreeStems::Values& TreeStems::getVigors() const noexcept { return vigors; }
    const TreeStems::Values& TreeStems::getRadii() const noexcept { return radii; }
    const TreeStems::Values& TreeStems::getStarts() const noexcept { return starts; }
    const LaneVectors& TreeStems::getPoints() const noexcept { return points; }
    const LaneVectors& TreeStems::getDirections() const noexcept { return directions; }
    const LaneVectors& TreeStems::getUppers() const noexcept { return uppers; }
    const TreeStems::Values& TreeStems::getRingRadii() const noexcept { return ringRadii; }
}
