#pragma once

#include "../fog/WispNoise.h"
#include "../spectral/TabulatedSpectrum.h"

#include <vectorization.h>

#include <array>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // The stars of a seed, around a galaxy's plane: as many of each magnitude as the Earth's sky has (the Yale Bright
    // Star Catalogue to magnitude 6.5, the integrated starlight by magnitude and galactic latitude of Megill and Roach
    // 1961 beyond), no image and no list. A ray finds its stars by hashes: each magnitude has a grid of cells of one
    // solid angle, and a cell's hash says whether it holds a star, where, how bright and how hot. A star spreads over
    // the ray's angle, so that its light doesn't flicker and is the same at every resolution; stars too faint and too
    // many to be told apart at that angle show as the glow they add up to (the Milky Way), in which clouds of stars and
    // of dust lie. The light is relative to the sky's (SkyShader::WhiteIlluminance): beside a day's sky it is as faint
    // as it is outdoors, a star of magnitude 0 is 2.54e-6 lux.
    // The frame: +y the galaxy's north pole, +x towards its middle, the galactic longitude from there towards -z.
    class StarField
    {
    public:
        // The magnitudes: a level for each, from FirstMagnitude on
        static constexpr ASizeT Levels = 24;
        static constexpr int FirstMagnitude = -2;

        // galaxy: how much the stars gather around the galaxy's plane, from 0 (as many everywhere, no clouds) to 1 (as
        // in the Milky Way), with the same light in all
        StarField(UInt_32 seed, Float galaxy);

        // The radiance from a unit direction of the frame at the wavelengths (nm), the stars spread over the angle
        // (radians) of the ray that looks there; at least LeastSpread
        [[nodiscard]] Float8 radiance(const Float4& direction, Float spread, const Float8& wavelengths) const noexcept;

        // The light without single stars and clouds, for rays that gather light for a surface: they would find a star
        // once in a million, and then all of its light
        [[nodiscard]] Float8 glow(const Float4& direction, const Float8& wavelengths) const noexcept;

        // The luminance averaged over all directions, and its linear sRGB
        [[nodiscard]] Float meanLuminance() const noexcept;
        [[nodiscard]] Float4 meanRGB() const noexcept;

        // The luminance of the glow
        [[nodiscard]] Float glowLuminance(const Float4& direction) const noexcept;

        // Whether it has the stars of the seed and the galaxy
        [[nodiscard]] bool shows(UInt_32 seed, Float galaxy) const noexcept;

        // An arc minute, as the eye sees a star
        static constexpr auto LeastSpread = static_cast<Float>(2.9e-4);

    private:
        static constexpr ASizeT Blocks = Levels / Float8::SIZE;
        // The values over the height above the galaxy's plane: at 0, 1 / Heights, ... 1
        static constexpr ASizeT Heights = 64;
        static constexpr ASizeT Nodes = Heights + 1;
        static constexpr ASizeT Classes = 64;

        // 8 levels each: the rings of the grid from a pole to the plane, how many cells hold a star on average, a
        // star's light when it is the brightest of its level, the level's mean luminance, how much the clouds of stars
        // and dust show in it, and its seed
        struct Block
        {
            Float8 rings;
            Float8 occupied;
            Float8 brightest;
            Float8 mean;
            Float8 clouded;
            UInt8_32 seeds;
        };

        // The clouds of stars and of dust in the direction, a factor whose mean along a galactic latitude is 1, those
        // smaller than the spread smoothed away; without that mean's division: raw
        [[nodiscard]] Float clouds(const Float4& direction, Float spread) const noexcept;
        [[nodiscard]] Float rawClouds(const Float4& direction, Float spread) const noexcept;

        // Adds the light of the stars of 8 levels around the direction, those that the spread tells apart (shown: their
        // share, 0 to 1), times their factor, before it is spread
        void addStars(
            ASizeT block, const Float4& direction, Float spread, const Float8& shown, const Float8& factor,
            const Float8& wavelengths, Float8& sum
        ) const noexcept;

        UInt_32 seed;
        Float galaxy;
        std::array<Block, Blocks> blocks;
        // The density of stars per its mean: the levels of a block in the lanes, its nodes one after the other
        std::vector<Float8, AlignedAllocator<Float8>> densities;
        // The luminance of all levels from a block's on, that of what has no clouds and of what has them
        std::array<std::array<Float, Nodes>, Blocks + 1> plainGlow;
        std::array<std::array<Float, Nodes>, Blocks + 1> cloudedGlow;
        // One per the raw clouds' mean along the latitudes, from the south pole to the north's
        std::array<Float, Heights + Nodes> cloudScales;
        WispNoise noise;
        // The stars' temperatures (K), as many hot and cool ones as there are, and one per their spectra's luminance
        std::array<Float, Classes> temperatures;
        std::array<Float, Classes> spectrumScales;
        // The mean spectrum, its luminance 1
        spectral::TabulatedSpectrum spectrum;
        Float mean;
        Float4 rgb;
    };
}
