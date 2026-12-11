#include "shading/SpecularAlbedo.h"

#include "shading/fresnel_reflectance.h"
#include "shading/ggx.h"
#include "shading/sampling.h"

namespace shading
{
    using vectorization::max;
    using vectorization::min;
    using vectorization::sqrt;

    namespace
    {
        // VNDF samples per entry, and sqrt(R0) of the largest index ratio the dielectric tables hold (3)
        constexpr ASizeT SchlickSamples = 1024;
        constexpr ASizeT DielectricSamples = 256;
        const auto MaxIndexRoot = Half<Float>();

        constexpr auto CosineSteps = SpecularAlbedo::CosineSteps;
        constexpr auto RoughnessSteps = SpecularAlbedo::RoughnessSteps;
        constexpr auto IndexSteps = SpecularAlbedo::IndexSteps;

        [[nodiscard]] Float cosineOf(const ASizeT i) noexcept
        {
            return (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(CosineSteps);
        }

        [[nodiscard]] Float roughnessOf(const ASizeT j) noexcept
        {
            return static_cast<Float>(j) / static_cast<Float>(RoughnessSteps - One<ASizeT>());
        }

        [[nodiscard]] Float indexRootOf(const ASizeT k) noexcept
        {
            return MaxIndexRoot * static_cast<Float>(k) / static_cast<Float>(IndexSteps - One<ASizeT>());
        }

        // The eta layout fresnelReflectance takes for a ray from the medium of indexA into that of indexB
        [[nodiscard]] Float4 etaOf(const Float indexA, const Float indexB) noexcept
        {
            return Float4(indexA / indexB, indexB / indexA, indexA, indexB);
        }

        // A position on a grid of the steps: the neighbouring grid points and the weight of the upper one
        struct GridPosition
        {
            ASizeT lower;
            ASizeT upper;
            Float weight;
        };

        [[nodiscard]] GridPosition gridPosition(const Float position, const ASizeT steps) noexcept
        {
            const auto last = static_cast<Float>(steps - One<ASizeT>());
            const auto clamped = clamp(position, Zero<Float>(), last);
            const auto lower = static_cast<ASizeT>(clamped);
            return {lower, min(lower + One<ASizeT>(), steps - One<ASizeT>()), clamped - static_cast<Float>(lower)};
        }

        [[nodiscard]] GridPosition cosinePosition(const Float cosine) noexcept
        {
            return gridPosition(cosine * static_cast<Float>(CosineSteps) - Half<Float>(), CosineSteps);
        }

        [[nodiscard]] GridPosition roughnessPosition(const Float roughness) noexcept
        {
            return gridPosition(roughness * static_cast<Float>(RoughnessSteps - One<ASizeT>()), RoughnessSteps);
        }

        // sqrt(R0) of the indices, |n1 - n2| / (n1 + n2), on the index grid
        [[nodiscard]] GridPosition indexPosition(const Float4& eta) noexcept
        {
            const auto ratio = x(eta);
            const auto root = vectorization::abs(One<Float>() - ratio) / (One<Float>() + ratio);
            return gridPosition(
                root / MaxIndexRoot * static_cast<Float>(IndexSteps - One<ASizeT>()), IndexSteps
            );
        }

        // The direction at the cosine to the normal z, in the xz-plane
        Float4 directionAt(const Float cosine) noexcept
        {
            return Float4(sqrt(max(Zero<Float>(), One<Float>() - sqr(cosine))), Zero<Float>(), cosine, Zero<Float>());
        }

        // The grid positions of 8 cosines, as cosinePosition gives one: the columns below and above them and the
        // upper ones' weights
        struct CosineLanes
        {
            Int8 lowers;
            Int8 uppers;
            Float8 weights;
        };

        [[nodiscard]] CosineLanes cosineLanes(const Float8& cosines) noexcept
        {
            const auto last = Float8(static_cast<Float>(CosineSteps - One<ASizeT>()));
            // (a lane that holds no number takes the first column: its index must stay in the table)
            const auto numbers = select(cosines > Zero<Float8>(), cosines, Zero<Float8>());
            const auto positions =
                clamp(numbers * Float8(static_cast<Float>(CosineSteps)) - Half<Float8>(), Zero<Float8>(), last);
            const auto floors = floor(positions);
            const auto lowers = convert<Int8>(floors);
            // the next column, but the last one's own: a comparison's lanes are -1 where it holds
            const auto uppers = lowers - (lowers < Int8(static_cast<Int8::ValueType>(CosineSteps - One<ASizeT>())));
            return {lowers, uppers, positions - floors};
        }

        // One component of a table's entries (4 components each) in the row of cosines that starts at the entry, at
        // the 8 positions: gathered and mixed as the lookups of one cosine mix them
        [[nodiscard]] Float8 rowLanes(
            const std::vector<Float4, AlignedAllocator<Float4>>& table, const ASizeT start, const ASizeT component,
            const CosineLanes& c
        ) noexcept
        {
            using Index = Int8::ValueType;
            constexpr auto Components = static_cast<Index>(2);
            const auto* const entries = reinterpret_cast<const Float*>(table.data()) + component;
            const auto first = Int8(static_cast<Index>(start));
            return mix(
                gather(entries, (c.lowers + first) << Components), gather(entries, (c.uppers + first) << Components),
                c.weights
            );
        }

        // A table entry's lanes for the viewer's side: (E_R, E_T, 0, 0) from (entering, leaving, entering, leaving)
        Float4 sideLanes(const Float4& entry, const Float4& eta) noexcept
        {
            const auto entering = swizzle<0, 2, 0, 2>(entry);
            const auto leaving = swizzle<1, 3, 1, 3>(entry);
            const auto lanes = select(xxxx(eta) > One<Float4>(), leaving, entering);
            return blend<false, false, true, true>(lanes, Zero<Float4>());
        }

        // The cosine-weighted means over the hemisphere of the rows of cosines: 2 sum(E(mu) mu) / steps (midpoints)
        void averageRows(
            const std::vector<Float4, AlignedAllocator<Float4>>& table,
            std::vector<Float4, AlignedAllocator<Float4>>& averages
        ) noexcept
        {
            for (auto row = Zero<ASizeT>(); row < averages.size(); ++row)
            {
                auto sum = Zero<Float4>();
                for (auto i = Zero<ASizeT>(); i < CosineSteps; ++i)
                {
                    sum = multiplyAdd(table[row * CosineSteps + i], Float4(cosineOf(i)), sum);
                }
                averages[row] = sum * Float4(Two<Float>() / static_cast<Float>(CosineSteps));
            }
        }
    }

