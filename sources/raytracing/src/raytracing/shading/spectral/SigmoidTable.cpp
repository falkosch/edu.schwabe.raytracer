#include "raytracing/shading/spectral/SigmoidTable.h"

#include "raytracing/shading/color/primaries.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <type_traits>
#include <vector>

namespace raytracer::spectral
{
    namespace
    {
        // The colour of a spectrum by Simpson's rule on two samples per 5 nm of the colour matching functions' and
        // D65's tables, from LAMBDA_MIN to LAMBDA_MAX: the tables are linear between their 5 nm steps, so each 5 nm
        // is one panel of the rule
        constexpr ASizeT TableSteps = 80;
        constexpr ASizeT FineSamples = TableSteps * 2 + 1;
        constexpr ASizeT FineBlocks = (FineSamples + 7) / 8;

        // Levenberg-Marquardt as rgb2spec_opt: up to 15 steps, each damped up to 10 times, until the CIE76 difference
        // is below 0.01 (rgb2spec_opt goes on to 1e-6, which took 2.5 times as long: the renderer's own sampling of the
        // spectrum differs from the rule by more)
        constexpr int MaxSteps = 15;
        constexpr int MaxDampings = 10;
        constexpr double SolvedCost = 1e-4;

        // A vector in another precision (the fit's double, the API's), or as it is
        template <typename To, typename From>
        [[nodiscard]] To inPrecision(const From& v) noexcept
        {
            if constexpr (std::is_same_v<To, From>)
            {
                return v;
            }
            else
            {
                return convert<To>(v);
            }
        }

        // Three dot products in the lanes of one vector: (a . v, b . v, c . v, 0) for vectors whose w is 0, the
        // products' rows transposed and summed
        [[nodiscard]] Float4_64 dots(
            const Float4_64& a, const Float4_64& b, const Float4_64& c, const Float4_64& v
        ) noexcept
        {
            const auto terms = transpose(Float4x4_64(a * v, b * v, c * v, Zero<Float4_64>()));
            return (terms.soaX + terms.soaY) + (terms.soaZ + terms.soaW);
        }

        // The sums of the lanes of three vectors, in the lanes of one vector: (sum a, sum b, sum c, 0)
        [[nodiscard]] Float4_64 sums(const Float4_64& a, const Float4_64& b, const Float4_64& c) noexcept
        {
            const auto terms = transpose(Float4x4_64(a, b, c, Zero<Float4_64>()));
            return (terms.soaX + terms.soaY) + (terms.soaZ + terms.soaW);
        }

        [[nodiscard]] Float4_64 sums(const Float8_64& a, const Float8_64& b, const Float8_64& c) noexcept
        {
            return sums(lowerHalf(a) + upperHalf(a), lowerHalf(b) + upperHalf(b), lowerHalf(c) + upperHalf(c));
        }

        // sum + a . w over a block, in the four lanes of a sum: twelve sums of eight lanes don't fit the registers
        [[nodiscard]] Float4_64 addProducts(const Float8_64& a, const Float8_64& w, const Float4_64& sum) noexcept
        {
            return multiplyAdd(upperHalf(a), upperHalf(w), multiplyAdd(lowerHalf(a), lowerHalf(w), sum));
        }

        // What the fit compares: the colour of a spectrum under D65, the colour of linear sRGB, both in CIE XYZ
        struct ColourModel
        {
            // per sample: the normalized wavelength, and x-bar, y-bar and z-bar times D65 and the rule's weight, per
            // the Y of a reflectance of 1
            std::array<Float8_64, FineBlocks> wavelengths;
            std::array<Float8_64, FineBlocks> xWeights;
            std::array<Float8_64, FineBlocks> yWeights;
            std::array<Float8_64, FineBlocks> zWeights;
            // XYZ of a reflectance of 1 (Y 1, w 1)
            Float4_64 white;
            // XYZ of the linear sRGB channels: the renderer's matrix inverted, each column scaled so that the three
            // sum to the white (a grey's flat spectrum is the grey's colour)
            Float4_64 red;
            Float4_64 green;
            Float4_64 blue;
        };

