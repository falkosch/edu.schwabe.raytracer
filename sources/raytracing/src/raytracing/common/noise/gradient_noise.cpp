#include "raytracing/common/noise/gradient_noise.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // what a step to the next cell along each axis adds to its number, before that is hashed
        constexpr UInt_32 StepX = 0x9e3779b1u;
        constexpr UInt_32 StepY = 0x85ebca77u;
        constexpr UInt_32 StepZ = 0xc2b2ae3du;

        // the slope along each axis takes 10 bits of a corner's hash
        constexpr UInt_32 SlopeBits = 1023u;
        constexpr auto SlopeScale = static_cast<Float>(2.0 / 1023.0);

        // The corner's slope in x, y, z, each from -1 to 1, and its plane at the point in w: (dx, dy, dz) is the way
        // from the corner to the point
        [[nodiscard]] Float4x8 corner(
            const UInt8_32& number, const Float8& dx, const Float8& dy, const Float8& dz
        ) noexcept
        {
            auto hash = number;
            hash ^= hash >> 15u;
            hash *= UInt8_32(0x2c1b3c6du);
            hash ^= hash >> 12u;
            hash *= UInt8_32(0x297a2d39u);
            const auto bits = UInt8_32(SlopeBits);
            const auto scale = Float8(SlopeScale);
            const auto one = One<Float8>();
            const auto x = convert<Float8>(hash >> 22u) * scale - one;
            const auto y = convert<Float8>((hash >> 12u) & bits) * scale - one;
            const auto z = convert<Float8>((hash >> 2u) & bits) * scale - one;
            return Float4x8(x, y, z, multiplyAdd(x, dx, multiplyAdd(y, dy, z * dz)));
        }

        // How much of the upper corner counts at a place between two, and how fast that grows
        [[nodiscard]] Float8 fade(const Float8& t) noexcept
        {
            const auto inner = multiplyAdd(
                multiplyAdd(t, Float8(static_cast<Float>(6)), Float8(static_cast<Float>(-15))), t,
                Float8(static_cast<Float>(10))
            );
            return t * t * t * inner;
        }

        [[nodiscard]] Float8 fadeGrowth(const Float8& t) noexcept
        {
            const auto rest = t * (t - One<Float8>());
            return Float8(static_cast<Float>(30)) * rest * rest;
        }
    }

    NoiseLanes gradientNoise(const Float3x8& points, const UInt8_32& seeds) noexcept
    {
        const auto cellsX = floor(points.soaX);
        const auto cellsY = floor(points.soaY);
        const auto cellsZ = floor(points.soaZ);
        const auto x = points.soaX - cellsX;
        const auto y = points.soaY - cellsY;
        const auto z = points.soaZ - cellsZ;
        const auto one = One<Float8>();

        // the numbers of the 8 corners (cells below 0 wrap around)
        const auto lowX = seeds ^ (convert<UInt8_32>(cellsX) * UInt8_32(StepX));
        const auto highX = seeds ^ ((convert<UInt8_32>(cellsX) + One<UInt8_32>()) * UInt8_32(StepX));
        const auto lowY = convert<UInt8_32>(cellsY) * UInt8_32(StepY);
        const auto highY = lowY + UInt8_32(StepY);
        const auto lowZ = convert<UInt8_32>(cellsZ) * UInt8_32(StepZ);
        const auto highZ = lowZ + UInt8_32(StepZ);

        const auto fadeX = fade(x);
        const auto fadeY = fade(y);
        const auto fadeZ = fade(z);

        // between the corners along x, then y, then z: the planes and their slopes (which are the gradient but for how
        // the corners' shares change), and what the planes grow by from each side to the other
        const auto alongX = [&](const UInt8_32& rest, const Float8& dy, const Float8& dz, Float8& growth)
        {
            const auto low = corner(lowX ^ rest, x, dy, dz);
            const auto high = corner(highX ^ rest, x - one, dy, dz);
            growth = high.soaW - low.soaW;
            return mix(low, high, fadeX);
        };
        const auto alongY = [&](const UInt8_32& rest, const Float8& dz, Float8& growthX, Float8& growthY)
        {
            Float8 lowGrowth, highGrowth;
            const auto low = alongX(lowY ^ rest, y, dz, lowGrowth);
            const auto high = alongX(highY ^ rest, y - one, dz, highGrowth);
            growthX = multiplyAdd(highGrowth - lowGrowth, fadeY, lowGrowth);
            growthY = high.soaW - low.soaW;
            return mix(low, high, fadeY);
        };
        Float8 lowGrowthX, lowGrowthY, highGrowthX, highGrowthY;
        const auto low = alongY(lowZ, z, lowGrowthX, lowGrowthY);
        const auto high = alongY(highZ, z - one, highGrowthX, highGrowthY);
        const auto growthX = multiplyAdd(highGrowthX - lowGrowthX, fadeZ, lowGrowthX);
        const auto growthY = multiplyAdd(highGrowthY - lowGrowthY, fadeZ, lowGrowthY);
        const auto growthZ = high.soaW - low.soaW;
        const auto planes = mix(low, high, fadeZ);
        return {
            planes.soaW,
            Float3x8(
                multiplyAdd(growthX, fadeGrowth(x), planes.soaX), multiplyAdd(growthY, fadeGrowth(y), planes.soaY),
                multiplyAdd(growthZ, fadeGrowth(z), planes.soaZ)
            )
        };
    }
}
