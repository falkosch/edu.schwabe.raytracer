#include "raytracing/geometry/forms/tree/damage_tree.h"
#include "../../../../stdafx.h"

#include "raytracing/common/lane_random.h"
#include "raytracing/geometry/forms/landscape/PitProfile.h"
#include "raytracing/geometry/forms/tree/FallMotions.h"
#include "raytracing/geometry/forms/tree/RingSpan.h"
#include "raytracing/geometry/forms/tree/grow_brackets.h"
#include "raytracing/geometry/forms/tree/root_plate.h"

#include <shading/sampling.h>

#include <algorithm>
#include <bit>
#include <vector>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = Float8::SIZE;
        constexpr auto None = TreeCarriers::None;

        // The uses of a part's random numbers
        constexpr UInt_32 WhenUse = 0x1u;
        constexpr UInt_32 StubUse = 0x2u;
        constexpr UInt_32 EndUse = 0x3u;
        constexpr UInt_32 GoneUse = 0x4u;
        constexpr UInt_32 TornUse = 0x5u;
        constexpr UInt_32 TornAtUse = 0x6u;
        constexpr UInt_32 ShadeUse = 0x7u;
        constexpr UInt_32 BreakUse = 0x8u;
        constexpr UInt_32 SecondBreakUse = 0x9u;
        constexpr UInt_32 HangUse = 0xau;
        constexpr UInt_32 DriedUse = 0xbu;
        // The leaves' seed among what the damage's gives
        constexpr UInt_32 LeavesUse = 0x10u;

        // The stages by the lost density (Peytavie et al. 2024, their table 2: its shares of what is left are 0.9, 0.7,
        // 0.5 and 0.3): what is gone at the end of each. The leaves wither before they fall
        constexpr auto Withered = static_cast<Float>(0.002);
        constexpr auto LeavesFrom = static_cast<Float>(0.03);
        constexpr auto LeavesGone = static_cast<Float>(0.1);
        constexpr auto TwigsGone = static_cast<Float>(0.3);
        constexpr auto BranchesGone = static_cast<Float>(0.5);
        constexpr auto TrunkGone = static_cast<Float>(0.7);

        // How far the highest and the lowest of the branches that dried out have rotted, and how much that differs
        constexpr auto DriedFirst = static_cast<Float>(0.4);
        constexpr auto DriedLast = static_cast<Float>(0.02);
        constexpr auto DriedVariation = static_cast<Float>(0.08);

        // How much of the branches that hit the ground break
        constexpr auto TornByFall = static_cast<Float>(0.4);

        // How high a crown lies on its branches, by their length, and from where on along what fell
        constexpr auto Held = static_cast<Float>(0.2);
        constexpr auto HeldFrom = static_cast<Float>(0.3);

        // How high a stump is at most, in units of the trunk's radius (a trunk of 15 cm: 1.5 m)
        constexpr auto StumpHeight = static_cast<Float>(10);

        [[nodiscard]] Float randomOf(const UInt_32 seed, const UInt_32 use) noexcept
        {
            constexpr UInt_32 DroppedBits = 8;
            constexpr auto PerStep = static_cast<Float>(1.0 / 16777216.0);
            return static_cast<Float>(shading::deriveSeed(seed, use) >> DroppedBits) * PerStep;
        }

        // How far a value is between two others
        [[nodiscard]] Float progress(const Float value, const Float from, const Float to) noexcept
        {
            return clamp((value - from) / (to - from), Zero<Float>(), One<Float>());
        }

        // Between two values at random
        [[nodiscard]] Float between(const Float from, const Float to, const UInt_32 seed, const UInt_32 use) noexcept
        {
            return mix(from, to, randomOf(seed, use));
        }

        [[nodiscard]] Float4 pointAt(const TreeStems& stems, const ASizeT stem, const Float place) noexcept
        {
            const auto start = stems.getStarts()[stem];
            const auto along = clamp((place - start) / (One<Float>() - start), Zero<Float>(), One<Float>());
            const auto [low, high, within, lowNumber] = RingSpan(stems, Int8(static_cast<Int>(stem)), Float8(along));
            return mix(
                stems.getPoints().one(static_cast<ASizeT>(low[Zero<ASizeT>()])),
                stems.getPoints().one(static_cast<ASizeT>(high[Zero<ASizeT>()])), Float4(x1(within))
            );
        }

        [[nodiscard]] Float radiusAt(const TreeStems& stems, const ASizeT stem, const Float place) noexcept
        {
            const auto start = stems.getStarts()[stem];
            const auto along = clamp((place - start) / (One<Float>() - start), Zero<Float>(), One<Float>());
            const auto [low, high, within, lowNumber] = RingSpan(stems, Int8(static_cast<Int>(stem)), Float8(along));
            return mix(
                stems.getRingRadii()[static_cast<ASizeT>(low[Zero<ASizeT>()])],
                stems.getRingRadii()[static_cast<ASizeT>(high[Zero<ASizeT>()])], x1(within)
            );
        }

        // What is left of a level's stems: a piece from each one's base and, of a trunk that broke, one above it
        struct Pieces
        {
            using Numbers = std::vector<Int, AlignedAllocator<Int, YMM_ALIGNMENT>>;

            std::vector<StemPart> kept;
            // Per stem: its pieces' numbers among those kept, or None, where the first one ends and the second one
            // begins, and how far the stem has rotted
            Numbers lower;
            Numbers upper;
            TreeStems::Values ends;
            TreeStems::Values begins;
            TreeStems::Values decays;

            explicit Pieces(const TreeStems& stems)
                : lower(stems.getStride(), None), upper(stems.getStride(), None), ends(stems.getStride()),
                  begins(stems.getStride()), decays(stems.getStride())
            {
                kept.reserve(stems.getCount());
            }

            // The piece on which something stands, or None
            [[nodiscard]] Int at(const ASizeT stem, const Float place) const noexcept
            {
                return place <= ends[stem] ? lower[stem] : place > begins[stem] ? upper[stem] : None;
            }

            void keepLower(const ASizeT stem, const Float from, const Float to, const Int motion)
            {
                ends[stem] = to;
                if (to > from)
                {
                    lower[stem] = static_cast<Int>(kept.size());
                    kept.push_back({static_cast<Int>(stem), from, to, motion});
                }
            }

            void keepUpper(const ASizeT stem, const Float from, const Int motion)
            {
                begins[stem] = from;
                upper[stem] = static_cast<Int>(kept.size());
                kept.push_back({static_cast<Int>(stem), from, One<Float>(), motion});
            }
        };

        // A trunk or a part of one that falls by a motion of its own
        struct Falling
        {
            ASizeT stem;
            Float from;
        };

        // Up to where a dead trunk still stands
        [[nodiscard]] Float standingShare(
            const Float decay, const UInt_32 seed, const Float length, const Float radius
        ) noexcept
        {
            const auto middle = Half<Float>() * (BranchesGone + TrunkGone);
            auto share = One<Float>();
            if (decay >= between(BranchesGone, middle, seed, BreakUse))
            {
                share = mix(static_cast<Float>(0.35), static_cast<Float>(0.8), randomOf(seed, BreakUse + StubUse));
            }
            if (decay >= between(middle, TrunkGone, seed, SecondBreakUse))
            {
                share *= mix(
                    static_cast<Float>(0.35), static_cast<Float>(0.65), randomOf(seed, SecondBreakUse + StubUse)
                );
            }
            if (decay >= TrunkGone)
            {
                // a stump rots down
                const auto stump = StumpHeight * radius / length
                    * mix(One<Float>(), static_cast<Float>(0.15), progress(decay, TrunkGone, One<Float>()));
                share = min(share, stump);
            }
            return share;
        }

        [[nodiscard]] Pieces trunkPieces(
            const TreeStems& trunks, const TreeCarriers& carriers, const TreeDamage& damage,
            std::vector<Falling>& fallingOut
        )
        {
            Pieces pieces(trunks);
            const auto snapped = damage.fall == TreeFall::Snapped;
            const auto breakAt = clamp(damage.breakHeight, Zero<Float>(), One<Float>());
            for (auto stem = Zero<ASizeT>(); stem < trunks.getCount(); ++stem)
            {
                const auto start = trunks.getStarts()[stem];
                pieces.decays[stem] = damage.decay;
                auto motion = Zero<Int>();
                if (const auto carrier = carriers.stems[stem]; carrier != None)
                {
                    const auto on = pieces.at(static_cast<ASizeT>(carrier), carriers.places[stem]);
                    if (on == None)
                    {
                        continue;
                    }
                    motion = pieces.kept[static_cast<ASizeT>(on)].motion;
                }
                if (damage.fall == TreeFall::Uprooted)
                {
                    if (fallingOut.empty())
                    {
                        fallingOut.push_back({stem, Zero<Float>()});
                    }
                    pieces.keepLower(stem, start, One<Float>(), One<Int>());
                    continue;
                }
                if (motion != Zero<Int>())
                {
                    // on what broke off
                    pieces.keepLower(stem, start, One<Float>(), motion);
                    continue;
                }
                const auto standing = standingShare(
                    damage.decay, shading::deriveSeed(damage.seed, trunks.getSeeds()[Zero<ASizeT>()]),
                    trunks.getLengths()[stem], trunks.getRadii()[stem]
                );
                if (!snapped)
                {
                    pieces.keepLower(stem, start, standing, motion);
                    continue;
                }
                pieces.keepLower(stem, start, min(standing, breakAt), motion);
                if (breakAt < One<Float>())
                {
                    fallingOut.push_back({stem, breakAt});
                    pieces.keepUpper(stem, max(breakAt, start), static_cast<Int>(fallingOut.size()));
                }
            }
            return pieces;
        }

        // Up to where a branch right on the trunk is left, by how far it has rotted
        [[nodiscard]] Float branchShare(
            const Float decay, const Float torn, const UInt_32 seed, const Float length, const Float trunkRadius
        ) noexcept
        {
            if (decay >= between(BranchesGone, TrunkGone, seed, GoneUse))
            {
                return Zero<Float>();
            }
            // its thin end breaks off with the twigs
            auto share = One<Float>()
                - static_cast<Float>(0.6) * progress(decay, LeavesGone, TwigsGone) * randomOf(seed, EndUse);
            const auto radii = mix(static_cast<Float>(1.3), static_cast<Float>(5), sqr(randomOf(seed, StubUse)));
            const auto stub = min(trunkRadius * radii / length, Half<Float>());
            if (decay >= between(TwigsGone, BranchesGone, seed, WhenUse))
            {
                share = stub;
            }
            if (randomOf(seed, TornUse) < torn)
            {
                share = min(share, max(stub, static_cast<Float>(0.7) * sqr(randomOf(seed, TornAtUse))));
            }
            return share;
        }

        // How far each of the trunks' branches has rotted since the crown's top dried out: those that carry the share
        // of the leaves above, by the squares of their lengths, 0 for the others
        [[nodiscard]] TreeStems::Values driedDecays(const TreeSkeleton& grown, const TreeDamage& damage)
        {
            if (grown.levels.size() < Two<ASizeT>())
            {
                return {};
            }
            const auto& stems = grown.levels[1];
            const auto& places = grown.carriers[1].places;
            TreeStems::Values decays(stems.getStride());
            std::vector<ASizeT> living;
            auto leaves = Zero<Float>();
            for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
            {
                if (places[stem] >= damage.shaded)
                {
                    living.push_back(stem);
                    leaves += sqr(stems.getLengths()[stem]);
                }
            }
            std::ranges::stable_sort(living, std::ranges::greater{}, [&](const ASizeT stem) { return places[stem]; });
            const auto dry = min(damage.dried, One<Float>()) * leaves;
            auto above = Zero<Float>();
            for (const auto stem : living)
            {
                const auto own = sqr(stems.getLengths()[stem]);
                if (!(above + Half<Float>() * own < dry))
                {
                    break;
                }
                const auto seed = shading::deriveSeed(damage.seed, stems.getSeeds()[stem]);
                decays[stem] = max(
                    mix(DriedFirst, DriedLast, above / dry)
                    + DriedVariation * (Two<Float>() * randomOf(seed, DriedUse) - One<Float>()), DriedLast
                );
                above += own;
            }
            return decays;
        }

        // dried: the trunks' branches' driedDecays
        [[nodiscard]] Pieces branchPieces(
            const TreeSkeleton& grown, const ASizeT level, const Pieces& on, const TreeDamage& damage,
            const TreeStems::Values& dried
        )
        {
            const auto& stems = grown.levels[level];
            const auto& carriers = grown.carriers[level];
            const auto last = grown.levels.size() - One<ASizeT>();
            const auto onTrunk = level == One<ASizeT>();
            // the thinnest go first
            const auto perLevel = (TwigsGone - LeavesGone)
                / static_cast<Float>(max(last, Two<ASizeT>()) - One<ASizeT>());
            const auto goneFrom = LeavesGone + perLevel * static_cast<Float>(last - level);
            Pieces pieces(stems);
            for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
            {
                const auto carrier = static_cast<ASizeT>(carriers.stems[stem]);
                const auto place = carriers.places[stem];
                const auto piece = on.at(carrier, place);
                if (piece == None)
                {
                    continue;
                }
                const auto seed = shading::deriveSeed(damage.seed, stems.getSeeds()[stem]);
                const auto motion = on.kept[static_cast<ASizeT>(piece)].motion;
                auto decay = on.decays[carrier];
                auto share = One<Float>();
                if (onTrunk)
                {
                    if (place < damage.shaded)
                    {
                        const auto died = mix(
                            LeavesGone, TrunkGone, One<Float>() - place / damage.shaded
                        ) + static_cast<Float>(0.15) * (Two<Float>() * randomOf(seed, ShadeUse) - One<Float>());
                        decay = max(decay, max(died, LeavesGone));
                    }
                    decay = max(decay, dried[stem]);
                    const auto torn = motion == Zero<Int>() ? damage.tornBranches
                                                            : max(damage.tornBranches, TornByFall);
                    share = branchShare(
                        decay, torn, seed, stems.getLengths()[stem],
                        radiusAt(grown.levels[level - One<ASizeT>()], carrier, place)
                    );
                }
                else if (decay >= between(goneFrom, goneFrom + perLevel, seed, WhenUse))
                {
                    share = Zero<Float>();
                }
                pieces.decays[stem] = decay;
                pieces.keepLower(stem, Zero<Float>(), share, motion);
            }
            return pieces;
        }

        // How far what falls turns so that it lies with its foot where it broke or beside the stump and its tip on the
        // ground, held up by its branches
        void addFalls(
            const TreeSkeleton& grown, const std::vector<Pieces>& pieces, const std::vector<Falling>& falling,
            const TreeDamage& damage, FallMotions& motionsOut
        )
        {
            const auto& trunks = grown.levels.front();
            const auto slope = damage.groundSlope * Pi<Float>() / static_cast<Float>(180);
            const auto rise = vectorization::sin(slope) / vectorization::cos(slope);
            for (auto index = Zero<ASizeT>(); index < falling.size(); ++index)
            {
                const auto [stem, from] = falling[index];
                const auto foot = motionsOut.inFall(pointAt(trunks, stem, from));
                const auto chord = motionsOut.inFall(pointAt(trunks, stem, One<Float>())) - foot;
                const auto length = length3(chord);
                const auto radius = radiusAt(trunks, stem, from);
                const auto uprooted = damage.fall == TreeFall::Uprooted;
                // where the foot ends up
                Float2 pivot;
                Float2 offset(Zero<Float2>());
                Float height;
                if (uprooted)
                {
                    const auto hinge = PitProfile::Hinge * damage.rootRadius;
                    pivot = Float2(hinge, Zero<Float>());
                    height = hinge;
                }
                else
                {
                    pivot = Float2(x(foot), y(foot));
                    height = y(foot) - rise * x(foot);
                    const auto seed = shading::deriveSeed(damage.seed, trunks.getSeeds()[stem]);
                    // the last fibres hold it for some years, if they hold at all
                    const auto hangs = length > static_cast<Float>(1.3) * height
                        && damage.decay < between(Zero<Float>(), TwigsGone, seed, HangUse);
                    if (!hangs)
                    {
                        // beside its stump
                        const auto away = x(foot) + Two<Float>() * trunks.getRingRadii()[stem]
                            + static_cast<Float>(0.1) * height;
                        height = radius * (One<Float>() - damage.decay);
                        offset = Float2(away, rise * away + height) - pivot;
                    }
                }

                // what the branches hold up, least at the foot
                auto tip = Zero<Float>();
                if (pieces.size() > One<ASizeT>())
                {
                    const auto& branches = pieces[1];
                    const auto& carriers = grown.carriers[1];
                    for (const auto& branch : branches.kept)
                    {
                        const auto number = static_cast<ASizeT>(branch.stem);
                        const auto share = (carriers.places[number] - from) / (One<Float>() - from);
                        if (static_cast<ASizeT>(carriers.stems[number]) == stem && share > HeldFrom)
                        {
                            const auto held = Held * branch.to * grown.levels[1].getLengths()[number];
                            tip = max(tip, height + (held - height) / share);
                        }
                    }
                }
                tip = min(tip, static_cast<Float>(0.2) * length);
                const auto cosine = clamp(
                    vectorization::cos(slope) * (tip - height) / length, NegativeOne<Float>(), One<Float>()
                );
                const auto way = vectorization::acos(cosine) - slope;
                // (it hasn't grown straight up)
                const auto grownWay = vectorization::atan2(y(chord), x(chord));
                motionsOut.add((way - grownWay) * static_cast<Float>(180) / Pi<Float>(), pivot, offset);
            }
        }

        // The leaves that are left on the pieces of what carries them, the withered ones last
        void keepLeaves(
            const TreeSkeleton& grown, const Pieces& on, const TreeDamage& damage, const FallMotions& motions,
            TreeSkeleton& left
        )
        {
            Pieces::Numbers pieceMotions(on.kept.size() + One<ASizeT>());
            for (auto piece = Zero<ASizeT>(); piece < on.kept.size(); ++piece)
            {
                pieceMotions[piece] = on.kept[piece].motion;
            }
            const auto seed = shading::deriveSeed(damage.seed, LeavesUse);
            const auto places = (grown.leafCount + Lanes - One<ASizeT>()) / Lanes * Lanes;
            struct Left
            {
                Pieces::Numbers kept;
                Pieces::Numbers fallen;
                Pieces::Numbers carriers;
            };
            Left living;
            Left withered;
            for (auto* const numbers : {&living.kept, &living.fallen, &living.carriers})
            {
                numbers->reserve(places);
            }
            for (auto first = Zero<ASizeT>(); first < grown.leafCount; first += Lanes)
            {
                const auto stem = Int8(grown.leafCarriers.stems.data() + first);
                const auto place = Float8(grown.leafCarriers.places.data() + first);
                // (None has all bits set)
                const auto below = place <= gather(on.ends.data(), stem);
                const auto above = place > gather(on.begins.data(), stem);
                const auto piece = (below & gather(on.lower.data(), stem))
                    | (~below & (gather(on.upper.data(), stem) | ~above));
                const auto falls = Float8(LeavesFrom) + Float8(LeavesGone - LeavesFrom)
                    * laneRandom(shading::deriveSeeds(seed, static_cast<UInt_32>(first)), WhenUse);
                const auto decays = gather(on.decays.data(), stem);
                const auto stays = (piece > Int8(None)) & (decays < falls);
                auto bits = static_cast<UInt_32>(isNegative(stays));
                const auto dead = static_cast<UInt_32>(isNegative(decays > Float8(Withered)));
                if (grown.leafCount - first < Lanes)
                {
                    bits &= (One<UInt_32>() << (grown.leafCount - first)) - One<UInt_32>();
                }
                for (; bits != Zero<UInt_32>(); bits &= bits - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(bits));
                    auto& [kept, fallen, carriers] = (dead >> lane & One<UInt_32>()) != Zero<UInt_32>() ? withered
                                                                                                       : living;
                    kept.push_back(static_cast<Int>(first + lane));
                    carriers.push_back(piece[lane]);
                    fallen.push_back(pieceMotions[static_cast<ASizeT>(piece[lane])]);
                }
            }
            left.deadLeafCount = withered.kept.size();
            auto& [kept, fallen, carriers] = living;
            kept.insert(kept.end(), withered.kept.begin(), withered.kept.end());
            fallen.insert(fallen.end(), withered.fallen.begin(), withered.fallen.end());
            carriers.insert(carriers.end(), withered.carriers.begin(), withered.carriers.end());
            left.leafCount = kept.size();
            const auto padded = (kept.size() + Lanes - One<ASizeT>()) / Lanes * Lanes;
            left.leafPoints.resize(padded);
            left.leafDirections.resize(padded);
            left.leafNormals.resize(padded);
            left.leafSizes.resize(padded);
            left.leafCarriers.resize(padded);
            if (kept.empty())
            {
                return;
            }
            std::ranges::copy(carriers, left.leafCarriers.stems.begin());
            kept.resize(padded, kept.back());
            fallen.resize(padded, fallen.back());
            for (auto first = Zero<ASizeT>(); first < padded; first += Lanes)
            {
                const auto from = Int8(kept.data() + first);
                const auto motion = Int8(fallen.data() + first);
                left.leafPoints.set(first, motions.moved(motion, grown.leafPoints.gathered(from)));
                left.leafDirections.set(first, motions.turned(motion, grown.leafDirections.gathered(from)));
                left.leafNormals.set(first, motions.turned(motion, grown.leafNormals.gathered(from)));
                store(gather(grown.leafSizes.data(), from), left.leafSizes.data() + first);
                store(
                    gather(grown.leafCarriers.places.data(), from), left.leafCarriers.places.data() + first
                );
            }
        }
    }

    TreeSkeleton damageTree(const TreeSkeleton& grown, const TreeDamage& damage)
    {
        if (damage.isNone())
        {
            return grown;
        }
        std::vector<Falling> falling;
        std::vector<Pieces> pieces;
        pieces.reserve(grown.levels.size());
        pieces.push_back(trunkPieces(grown.levels.front(), grown.carriers.front(), damage, falling));
        const auto dried = driedDecays(grown, damage);
        for (auto level = One<ASizeT>(); level < grown.levels.size(); ++level)
        {
            pieces.push_back(branchPieces(grown, level, pieces.back(), damage, dried));
        }
        FallMotions motions(damage.direction);
        addFalls(grown, pieces, falling, damage, motions);

        TreeSkeleton left;
        left.limited = grown.limited;
        left.weathered = progress(damage.decay, Zero<Float>(), LeavesGone);
        for (auto level = Zero<ASizeT>(); level < grown.levels.size(); ++level)
        {
            const auto& kept = pieces[level].kept;
            left.levels.push_back(grown.levels[level].parts(kept, motions));
            // what they stand on, by its new number
            auto& carriers = left.carriers.emplace_back();
            carriers.resize(left.levels.back().getStride());
            const auto& before = grown.carriers[level];
            for (auto piece = Zero<ASizeT>(); piece < kept.size(); ++piece)
            {
                const auto stem = static_cast<ASizeT>(kept[piece].stem);
                if (before.stems[stem] != None && !(kept[piece].from > grown.levels[level].getStarts()[stem]))
                {
                    const auto& on = pieces[level == Zero<ASizeT>() ? level : level - One<ASizeT>()];
                    carriers.stems[piece] = on.at(static_cast<ASizeT>(before.stems[stem]), before.places[stem]);
                    carriers.places[piece] = before.places[stem];
                }
            }
        }
        keepLeaves(grown, pieces.back(), damage, motions, left);
        if (damage.fall == TreeFall::Uprooted)
        {
            addRootPlate(grown.levels.front(), damage, motions, left);
        }
        left.brackets = growBrackets(left.levels.front(), damage);
        return left;
    }
}