        [[nodiscard]] ColourModel colourModel() noexcept
        {
            auto model = ColourModel{};
            const auto lanes = Float8_64(0, 1, 2, 3, 4, 5, 6, 7);
            const auto last = Float8_64(static_cast<double>(FineSamples - 1));
            const auto step = static_cast<double>(LAMBDA_RANGE) / static_cast<double>(FineSamples - 1);
            // Simpson's weights: 1 at the ends, 2 between two panels, 4 in a panel's middle, times h / 3
            const auto ruleScale = Float8_64(step / 3.0);
            auto ySum = Zero<Float8_64>();
            for (auto block = Zero<ASizeT>(); block < FineBlocks; ++block)
            {
                const auto index = Float8_64(static_cast<double>(block * 8)) + lanes;
                const auto inner = select(modulo(index, Float8_64(2)) == Zero<Float8_64>(), Float8_64(2), Float8_64(4));
                const auto ends = (index == Zero<Float8_64>()) | (index == last);
                const auto weight =
                    select(index > last, Zero<Float8_64>(), select(ends, One<Float8_64>(), inner)) * ruleScale;
                const auto lambda = Float8_64(static_cast<double>(LAMBDA_MIN)) + index * Float8_64(step);
                // the renderer's tables at the samples' wavelengths (in its precision)
                const auto rendererLambda = select(index > last, Float8_64(static_cast<double>(LAMBDA_MAX)), lambda);
                const auto lambdaIn = inPrecision<Float8>(rendererLambda);
                const auto cmf = cmfAt(lambdaIn);
                const auto d65 = inPrecision<Float8_64>(illuminantAt(Illuminant::D65, lambdaIn)) * weight;
                model.wavelengths[block] = index / last;
                model.xWeights[block] = d65 * inPrecision<Float8_64>(cmf.xBar);
                model.yWeights[block] = d65 * inPrecision<Float8_64>(cmf.yBar);
                model.zWeights[block] = d65 * inPrecision<Float8_64>(cmf.zBar);
                ySum += model.yWeights[block];
            }
            const auto norm = Float8_64(1.0 / horizontalSum(ySum));
            auto x = Zero<Float8_64>();
            auto y = Zero<Float8_64>();
            auto z = Zero<Float8_64>();
            for (auto block = Zero<ASizeT>(); block < FineBlocks; ++block)
            {
                model.xWeights[block] *= norm;
                model.yWeights[block] *= norm;
                model.zWeights[block] *= norm;
                x += model.xWeights[block];
                y += model.yWeights[block];
                z += model.zWeights[block];
            }
            model.white = oneW(sums(x, y, z));

            // the inverse's columns: the rows' cross products per the determinant
            const auto& toRGB = color::XYZToSRGBLinear();
            const auto row0 = zeroW(inPrecision<Float4_64>(toRGB.row0));
            const auto row1 = zeroW(inPrecision<Float4_64>(toRGB.row1));
            const auto row2 = zeroW(inPrecision<Float4_64>(toRGB.row2));
            const auto whiteRGB = dots(row0, row1, row2, zeroW(model.white));
            const auto determinant = dot3v(row0, cross3(row1, row2));
            model.red = cross3(row1, row2) * xxxx(whiteRGB) / determinant;
            model.green = cross3(row2, row0) * yyyy(whiteRGB) / determinant;
            model.blue = cross3(row0, row1) * zzzz(whiteRGB) / determinant;
            return model;
        }

        // CIE L*a*b* of XYZ per the white's: f(u) = cbrt(u) above (6/29)^3, linear below, and its derivative
        constexpr double LabDelta = 6.0 / 29.0;
        constexpr double LabKnee = LabDelta * LabDelta * LabDelta;
        constexpr double LabSlope = 1.0 / (3.0 * LabDelta * LabDelta);

        struct LabFunction
        {
            Float4_64 value;
            Float4_64 slope;
        };

        [[nodiscard]] LabFunction labFunction(const Float4_64& xyz, const Float4_64& white) noexcept
        {
            const auto u = xyz / white;
            const auto above = u > Float4_64(LabKnee);
            const auto root = cbrt(select(above, u, One<Float4_64>()));
            return {
                select(above, root, multiplyAdd(u, Float4_64(LabSlope), Float4_64(4.0 / 29.0))),
                select(above, Float4_64(1.0 / 3.0) / (root * root), Float4_64(LabSlope)) / white
            };
        }

        // L* = 116 fy - 16, a* = 500 (fx - fy), b* = 200 (fy - fz): sums of fx, fy and fz times these, and the -16
        [[nodiscard]] Float4_64 labTerms(const Float4_64& f) noexcept
        {
            const auto byX = Float4_64(0, 500, 0, 0);
            const auto byY = Float4_64(116, -500, 200, 0);
            const auto byZ = Float4_64(0, 0, -200, 0);
            return multiplyAdd(xxxx(f), byX, multiplyAdd(yyyy(f), byY, zzzz(f) * byZ));
        }

