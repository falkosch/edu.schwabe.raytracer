#include "raytracing/shading/caustics/CausticPhotonTree.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

#include <shading.h>

#include <algorithm>
#include <bit>
#include <limits>
#include <numeric>
#include <span>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // How much farther a photon counts for its height above the surface around the point than for its distance
        // along it, squared: a disc's half height is a quarter of its radius, so that it lights what bends a little and
        // not what lies above or beyond an edge
        constexpr auto HeightWeight = static_cast<Float>(15);
        // 1 less a disc's squared height per its squared radius
        constexpr auto HeightShare = static_cast<Float>(15.0 / 16.0);

        // The least cosine between the normals of the photon's surface and the point's
        const auto LeastAgreement = Half<Float>();

        // The least cosine at which a photon counts as arriving, and how much more light a bent normal may give it
        constexpr auto LeastCosine = static_cast<Float>(0.05);
        constexpr auto MostTurned = static_cast<Float>(4);

        // The buckets of the squared distances of a block's neighbours
        constexpr ASizeT Buckets = 64;

        // How much the density of more photons may differ from the neighbours' per these' own spread, the reciprocal
        // root of their number, where a disc grows
        constexpr auto MostSpread = static_cast<Float>(2.5);

        // The seed of the photon that stands for some (step)
        constexpr UInt_32 StepSeed = 0xcc00u;

        // The blocks in a row whose discs' radii tell the next one's
        constexpr ASizeT BlocksPerRun = 16;

        // The traversal's nodes still to visit: at most seven per level, and eight levels hold 2^27 photons
        constexpr ASizeT StackSize = 64;

        // The eight numbers of the wavelengths, each the sum of a vector's lanes
        [[nodiscard]] spectral::SpectralVector
        sumsOf(const std::array<Float8, spectral::SPECTRAL_SAMPLES>& rows) noexcept
        {
            const auto sumsOfFour = [&rows](const ASizeT first)
            {
                const auto half = [&rows](const ASizeT row) { return lowerHalf(rows[row]) + upperHalf(rows[row]); };
                const auto lanes = transpose(MFloat4x4(half(first), half(first + 1), half(first + 2), half(first + 3)));
                return lanes.row0 + lanes.row1 + lanes.row2 + lanes.row3;
            };
            return spectral::SpectralVector(sumsOfFour(0), sumsOfFour(4));
        }

        // The photons' light at the point's wavelengths. It is summed per light and photon wavelength, eight photons at
        // a time, that which is the point's own and that which goes to the wavelength above and below apart, and takes
        // the light's emittance at the end: a third of the time of a spectrum per photon
        class LightSums
        {
        public:
            explicit LightSums(const SpectralContext& context) noexcept : context(context)
            {
            }

            // A block's photons of the light: how much of their fluxes, by photon wavelength, is the point's
            void add(
                const ASizeT light, const std::array<Float8, spectral::SPECTRAL_SAMPLES>& fluxes, const Float8& own,
                const Float8& above, const Float8& below
            ) noexcept
            {
                // its own place, or the other one where another light has that and this one doesn't yet
                auto slot = light % Slots;
                static_assert(Slots == 2);
                if (const auto other = Slots - One<ASizeT>() - slot; lights[slot] != light
                    && (lights[other] == light || (lights[slot] != NoLight && lights[other] == NoLight)))
                {
                    slot = other;
                }
                auto& sums = slots[slot];
                if (lights[slot] != light)
                {
                    take(slot);
                    lights[slot] = light;
                    sums = Sums();
                }
                for (auto i = Zero<ASizeT>(); i < spectral::SPECTRAL_SAMPLES; ++i)
                {
                    sums.own[i] = multiplyAdd(fluxes[i], own, sums.own[i]);
                    sums.above[i] = multiplyAdd(fluxes[i], above, sums.above[i]);
                    sums.below[i] = multiplyAdd(fluxes[i], below, sums.below[i]);
                }
            }

            [[nodiscard]] const spectral::SpectralVector& total() noexcept
            {
                for (auto slot = Zero<ASizeT>(); slot < Slots; ++slot)
                {
                    take(slot);
                }
                return sum;
            }

        private:
            // Lights whose sums are open at once
            static constexpr ASizeT Slots = 2;
            static constexpr auto NoLight = std::numeric_limits<ASizeT>::max();

            struct Sums
            {
                std::array<Float8, spectral::SPECTRAL_SAMPLES> own{};
                std::array<Float8, spectral::SPECTRAL_SAMPLES> above{};
                std::array<Float8, spectral::SPECTRAL_SAMPLES> below{};
            };

            const SpectralContext& context;
            std::array<ASizeT, Slots> lights{NoLight, NoLight};
            std::array<Sums, Slots> slots;
            spectral::SpectralVector sum{Zero<spectral::SpectralVector>()};

            void take(const ASizeT slot) noexcept
            {
                if (lights[slot] == NoLight)
                {
                    return;
                }
                // each wavelength of the point from the photons' beside it; the last ones that way are their own
                // neighbours, as spectral::shiftWavelengths takes them
                constexpr auto Last = spectral::SPECTRAL_SAMPLES - 1;
                const auto& [own, above, below] = slots[slot];
                std::array<Float8, spectral::SPECTRAL_SAMPLES> rows;
                for (auto i = Zero<ASizeT>(); i <= Last; ++i)
                {
                    rows[i] = own[i] + above[i < Last ? i + 1 : Last] + below[i > 0 ? i - 1 : 0];
                }
                sum += sumsOf(rows) * context.lightEmittance[lights[slot]].data;
                lights[slot] = NoLight;
            }
        };

        [[nodiscard]] UInt_32 lanesOf(const Float8::VectorBoolType& mask) noexcept
        {
            constexpr UInt_32 AllLanes = 0xffu;
            return static_cast<UInt_32>(isNegative(mask)) & AllLanes;
        }

        // The squared distances between the points and the boxes
        [[nodiscard]] Float8
        squaredDistance(const Float3x8& points, const Float3x8& minimum, const Float3x8& maximum) noexcept
        {
            const auto outside = [](const Float8& p, const Float8& from, const Float8& to)
            {
                return max(max(from - p, p - to), Zero<Float8>());
            };
            const auto dx = outside(points.soaX, minimum.soaX, maximum.soaX);
            const auto dy = outside(points.soaY, minimum.soaY, maximum.soaY);
            const auto dz = outside(points.soaZ, minimum.soaZ, maximum.soaZ);
            return dx * dx + dy * dy + dz * dz;
        }

        // The photons' places in an order in which each node's photons lie side by side: halved along the longest axis
        // of their box, the lower half as many whole blocks as a power of two, again and again. Each vector a position
        // and, in w, the photon's number
        void halveBySpace(
            std::vector<Float4, AlignedAllocator<Float4>>& places, const CausticPhotonTree::Cancelled& cancelled
        )
        {
            struct Range
            {
                ASizeT begin;
                ASizeT end;
            };
            auto ranges = std::vector{Range{Zero<ASizeT>(), places.size()}};
            while (!ranges.empty())
            {
                auto halves = std::vector<Range>(ranges.size() * 2);
#pragma omp parallel for schedule(dynamic, 1)
                for (int i = 0; i < static_cast<int>(ranges.size()); ++i)
                {
                    const auto [begin, end] = ranges[static_cast<ASizeT>(i)];
                    const auto blockCount = (end - begin + Lanes - One<ASizeT>()) / Lanes;
                    if (blockCount <= One<ASizeT>() || cancelled())
                    {
                        continue;
                    }
                    auto minimum = places[begin];
                    auto maximum = places[begin];
                    for (auto place = begin; place < end; ++place)
                    {
                        minimum = min(minimum, places[place]);
                        maximum = max(maximum, places[place]);
                    }
                    const auto extent = maximum - minimum;
                    const auto axis = x(extent) >= y(extent) && x(extent) >= z(extent) ? VectorIndices::X
                        : y(extent) >= z(extent)                                       ? VectorIndices::Y
                                                                                       : VectorIndices::Z;
                    const auto middle = begin + std::bit_ceil(blockCount) / 2 * Lanes;
                    const auto first = places.begin();
                    std::nth_element(
                        first + static_cast<std::ptrdiff_t>(begin), first + static_cast<std::ptrdiff_t>(middle),
                        first + static_cast<std::ptrdiff_t>(end),
                        [axis](const Float4& a, const Float4& b) { return a[axis] < b[axis]; }
                    );
                    halves[static_cast<ASizeT>(i) * 2] = Range{begin, middle};
                    halves[static_cast<ASizeT>(i) * 2 + 1] = Range{middle, end};
                }
                std::erase_if(halves, [](const Range& range) { return range.end - range.begin <= Lanes; });
                ranges = std::move(halves);
            }
        }
    }

    CausticPhotonTree::CausticPhotonTree(
        const Photons& photons, const ASizeT step, const Float neighbours, const Float mostGrowth, const Float4& eye,
        const Float leastAngle, const Probe& probe, const Float wavelengthStep, const Cancelled& cancelled
    )
    {
        auto discs = Discs();
        discs.reserve(photons.size() / step + One<ASizeT>());
        for (auto first = Zero<ASizeT>(); first < photons.size(); first += step)
        {
            // any one of them: the first of every eight in a row of the photons' sequence has its first coordinate in
            // the same eighth
            const auto among = min(step, photons.size() - first);
            const auto& photon = photons[first + deriveSeed(StepSeed, static_cast<UInt_32>(first)) % among];
            discs.push_back({photon, One<Float>(), Zero<Float>()});
            discs.back().photon.flux = photon.flux * static_cast<Float>(among);
        }
        if (discs.empty())
        {
            return;
        }
        // first the photons' positions alone, to find their discs
        setBlocks(discs, cancelled);
        bound(false);
        findDiscs(discs, neighbours, mostGrowth, eye, leastAngle, probe, cancelled);
        // then the discs, those that lie close together for their size as one
        merge(discs, wavelengthStep, cancelled);
        if (cancelled())
        {
            return;
        }
        setBlocks(discs, cancelled);
        bound(true);
    }

    void CausticPhotonTree::sortBySpace(const std::span<Disc> discs, const Cancelled& cancelled)
    {
        auto places = std::vector<Float4, AlignedAllocator<Float4>>(discs.size());
        for (auto i = Zero<ASizeT>(); i < discs.size(); ++i)
        {
            places[i] = discs[i].photon.position;
            places[i][VectorIndices::W] = static_cast<Float>(i);
        }
        halveBySpace(places, cancelled);
        const auto unsorted = Discs(discs.begin(), discs.end());
#pragma omp parallel for schedule(static)
        for (int i = 0; i < static_cast<int>(discs.size()); ++i)
        {
            const auto place = static_cast<ASizeT>(i);
            discs[place] = unsorted[static_cast<ASizeT>(places[place][VectorIndices::W])];
        }
    }

    void CausticPhotonTree::setBlocks(Discs& discs, const Cancelled& cancelled)
    {
        sortBySpace(discs, cancelled);
        blocks.resize((discs.size() + Lanes - One<ASizeT>()) / Lanes);
#pragma omp parallel for schedule(static)
        for (int i = 0; i < static_cast<int>(blocks.size()); ++i)
        {
            auto& block = blocks[static_cast<ASizeT>(i)];
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                // a lane without a photon lies where another one does, without a flux
                const auto place = static_cast<ASizeT>(i) * Lanes + lane;
                const auto holds = place < discs.size();
                const auto& [photon, squaredRadius, density] = discs[min(place, discs.size() - One<ASizeT>())];
                const auto put = [lane](Float3x8& lanes, const Float4& value)
                {
                    lanes.soaX[lane] = x(value);
                    lanes.soaY[lane] = y(value);
                    lanes.soaZ[lane] = z(value);
                };
                put(block.positions, photon.position);
                put(block.normals, photon.normal);
                const auto cosine = max(-dot3(photon.direction, photon.normal), LeastCosine);
                put(block.directions, photon.direction / Float4(cosine));
                block.cosines[lane] = cosine;
                block.reciprocals[lane] = One<Float>() / squaredRadius;
                block.densities[lane] = density;
                block.heroLambdas[lane] = photon.heroLambda;
                block.shares[lane] =
                    holds ? static_cast<Float>(photon.wavelengths) / static_cast<Float>(Lanes) : Zero<Float>();
                block.dispersed[lane] = static_cast<Float>(photon.dispersed);
                for (auto k = Zero<ASizeT>(); k < spectral::SPECTRAL_SAMPLES; ++k)
                {
                    block.fluxes[k][lane] = holds ? photon.flux.data[k] : Zero<Float>();
                }
                block.lights[lane] = static_cast<Float>(photon.light);
            }
        }
    }

    void CausticPhotonTree::findDiscs(
        Discs& discs, const Float neighbours, const Float mostGrowth, const Float4& eye, const Float leastAngle,
        const Probe& probe, const Cancelled& cancelled
    ) const
    {
        auto weights = std::vector<Float>(blocks.size() + One<ASizeT>());
        for (auto i = Zero<ASizeT>(); i < blocks.size(); ++i)
        {
            weights[i + One<ASizeT>()] = weights[i] + horizontalSum(blocks[i].shares);
        }
        // (few photons in all: a quarter of them, else each disc would hold them all)
        const auto wanted = min(neighbours, weights.back() * static_cast<Float>(0.25));
        // (each run starts from a guess of its own, so the threads don't show)
#pragma omp parallel for schedule(dynamic, 1)
        for (int run = 0; run < static_cast<int>((blocks.size() + BlocksPerRun - One<ASizeT>()) / BlocksPerRun); ++run)
        {
            if (cancelled())
            {
                continue;
            }
            const auto first = static_cast<ASizeT>(run) * BlocksPerRun;
            auto reached = Zero<Float>();
            for (auto i = first; i < min(first + BlocksPerRun, blocks.size()); ++i)
            {
                const auto found = squaredRadiusAt(i, wanted, mostGrowth, weights, reached);
                const auto& middle = discs[i * Lanes].photon.position;
                const auto toEye = middle - eye;
                const auto squared = max(
                    max(found, dot3(toEye, toEye) * leastAngle * leastAngle), std::numeric_limits<Float>::min()
                );
                const auto density = Two<Float>() / (Pi<Float>() * squared * shareOnSurface(i, squared, probe));
                for (auto place = i * Lanes; place < min((i + One<ASizeT>()) * Lanes, discs.size()); ++place)
                {
                    discs[place].squaredRadius = squared;
                    discs[place].density = density;
                }
            }
        }
    }

    void CausticPhotonTree::merge(Discs& discs, const Float wavelengthStep, const Cancelled& cancelled)
    {
        if (cancelled())
        {
            return;
        }
        // each light's photons by themselves, eight that lie close together at a time
        std::ranges::stable_sort(discs, {}, lightOf);
        auto merged = Discs();
        merged.reserve(discs.size());
        for (auto first = Zero<ASizeT>(), last = first; first < discs.size(); first = min(first + Lanes, last))
        {
            if (first == last)
            {
                const auto rest = std::span(discs).subspan(first);
                const auto next = std::ranges::upper_bound(rest, lightOf(rest.front()), {}, lightOf);
                last = first + static_cast<ASizeT>(next - rest.begin());
                sortBySpace(rest.first(last - first), cancelled);
            }
            addMerged(std::span<const Disc>(discs).subspan(first, min(Lanes, last - first)), wavelengthStep, merged);
        }
        discs = std::move(merged);
    }

    void CausticPhotonTree::addMerged(
        const std::span<const Disc> discs, const Float wavelengthStep, Discs& merged
    )
    {
        if (discs.size() == One<ASizeT>())
        {
            merged.push_back(discs.front());
            return;
        }
        auto position = Zero<Float4>();
        auto normal = Zero<Float4>();
        auto direction = Zero<Float4>();
        auto brightness = Zero<Float>();
        for (const auto& disc : discs)
        {
            const auto weight = horizontalSum(disc.photon.flux.data);
            position += disc.photon.position * Float4(weight);
            normal += disc.photon.normal * Float4(weight);
            direction += disc.photon.direction * Float4(weight);
            brightness += weight;
        }
        const auto middle = oneW(position / Float4(brightness));
        const auto mean = normalize3(normal);
        // About one: on one surface, and close together for their size. A dispersed photon's wavelengths aren't
        // another's
        const auto isOfOne = [&middle, &mean](const Disc& disc)
        {
            constexpr auto MostApart = static_cast<Float>(0.4);
            constexpr auto LeastAlike = static_cast<Float>(0.97);
            const auto apart = disc.photon.position - middle;
            return !disc.photon.dispersed && disc.photon.wavelengths == spectral::SPECTRAL_SAMPLES
                && dot3(apart, apart) <= MostApart * MostApart * disc.squaredRadius
                && dot3(disc.photon.normal, mean) >= LeastAlike;
        };
        if (!(brightness > Zero<Float>()) || !std::ranges::all_of(discs, isOfOne))
        {
            const auto half = std::bit_ceil(discs.size()) / 2;
            addMerged(discs.first(half), wavelengthStep, merged);
            addMerged(discs.subspan(half), wavelengthStep, merged);
            return;
        }
        auto disc = discs.front();
        disc.photon.position = middle;
        disc.photon.normal = mean;
        disc.photon.direction = normalize3(direction);
        for (const auto& [photon, squaredRadius, density] : discs.subspan(One<ASizeT>()))
        {
            // at the first one's wavelengths
            disc.photon.flux += spectral::shiftWavelengths(
                photon.flux, (disc.photon.heroLambda - photon.heroLambda) / wavelengthStep
            );
        }
        merged.push_back(disc);
    }

    void CausticPhotonTree::bound(const bool discs)
    {
        levels.clear();
        for (auto below = blocks.size(); levels.empty() || below > One<ASizeT>();)
        {
            auto nodes = Nodes((below + Lanes - One<ASizeT>()) / Lanes);
            const auto* const children = levels.empty() ? nullptr : &levels.back();
#pragma omp parallel for schedule(static)
            for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
            {
                auto& node = nodes[static_cast<ASizeT>(i)];
                // a lane without a child has a box that nothing is in
                node.minimum = Float3x8(Float3(std::numeric_limits<Float>::max()));
                node.maximum = Float3x8(Float3(std::numeric_limits<Float>::lowest()));
                const auto first = static_cast<ASizeT>(i) * Lanes;
                for (auto lane = Zero<ASizeT>(); lane < Lanes && first + lane < below; ++lane)
                {
                    // the smallest and the largest of the child's lanes along each axis
                    const auto put = [&node, lane](const Float3x8& minimum, const Float3x8& maximum)
                    {
                        node.minimum.soaX[lane] = min(minimum.soaX);
                        node.minimum.soaY[lane] = min(minimum.soaY);
                        node.minimum.soaZ[lane] = min(minimum.soaZ);
                        node.maximum.soaX[lane] = max(maximum.soaX);
                        node.maximum.soaY[lane] = max(maximum.soaY);
                        node.maximum.soaZ[lane] = max(maximum.soaZ);
                    };
                    if (children)
                    {
                        const auto& child = (*children)[first + lane];
                        put(child.minimum, child.maximum);
                        continue;
                    }
                    // a disc reaches its radius times the sine of the angle between its normal and the axis along the
                    // axis, and its height times the cosine: the half axes of an ellipsoid
                    const auto& block = blocks[first + lane];
                    const auto squared = discs ? One<Float8>() / block.reciprocals : Zero<Float8>();
                    const auto reach = [&squared](const Float8& cosine)
                    {
                        const auto cosineSquared = min(cosine * cosine, One<Float8>());
                        return sqrt(squared * (One<Float8>() - cosineSquared * Float8(HeightShare)));
                    };
                    const auto reaches = Float3x8(
                        reach(block.normals.soaX), reach(block.normals.soaY), reach(block.normals.soaZ)
                    );
                    put(block.positions - reaches, block.positions + reaches);
                }
            }
            below = nodes.size();
            levels.push_back(std::move(nodes));
        }
    }

    template <typename Test, typename Visit>
    void CausticPhotonTree::visitBlocks(const Test& test, const Visit& visit) const noexcept
    {
        struct Entry
        {
            UInt_32 level;
            UInt_32 node;
        };
        std::array<Entry, StackSize> stack;
        auto size = Zero<ASizeT>();
        stack[size++] = Entry{static_cast<UInt_32>(levels.size() - One<ASizeT>()), Zero<UInt_32>()};
        while (size > Zero<ASizeT>())
        {
            const auto entry = stack[--size];
            for (auto lanes = test(levels[entry.level][entry.node]); lanes != Zero<UInt_32>();
                 lanes &= lanes - One<UInt_32>())
            {
                const auto child = entry.node * static_cast<UInt_32>(Lanes)
                    + static_cast<UInt_32>(std::countr_zero(lanes));
                if (entry.level == Zero<UInt_32>())
                {
                    visit(blocks[child]);
                }
                else
                {
                    stack[size++] = Entry{entry.level - One<UInt_32>(), child};
                }
            }
        }
    }

    Float CausticPhotonTree::squaredRadiusAt(
        const ASizeT block, const Float neighbours, const Float mostGrowth, const std::vector<Float>& weights,
        Float& reached
    ) const
    {
        const auto& own = blocks[block].positions;
        constexpr auto PerLane = static_cast<Float>(1.0 / static_cast<double>(Lanes));
        const auto middle = Float3(horizontalSum(own.soaX), horizontalSum(own.soaY), horizontalSum(own.soaZ))
            * Float3(PerLane);
        const auto middles = Float3x8(middle);

        // the smallest node around the block that holds enough: its farthest corner is far enough, and its density a
        // guess
        auto span = Lanes;
        auto level = Zero<ASizeT>();
        const auto held = [this, &weights, block](const ASizeT blockSpan)
        {
            const auto first = block / blockSpan * blockSpan;
            return weights[min(first + blockSpan, blocks.size())] - weights[first];
        };
        while (level + One<ASizeT>() < levels.size() && held(span) < neighbours)
        {
            span *= Lanes;
            ++level;
        }
        const auto& node = levels[level][block / span];
        const auto low = Float3(min(node.minimum.soaX), min(node.minimum.soaY), min(node.minimum.soaZ));
        const auto high = Float3(max(node.maximum.soaX), max(node.maximum.soaY), max(node.maximum.soaZ));
        const auto farthest = max(high - middle, middle - low);
        const auto most = dot(farthest, farthest);
        const auto extent = high - low;
        const auto area = max(max(x(extent) * y(extent), y(extent) * z(extent)), z(extent) * x(extent));
        const auto spread = MostSpread / vectorization::sqrt(neighbours);
        const auto wanted = neighbours * mostGrowth;
        const auto guess = reached > Zero<Float>()
                               ? reached * static_cast<Float>(1.3)
                               : Two<Float>() * wanted * area / (max(held(span), One<Float>()) * Pi<Float>());

        // (farther where it holds too few, or once and again nearer where it is far too far: never both, so it ends)
        auto shortened = false;
        auto lengthened = false;
        for (auto squared = min(max(guess, most * static_cast<Float>(1e-6)), most);;)
        {
            if (!(squared > Zero<Float>()))
            {
                // the photons lie at one point
                return Zero<Float>();
            }
            std::array<Float, Buckets> histogram{};
            const auto perBucket = Float8(static_cast<Float>(Buckets) / squared);
            const auto within = Float8(squared);
            visitBlocks(
                [&middles, &within](const Node& candidate)
                { return lanesOf(squaredDistance(middles, candidate.minimum, candidate.maximum) <= within); },
                [&middles, &within, &perBucket, &histogram](const Block& candidate)
                {
                    const auto away = candidate.positions - middles;
                    const auto distances = dot(away, away);
                    const auto buckets = distances * perBucket;
                    for (auto lanes = lanesOf(distances < within); lanes != Zero<UInt_32>();
                         lanes &= lanes - One<UInt_32>())
                    {
                        const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                        histogram[min(static_cast<ASizeT>(buckets[lane]), Buckets - One<ASizeT>())] +=
                            candidate.shares[lane];
                    }
                }
            );
            const auto all = std::accumulate(histogram.begin(), histogram.end(), Zero<Float>());
            if (all < wanted && !shortened && squared < most)
            {
                lengthened = true;
                squared = min(squared * Two<Float>(), most);
                continue;
            }
            if (const auto few = histogram[0] + histogram[1] + histogram[2] + histogram[3];
                few >= neighbours && !lengthened
                && squared > most * static_cast<Float>(1e-6))
            {
                // far too far: the buckets are too coarse to tell
                squared *= static_cast<Float>(1.0 / 8.0);
                shortened = true;
                continue;
            }
            // The disc of the neighbours, and on from there as far as the photons lie about as dense: where the light
            // is even, more of them take its noise away without a blur
            const auto perArea = static_cast<Float>(Buckets) / squared;
            auto sum = Zero<Float>();
            auto found = Zero<Float>();
            auto density = Zero<Float>();
            for (auto bucket = Zero<ASizeT>(); bucket < Buckets; ++bucket)
            {
                const auto next = sum + histogram[bucket];
                if (!(density > Zero<Float>()))
                {
                    if (next >= neighbours)
                    {
                        found = static_cast<Float>(bucket) + (neighbours - sum) / histogram[bucket];
                        density = neighbours / found;
                    }
                }
                else if (const auto edge = static_cast<Float>(bucket) + One<Float>();
                         next > wanted || std::abs(next / edge - density) > spread * density)
                {
                    break;
                }
                else
                {
                    found = edge;
                }
                sum = next;
            }
            reached = squared;
            return density > Zero<Float>() ? found / perArea : most;
        }
    }

    Float CausticPhotonTree::shareOnSurface(const ASizeT block, const Float squaredRadius, const Probe& probe) const
    {
        // a point per photon of a spiral, which spreads the eight over the disc by the light's profile (1 - r^2: half
        // of it lies within r^2 = 1 - sqrt(1 / 2)), turned for each block
        const auto& photons = blocks[block];
        constexpr auto PerLane = static_cast<Float>(1.0 / static_cast<double>(Lanes));
        const auto shares = (Float8(0, 1, 2, 3, 4, 5, 6, 7) + Half<Float8>()) * Float8(PerLane);
        const auto squares = One<Float8>() - sqrt(One<Float8>() - shares);
        const auto lengths = sqrt(squares);
        const auto turns = sequencePoints1D(Zero<UInt_32>(), block * Lanes);
        Float8 sines, cosines;
        sincos(turns * Float8(Two<Float>() * Pi<Float>()), sines, cosines);

        const auto radius = vectorization::sqrt(squaredRadius);
        const auto heights = sqrt(One<Float8>() - squares) * Float8(radius * static_cast<Float>(0.25));
        auto found = Zero<Float>();
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto position = oneW(convert<Float4>(aos(photons.positions, lane)));
            const auto normal = zeroW(convert<Float4>(aos(photons.normals, lane)));
            // (never closer to the surface than the positions are precise)
            const auto height = max(heights[lane], max3(abs(position)) * static_cast<Float>(1e-5));
            const auto across = Float4(cosines[lane], sines[lane], Zero<Float>(), Zero<Float>()) * tangentFrame(normal);
            const auto above = position + normal * Float4(height);
            const auto reach = radius * lengths[lane];
            if (!probe(above, across, reach) && probe(above + across * Float4(reach), -normal, Two<Float>() * height))
            {
                found += PerLane;
            }
        }
        // (the disc's middle lies on it)
        return max(found, static_cast<Float>(0.25));
    }

    CausticLight CausticPhotonTree::lightAt(
        const SpectralContext& context, const Float4& point, const Float4& normal
    ) const noexcept
    {
        auto light = CausticLight();
        if (blocks.empty())
        {
            return light;
        }
        const auto points = Float3x8(convert<Float3>(point));
        const auto normal3 = convert<Float3>(normal);
        auto sums = LightSums(context);
        auto cosines = Zero<Float8>();
        auto total = Zero<Float8>();
        visitBlocks(
            [&points](const Node& node)
            {
                return lanesOf(
                    (points.soaX >= node.minimum.soaX) & (points.soaX <= node.maximum.soaX)
                    & (points.soaY >= node.minimum.soaY) & (points.soaY <= node.maximum.soaY)
                    & (points.soaZ >= node.minimum.soaZ) & (points.soaZ <= node.maximum.soaZ)
                );
            },
            [&](const Block& block)
            {
                const auto away = points - block.positions;
                const auto heights = dot(away, block.normals);
                const auto squared = dot(away, away) + heights * heights * Float8(HeightWeight);
                const auto kernel = One<Float8>() - squared * block.reciprocals;
                const auto counts = (kernel > Zero<Float8>()) & (dot(block.normals, normal3) > Float8(LeastAgreement))
                    & (block.shares > Zero<Float8>());
                auto lanes = lanesOf(counts);
                if (lanes == Zero<UInt_32>())
                {
                    return;
                }
                // The photon's flux is that of the wavelengths of its context, the point's light that of its own, up to
                // a step of the range away (50 nm): linear between the two photon wavelengths around each
                // (spectral::shiftWavelengths). A dispersed photon's flux is that of its wavelengths alone: it counts
                // by the context's tent around them, as a lamp's lines do (SpectralContext::bandwidth), as much more
                // often as the tent is narrower
                const auto step = Float8(context.range.step());
                const auto shifts = Float8(context.heroLambda) - block.heroLambdas;
                const auto bandwidths =
                    select(block.dispersed > Zero<Float8>(), Float8(context.bandwidth), step);
                const auto perBandwidth = One<Float8>() / bandwidths;
                // (the discs hold the light per area of the photons' surface: a normal that is bent there, smoothed or
                // by a map, takes it by its own cosine)
                const auto turned =
                    clamp(-dot(block.directions, normal3), Zero<Float8>(), Float8(MostTurned));
                const auto brightness =
                    select(counts, kernel * block.densities * turned * step * perBandwidth, Zero<Float8>());
                const auto own = max(One<Float8>() - abs(shifts) * perBandwidth, Zero<Float8>()) * brightness;
                const auto next =
                    max(One<Float8>() - (step - abs(shifts)) * perBandwidth, Zero<Float8>()) * brightness;
                const auto weights = own + next;
                cosines += weights * turned * block.cosines;
                total += weights;
                const auto isAbove = shifts >= Zero<Float8>();
                const auto above = select(isAbove, next, Zero<Float8>());
                const auto below = select(isAbove, Zero<Float8>(), next);
                // (a light at a time: mostly one or two)
                while (lanes != Zero<UInt_32>())
                {
                    const auto number = block.lights[static_cast<ASizeT>(std::countr_zero(lanes))];
                    const auto ofLight = block.lights == Float8(number);
                    const auto taken = lanesOf(ofLight);
                    const auto zero = Zero<Float8>();
                    sums.add(
                        static_cast<ASizeT>(number), block.fluxes, select(ofLight, own, zero),
                        select(ofLight, above, zero), select(ofLight, below, zero)
                    );
                    lanes &= ~taken;
                }
            }
        );
        // (at least a grazing direction's: 0 says that there is no light)
        light.irradiance.data = sums.total();
        const auto weight = horizontalSum(total);
        constexpr auto Grazing = static_cast<Float>(1e-3);
        light.cosine = weight > Zero<Float>() ? max(horizontalSum(cosines) / weight, Grazing) : Zero<Float>();
        return light;
    }
}