    const SpecularAlbedo& SpecularAlbedo::tables()
    {
        static const SpecularAlbedo instance;
        return instance;
    }

    SpecularAlbedo::SpecularAlbedo()
        : schlickTable(RoughnessSteps * CosineSteps), averageSchlickTable(RoughnessSteps),
          averageEdgeTable(RoughnessSteps), dielectricTable(IndexSteps * RoughnessSteps * CosineSteps),
          averageDielectricTable(IndexSteps * RoughnessSteps)
    {
        const auto normal = OneZ<Float4>();
        const auto offset = sequenceOffset2D(Zero<UInt_32>());

        // Schlick's lobe: each VNDF sample reflects G2 / G1(V) (the BRDF times the cosine per the samples' density),
        // times 1, (1 - cos)^5 or cos (1 - cos)^6 of its microfacet
        std::vector<Float4, AlignedAllocator<Float4>> edgeTable(schlickTable.size());
#pragma omp parallel for schedule(dynamic, 8)
        for (int entry = 0; entry < static_cast<int>(schlickTable.size()); ++entry)
        {
            const auto index = static_cast<ASizeT>(entry);
            const auto cosine = cosineOf(index % CosineSteps);
            const auto roughness = roughnessOf(index / CosineSteps);
            const auto V = directionAt(cosine);
            const auto G1 = smithG1(cosine, roughness);
            auto fresnelOne = Zero<Float_64>();
            auto schlickTerm = Zero<Float_64>();
            auto edgeTerm = Zero<Float_64>();
            for (auto sample = Zero<ASizeT>(); sample < SchlickSamples; ++sample)
            {
                const auto microfacet = sampleGGXNormal(normal, V, sequencePoint2D(offset, sample), roughness);
                const auto L = reflect(-V, microfacet);
                const auto NoL = z(L);
                if (!(NoL > Zero<Float>()))
                {
                    continue;
                }
                const auto weight = ggxG_smith(cosine, NoL, roughness) / G1;
                const auto VoH = max(dot3(V, microfacet), Zero<Float>());
                const auto oneMinusCos = One<Float>() - VoH;
                const auto schlickWeight = weight * sqr(sqr(oneMinusCos)) * oneMinusCos;
                fresnelOne += static_cast<Float_64>(weight);
                schlickTerm += static_cast<Float_64>(schlickWeight);
                edgeTerm += static_cast<Float_64>(schlickWeight * oneMinusCos * VoH);
            }
            const auto perSample = One<Float_64>() / static_cast<Float_64>(SchlickSamples);
            const auto E1 = fresnelOne * perSample;
            const auto E5 = schlickTerm * perSample;
            const auto E6 = edgeTerm * perSample;
            // the parts of the compensated albedo that are quadratic in F0 and (1 - F0) or in F0 and the edge's
            // coefficient, for their means
            const auto compensatedTerm = E1 > Zero<Float_64>() ? E5 * (One<Float_64>() - E1) / E1 : Zero<Float_64>();
            const auto compensatedEdge = E1 > Zero<Float_64>() ? E6 * (One<Float_64>() - E1) / E1 : Zero<Float_64>();
            schlickTable[index] = Float4(
                static_cast<Float>(E1), static_cast<Float>(E5), static_cast<Float>(compensatedTerm),
                static_cast<Float>(E6)
            );
            edgeTable[index] = Float4(static_cast<Float>(compensatedEdge), Zero<Float>(), Zero<Float>(), Zero<Float>());
        }

        // A dielectric interface: each VNDF sample reflects its microfacet's Fresnel reflectance and refracts the
        // rest, both times G2 / G1(V) of their direction; a microfacet that reflects totally refracts nothing
#pragma omp parallel for schedule(dynamic, 8)
        for (int entry = 0; entry < static_cast<int>(dielectricTable.size()); ++entry)
        {
            const auto index = static_cast<ASizeT>(entry);
            const auto cosine = cosineOf(index % CosineSteps);
            const auto roughness = roughnessOf(index / CosineSteps % RoughnessSteps);
            const auto root = indexRootOf(index / (CosineSteps * RoughnessSteps));
            const auto denser = (One<Float>() + root) / (One<Float>() - root);
            const auto V = directionAt(cosine);
            const auto G1 = smithG1(cosine, roughness);
            const Float4 sides[2] = {
                etaOf(One<Float>(), denser),
                etaOf(denser, One<Float>())
            };
            Float_64 reflected[2] = {Zero<Float_64>(), Zero<Float_64>()};
            Float_64 transmitted[2] = {Zero<Float_64>(), Zero<Float_64>()};
            for (auto sample = Zero<ASizeT>(); sample < DielectricSamples; ++sample)
            {
                const auto microfacet = sampleGGXNormal(normal, V, sequencePoint2D(offset, sample), roughness);
                const auto VoH = dotv(V, microfacet);
                const auto L = reflect(-V, microfacet);
                const auto NoL = z(L);
                for (auto side = 0; side < 2; ++side)
                {
                    const auto& eta = sides[side];
                    const auto F = x(fresnelReflectance(VoH, eta));
                    if (NoL > Zero<Float>())
                    {
                        reflected[side] += static_cast<Float_64>(F * ggxG_smith(cosine, NoL, roughness) / G1);
                    }
                    const auto T = refractEta(-V, microfacet, -VoH, xxxx(eta));
                    if (const auto NoT = -z(T); !allTrue3(!T) && NoT > Zero<Float>())
                    {
                        transmitted[side] +=
                            static_cast<Float_64>((One<Float>() - F) * ggxG_smith(cosine, NoT, roughness) / G1);
                    }
                }
            }
            const auto perSample = One<Float_64>() / static_cast<Float_64>(DielectricSamples);
            dielectricTable[index] = Float4(
                static_cast<Float>(reflected[0] * perSample), static_cast<Float>(reflected[1] * perSample),
                static_cast<Float>(transmitted[0] * perSample), static_cast<Float>(transmitted[1] * perSample)
            );
        }

        averageRows(schlickTable, averageSchlickTable);
        averageRows(edgeTable, averageEdgeTable);
        // the dielectric lobes' means with the multiple scattering compensated: each side's lobes over their sum
        auto compensated = dielectricTable;
        for (auto& entry : compensated)
        {
            const auto sum = entry + swizzle<2, 3, 0, 1>(entry);
            entry = select(sum > Zero<Float4>(), entry / sum, Zero<Float4>());
        }
        averageRows(compensated, averageDielectricTable);
    }

