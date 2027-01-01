#pragma once

#include <shading/ApertureShape.h>
#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Where the light of a point goes that the edge of a lens's opening bends: the far field of the opening, the
    // squared Fourier transform of its shape, as a filter over the image's pixels, for 8 wavelengths at once (a lane
    // each). What the filter keeps of the transform is its mean over the fringes, which are finer than a pixel and
    // differ by the wavelength: each edge of the opening sends light to both sides across itself, a ray that falls off
    // by the squared distance, and the rays of two parallel edges fall on each other (six blades: six rays, seven:
    // fourteen); a round opening sends it evenly all around, by the cube of the distance (the envelope of Airy's
    // pattern). The share of the light beyond a distance r is the opening's perimeter per pi times its area times the
    // phase there, whatever its shape, at most all of it.
    // (The terms beside the rays, by the fourth power of the distance, are left out.)
    class DiffractionKernel
    {
    public:
        using Weights = std::vector<Float8, AlignedAllocator<Float8>>;

        // The pixels of one row of the filter that take light, and their shares of the point's
        struct Row
        {
            std::vector<int> columns;
            Weights weights;
        };

        // phases: per wavelength, by how much the phase of the light from the opening's rim turns against that from
        // its middle from one pixel to the next: 2 pi times the opening's radius times the pixel's width per the
        // wavelength and the sensor's distance. reach: how many pixels away the filter reaches; the light beyond stays
        // in the middle
        DiffractionKernel(const shading::ApertureShape& aperture, const Float8& phases, ASizeT reach);

        // The shares of the light that go beyond the distance of one pixel, per wavelength: beyond r pixels it is
        // that per r (at most all)
        [[nodiscard]] static Float8 strengths(const shading::ApertureShape& aperture, const Float8& phases) noexcept;

        // How many rays a point of light shows: none for a round opening
        [[nodiscard]] static ASizeT rayCount(const shading::ApertureShape& aperture) noexcept;

        [[nodiscard]] ASizeT getReach() const noexcept;

        // The row so many rows up (negative: down), from -reach to reach
        [[nodiscard]] const Row& row(int up) const noexcept;

        // The share that leaves the middle pixel: all rows' weights together
        [[nodiscard]] Float8 scattered() const noexcept;

    private:
        void addRound(const Float8& strengths);
        void addRays(const shading::ApertureShape& aperture, const Float8& strengths);
        void add(int column, int up, const Float8& weight);

        ASizeT reach;
        std::vector<Row> rows;
        Float8 leaving;
    };
}