        [[nodiscard]] Float4_64 labOf(const Float4_64& f) noexcept
        {
            return labTerms(f) + Float4_64(-16, 0, 0, 0);
        }

        [[nodiscard]] Float4_64 labOfXYZ(const Float4_64& xyz, const ColourModel& model) noexcept
        {
            return labOf(labFunction(xyz, model.white).value);
        }

        // The polynomial's coefficients broadcast into 8 lanes each
        struct Polynomial
        {
            Float8_64 c0;
            Float8_64 c1;
            Float8_64 c2;

            explicit Polynomial(const Float4_64& coefficients) noexcept
                : c0(xxxx(coefficients)), c1(yyyy(coefficients)), c2(zzzz(coefficients))
            {
            }
        };

        // The spectrum's L*a*b* under D65 and its derivatives by c0, c1 and c2
        struct LabAndDerivatives
        {
            Float4_64 lab;
            std::array<Float4_64, 3> derivatives;
        };

        [[nodiscard]] LabAndDerivatives labAndDerivatives(
            const ColourModel& model, const Float4_64& coefficients
        ) noexcept
        {
            const auto polynomial = Polynomial(coefficients);
            auto x = Zero<Float4_64>();
            auto y = Zero<Float4_64>();
            auto z = Zero<Float4_64>();
            // d XYZ / d c_j: S'(x) t^(2 - j) per channel
            std::array<Float4_64, 3> dx{};
            std::array<Float4_64, 3> dy{};
            std::array<Float4_64, 3> dz{};
            for (auto block = Zero<ASizeT>(); block < FineBlocks; ++block)
            {
                const auto t = model.wavelengths[block];
                const auto argument = multiplyAdd(multiplyAdd(polynomial.c0, t, polynomial.c1), t, polynomial.c2);
                // 1 / sqrt(1 + x^2): the single precision root and quotient (correctly rounded, the same on every CPU),
                // refined by a Newton step to about 1e-14 (half the evaluation's time in double)
                const auto square = multiplyAdd(argument, argument, One<Float8_64>());
                const auto estimate = convert<Float8_64>(One<Float8_32>() / sqrt(convert<Float8_32>(square)));
                const auto rootInverse =
                    estimate * multiplyAdd(Float8_64(-0.5) * square, estimate * estimate, Float8_64(1.5));
                const auto spectrum = multiplyAdd(Half<Float8_64>() * argument, rootInverse, Half<Float8_64>());
                const auto slope = Half<Float8_64>() * rootInverse * rootInverse * rootInverse;
                const auto bySlope = std::array{slope * t * t, slope * t, slope};
                const auto& xWeights = model.xWeights[block];
                const auto& yWeights = model.yWeights[block];
                const auto& zWeights = model.zWeights[block];
                x = addProducts(spectrum, xWeights, x);
                y = addProducts(spectrum, yWeights, y);
                z = addProducts(spectrum, zWeights, z);
                for (auto j = Zero<ASizeT>(); j < 3; ++j)
                {
                    dx[j] = addProducts(bySlope[j], xWeights, dx[j]);
                    dy[j] = addProducts(bySlope[j], yWeights, dy[j]);
                    dz[j] = addProducts(bySlope[j], zWeights, dz[j]);
                }
            }
            const auto f = labFunction(sums(x, y, z), model.white);
            auto result = LabAndDerivatives{labOf(f.value), {}};
            for (auto j = Zero<ASizeT>(); j < 3; ++j)
            {
                // the chain rule: d Lab / d f times f's slopes times d XYZ / d c_j
                result.derivatives[j] = labTerms(f.slope * sums(dx[j], dy[j], dz[j]));
            }
            return result;
        }

        // A solution of the symmetric 3 x 3 system with the columns a0, a1 and a2 for g (Cramer's rule)
        [[nodiscard]] Float4_64 solve(
            const Float4_64& a0, const Float4_64& a1, const Float4_64& a2, const Float4_64& g
        ) noexcept
        {
            const auto c12 = cross3(a1, a2);
            return dots(c12, cross3(a2, a0), cross3(a0, a1), g) / dot3v(a0, c12);
        }

        struct Fit
        {
            Float4_64 coefficients;
            // the CIE76 difference of the spectrum's colour from the target's
            double difference;
        };