    Float4 SpecularAlbedo::schlick(const Float cosine, const Float roughness) const noexcept
    {
        const auto c = cosinePosition(cosine);
        const auto r = roughnessPosition(roughness);
        const auto row = [&](const ASizeT j)
        {
            return mix(schlickTable[j * CosineSteps + c.lower], schlickTable[j * CosineSteps + c.upper], c.weight);
        };
        return mix(row(r.lower), row(r.upper), r.weight);
    }

    void SpecularAlbedo::schlick(const Float8& cosines, const Float roughness, Float8& E1, Float8& E5) const noexcept
    {
        const auto c = cosineLanes(cosines);
        const auto r = roughnessPosition(roughness);
        const auto lane = [&](const ASizeT component) noexcept
        {
            return mix(
                rowLanes(schlickTable, r.lower * CosineSteps, component, c),
                rowLanes(schlickTable, r.upper * CosineSteps, component, c), Float8(r.weight)
            );
        };
        E1 = lane(0);
        E5 = lane(1);
    }

    Float8 SpecularAlbedo::schlickEdge(const Float8& cosines, const Float roughness) const noexcept
    {
        const auto c = cosineLanes(cosines);
        const auto r = roughnessPosition(roughness);
        return mix(
            rowLanes(schlickTable, r.lower * CosineSteps, 3, c), rowLanes(schlickTable, r.upper * CosineSteps, 3, c),
            Float8(r.weight)
        );
    }