        [[nodiscard]] Fit fit(const ColourModel& model, const Float4_64& target, Float4_64 coefficients) noexcept
        {
            auto current = labAndDerivatives(model, coefficients);
            auto residual = zeroW(target - current.lab);
            auto cost = dot3(residual, residual);
            auto damping = 1e-3;
            for (auto step = 0; step < MaxSteps && cost > SolvedCost; ++step)
            {
                // the normal equations J^T J and J^T r, J's columns the derivatives
                const auto& [j0, j1, j2] = current.derivatives;
                const auto columns = std::array{dots(j0, j1, j2, j0), dots(j0, j1, j2, j1), dots(j0, j1, j2, j2)};
                const auto gradient = dots(j0, j1, j2, residual);
                auto improved = false;
                for (auto attempt = 0; attempt < MaxDampings && damping < 1e12; ++attempt)
                {
                    const auto change = solve(
                        columns[0] + Float4_64(damping, 0, 0, 0), columns[1] + Float4_64(0, damping, 0, 0),
                        columns[2] + Float4_64(0, 0, damping, 0), gradient
                    );
                    // with its derivatives at once: nearly every step is taken at its first damping
                    const auto candidate = zeroW(coefficients + change);
                    const auto next = labAndDerivatives(model, candidate);
                    const auto nextResidual = zeroW(target - next.lab);
                    const auto nextCost = dot3(nextResidual, nextResidual);
                    if (nextCost < cost)
                    {
                        coefficients = candidate;
                        current = next;
                        residual = nextResidual;
                        cost = nextCost;
                        damping = std::max(damping * 0.5, 1e-12);
                        improved = true;
                        break;
                    }
                    damping *= 10;
                }
                if (!improved)
                {
                    break;
                }
            }
            return {coefficients, std::sqrt(cost)};
        }

        [[nodiscard]] Float8_64 smoothstep(const Float8_64& x) noexcept
        {
            return x * x * (Float8_64(3) - x - x);
        }
    }

    const SigmoidTable& SigmoidTable::tables()
    {
        static const SigmoidTable instance;
        return instance;
    }

    SigmoidTable::SigmoidTable() : entries(3 * Resolution * Resolution * Resolution)
    {
        static_assert(Resolution == 64, "the brightness nodes in 8 blocks of 8, the blocks' last nodes in one Float8");
        const auto model = colourModel();
        std::array<Float8_64, Resolution / 8> nodes{};
        for (auto block = Zero<ASizeT>(); block < nodes.size(); ++block)
        {
            const auto k = Float8_64(static_cast<double>(block * 8)) + Float8_64(0, 1, 2, 3, 4, 5, 6, 7);
            nodes[block] = smoothstep(smoothstep(k / Float8_64(static_cast<double>(Resolution - 1))));
            brightnessBlocks[block] = inPrecision<Float8>(nodes[block]);
            blockLasts[block] = brightnessBlocks[block][7];
        }

        // each column (a table, a proportion of the other two channels) from node Resolution / 5 up and down, each
        // node from the one before
        constexpr auto Columns = static_cast<int>(3 * Resolution * Resolution);
        constexpr auto Start = Resolution / 5;
        std::vector<double> worst(Columns);
#pragma omp parallel for schedule(dynamic, 16)
        for (int column = 0; column < Columns; ++column)
        {
            const auto index = static_cast<ASizeT>(column);
            const auto largest = index / (Resolution * Resolution);
            const auto ySteps = static_cast<double>(index / Resolution % Resolution);
            const auto xSteps = static_cast<double>(index % Resolution);
            const auto scale = 1.0 / static_cast<double>(Resolution - 1);
            // the colour of brightness 1: the largest channel 1, the one after it x, the one after that y
            const auto after = xSteps * scale;
            const auto afterNext = ySteps * scale;
            const auto proportions = Float4_64(1, after, afterNext, 0);
            const auto table = Float4_64(static_cast<double>(largest));
            const auto rgb = select(
                table == Float4_64(2), yzxw(proportions),
                select(table == One<Float4_64>(), zxyw(proportions), proportions)
            );
            const auto xyz = multiplyAdd(
                xxxx(rgb), model.red, multiplyAdd(yyyy(rgb), model.green, zzzz(rgb) * model.blue)
            );
            auto columnWorst = 0.0;
            const auto solveNode = [&](const ASizeT k, const Float4_64& start)
            {
                const auto brightness = nodes[k / 8][k % 8];
                const auto result = fit(model, labOfXYZ(xyz * Float4_64(brightness), model), start);
                entries[((largest * Resolution + k) * Resolution + index / Resolution % Resolution) * Resolution +
                        index % Resolution] = inPrecision<Float4>(result.coefficients);
                if (brightness > MinCheckedBrightness)
                {
                    columnWorst = std::max(columnWorst, result.difference);
                }
                return result.coefficients;
            };
            // each node from the three before it, extrapolated
            const auto first = solveNode(Start, Zero<Float4_64>());
            auto earlier = first;
            auto before = first;
            auto coefficients = solveNode(Start + 1, first);
            for (auto k = Start + 2; k < Resolution; ++k)
            {
                const auto next = solveNode(k, (coefficients - before) * Float4_64(3) + earlier);
                earlier = before;
                before = coefficients;
                coefficients = next;
            }
            earlier = first;
            before = first;
            coefficients = solveNode(Start - 1, first);
            for (auto k = Start - 1; k-- > 0;)
            {
                const auto next = solveNode(k, (coefficients - before) * Float4_64(3) + earlier);
                earlier = before;
                before = coefficients;
                coefficients = next;
            }
            worst[index] = columnWorst;
        }
        worstDifference = std::ranges::max(worst);
    }