    Float4 SpecularAlbedo::averageSchlick(const Float roughness) const noexcept
    {
        const auto r = roughnessPosition(roughness);
        return mix(averageSchlickTable[r.lower], averageSchlickTable[r.upper], r.weight);
    }

    Float SpecularAlbedo::averageEdge(const Float roughness) const noexcept
    {
        const auto r = roughnessPosition(roughness);
        return x(mix(averageEdgeTable[r.lower], averageEdgeTable[r.upper], r.weight));
    }

    Float4 SpecularAlbedo::dielectric(const Float cosine, const Float roughness, const Float4& eta) const noexcept
    {
        const auto c = cosinePosition(cosine);
        const auto r = roughnessPosition(roughness);
        const auto n = indexPosition(eta);
        const auto row = [&](const ASizeT k, const ASizeT j)
        {
            const auto start = (k * RoughnessSteps + j) * CosineSteps;
            return mix(dielectricTable[start + c.lower], dielectricTable[start + c.upper], c.weight);
        };
        const auto plane = [&](const ASizeT k)
        {
            return mix(row(k, r.lower), row(k, r.upper), r.weight);
        };
        return sideLanes(mix(plane(n.lower), plane(n.upper), n.weight), eta);
    }

    void SpecularAlbedo::dielectric(
        const Float8& cosines, const Float roughness, const Float4& eta, Float8& ER, Float8& ET
    ) const noexcept
    {
        const auto c = cosineLanes(cosines);
        const auto r = roughnessPosition(roughness);
        const auto n = indexPosition(eta);
        const auto plane = [&](const ASizeT k, const ASizeT component) noexcept
        {
            return mix(
                rowLanes(dielectricTable, (k * RoughnessSteps + r.lower) * CosineSteps, component, c),
                rowLanes(dielectricTable, (k * RoughnessSteps + r.upper) * CosineSteps, component, c),
                Float8(r.weight)
            );
        };
        const auto lane = [&](const ASizeT component) noexcept
        {
            return mix(plane(n.lower, component), plane(n.upper, component), Float8(n.weight));
        };
        // an entry's components: (entering, leaving) of E_R, then of E_T (sideLanes)
        const auto leaving = x(eta) > One<Float>() ? One<ASizeT>() : Zero<ASizeT>();
        ER = lane(leaving);
        ET = lane(Two<ASizeT>() + leaving);
    }

    Float4 SpecularAlbedo::averageDielectric(const Float roughness, const Float4& eta) const noexcept
    {
        const auto r = roughnessPosition(roughness);
        const auto n = indexPosition(eta);
        const auto plane = [&](const ASizeT k)
        {
            const auto start = k * RoughnessSteps;
            return mix(averageDielectricTable[start + r.lower], averageDielectricTable[start + r.upper], r.weight);
        };
        return sideLanes(mix(plane(n.lower), plane(n.upper), n.weight), eta);
    }
}