    Float4 SigmoidTable::coefficients(const Float4& rgb) const noexcept
    {
        const auto largest = argmax3(rgb);
        const auto brightness = max3v(rgb);
        // the channel after the largest one and the one after that (cyclically) per the largest, as x and y
        const auto blueLargest = zzzz(rgb) >= brightness;
        const auto greenLargest = yyyy(rgb) >= brightness;
        const auto rotated = select(blueLargest, rgb, select(greenLargest, zxyw(rgb), yzxw(rgb)));
        // (per the brightness first: within [0, 1] for the tiniest colours too)
        const auto position = rotated / brightness * Float4(static_cast<Float>(Resolution - 1));
        const auto cell = min(floor(position), Float4(static_cast<Float>(Resolution - 2)));
        const auto fraction = position - cell;
        const auto cells = convert<Int4>(cell);

        // the brightness's interval between its nodes: the nodes below it, less 1. The blocks whose last node lies
        // below it, then the nodes below it in the block after them: two comparisons instead of one per block (the
        // lookup took 12.3 ns instead of 10.0, its table addresses waiting for the count)
        const auto z = Float8(brightness);
        const auto blocks = static_cast<ASizeT>(bitCount(isNegative(blockLasts < z)));
        const auto inBlock = static_cast<ASizeT>(
            bitCount(isNegative(brightnessBlocks[std::min(blocks, Resolution / 8 - 1)] < z))
        );
        const auto k = std::min(std::max(blocks * 8 + inBlock, One<ASizeT>()) - One<ASizeT>(), Resolution - 2);
        const auto lower = Float4(brightnessNode(k));
        const auto between = (brightness - lower) / (Float4(brightnessNode(k + 1)) - lower);

        constexpr auto Row = Resolution;
        constexpr auto Slice = Resolution * Resolution;
        const auto* corner = entries.data() +
                             ((largest * Resolution + k) * Resolution + static_cast<ASizeT>(y(cells))) * Resolution +
                             static_cast<ASizeT>(x(cells));
        const auto alongX = xxxx(fraction);
        const auto alongY = yyyy(fraction);
        const auto nearSlice = mix(
            mix(corner[0], corner[1], alongX), mix(corner[Row], corner[Row + 1], alongX), alongY
        );
        const auto farSlice = mix(
            mix(corner[Slice], corner[Slice + 1], alongX), mix(corner[Slice + Row], corner[Slice + Row + 1], alongX),
            alongY
        );
        return mix(nearSlice, farSlice, between);
    }

    Float4 SigmoidTable::node(const ASizeT largest, const ASizeT brightness, const ASizeT y, const ASizeT x)
        const noexcept
    {
        return entries[((largest * Resolution + brightness) * Resolution + y) * Resolution + x];
    }

    Float SigmoidTable::brightnessNode(const ASizeT k) const noexcept
    {
        return brightnessBlocks[k / 8][k % 8];
    }

    double SigmoidTable::largestDifference() const noexcept
    {
        return worstDifference;
    }

    Float8 sigmoidSpectrum(const Float4& coefficients, const Float8& normalized) noexcept
    {
        const auto argument = multiplyAdd(
            multiplyAdd(Float8(xxxx(coefficients)), normalized, Float8(yyyy(coefficients))), normalized,
            Float8(zzzz(coefficients))
        );
        // S's tail on either side, 1/2 - |x| / (2 r) = 1 / (2 r (r + |x|)): without the cancellation of the difference,
        // which keeps a dark spectrum's digits (S = 1e-6 was off by 3 % in single precision)
        const auto root = sqrt(multiplyAdd(argument, argument, One<Float8>()));
        const auto tail = Half<Float8>() / (root * (root + abs(argument)));
        return select(argument < Zero<Float8>(), tail, One<Float8>() - tail);
    }
}
