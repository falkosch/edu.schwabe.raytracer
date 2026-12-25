#pragma once

#include "Bitmap.h"
#include "EXRPixelType.h"
#include "FootprintLookups.h"
#include "TextureWrap.h"

#include <memory>
#include <string>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage final : public Image<Float4>
    {
    public:
        using VectorType = Float4;
        using SelectorFunction = VectorType (*const)(const VectorType&, const VectorType&);

    private:
        // The texels between which a lookup samples: the image itself or a level of its mip chain
        struct Level
        {
            Size2 resolution;

            // Width, height, width, height: the lanes of the texel corners in sampleBilinear
            Float4 resolutionf;
            Int4 resolutioni;

            // The coordinates of the last column and row in those lanes
            Float4 lastTexelf;
            Int4 lastTexeli;

            const VectorType* texels;

            Level() noexcept;

            Level(const Size2& resolution, const VectorType* texels) noexcept;

            [[nodiscard]] Float4 sampleBilinear(const Float4& texCoords, TextureWrap wrap) const noexcept;
        };

        Size2 resolution;

        std::unique_ptr<VectorType[]> data;

        Level baseLevel;

        // The levels below the image, each half the size of the one before (buildMipLevels), and their texels, one
        // level after the other
        std::vector<Level> mipLevels;
        std::unique_ptr<VectorType[]> mipTexels;

        void init();

    public:
        HDRImage();

        explicit HDRImage(const Size2& resolution);

        // Converts each pixel of the bitmap to [0, 1], decoded from sRGB to linear with srgbColorConversion; w is 0
        explicit HDRImage(const Bitmap& bitmap, bool srgbColorConversion = true);

        ~HDRImage() override;

        [[nodiscard]] VectorType* getData() noexcept;

        [[nodiscard]] const VectorType* getData() const noexcept;

        [[nodiscard]] VectorType& operator[](ASizeT index) noexcept override;

        [[nodiscard]] const VectorType& operator[](ASizeT index) const noexcept override;

        [[nodiscard]] const Size2 getResolution() const noexcept override;

        void minMax(
            VectorType& min, VectorType& max, SelectorFunction minSelector, SelectorFunction maxSelector
        ) const noexcept;

        void normalizeEachChannel() noexcept;

        void compressChannels() noexcept;

        // Texel i's center lies at (i + 0.5) / resolution, row 0 at the bottom (v = 0)
        [[nodiscard]] Float4
        sampleBilinear(const Float4& texCoords, TextureWrap wrap = TextureWrap::Repeat) const noexcept;

        // The most lookups along a footprint's longer axis (sampleFiltered)
        static constexpr auto MaxAnisotropy = FootprintLookups::MaxAnisotropy;

        // Builds the mip chain that sampleFiltered takes, down to one texel: each level half as wide and as high as
        // the one before (odd sizes rounded down), each texel the mean of the part of the level before that it covers
        // (2 x 2 texels, 3 along an odd size, weighed by how much of them it covers), so every level has the image's
        // mean. The texels as they are, linear light: not for an image that changes afterwards. A third more memory;
        // nothing to do where the image has it already
        void buildMipLevels();

        // The levels of the mip chain below the image itself (none before buildMipLevels), and a level's resolution
        // and texels, 0 the image
        [[nodiscard]] ASizeT getMipLevelCount() const noexcept;
        [[nodiscard]] Size2 getMipResolution(ASizeT level) const noexcept;
        [[nodiscard]] const VectorType* getMipData(ASizeT level) const noexcept;

        // The mean of the image over a footprint around the coordinates: an ellipse, given by how far two conjugate
        // diameters of it reach, (u1, v1) in x and y and (u2, v2) in z and w (a pixel's: its width along two directions
        // of the surface). Trilinear between the two mip levels whose texels are about as wide as the ellipse's shorter
        // diameter, at up to MaxAnisotropy places along its longer one (as graphics hardware filters anisotropically;
        // a longer ellipse takes wider texels). As sampleBilinear for a footprint of at most a texel, and for an image
        // without mip levels
        [[nodiscard]] Float4 sampleFiltered(
            const Float4& texCoords, const Float4& footprint, TextureWrap wrap = TextureWrap::Repeat
        ) const noexcept;

        // Saves x, y and z of each pixel (red, green, blue) as a Portable Float Map: PF, little-endian float32, the
        // bottom row first as in the image
        [[nodiscard]] bool saveAsPFM(const std::string& filename) const;

        // Loads a Portable Float Map, color (PF) or grayscale (Pf, into all three channels), of either byte order; w
        // is 0. The scale's magnitude is ignored. nullptr on failure
        [[nodiscard]] static std::unique_ptr<HDRImage> loadPFM(const std::string& filename);

        // Saves x, y and z of each pixel as a Radiance RGBE file (.hdr, saveRadianceHDR): about 1 % precision, 0 for
        // negative values, the top row first
        [[nodiscard]] bool saveAsHDR(const std::string& filename) const;

        // Loads a Radiance RGBE file (loadRadianceHDR): run-length encoded, flat and old-style run-length encoded
        // scanlines, any orientation; w is 0. nullptr on failure
        [[nodiscard]] static std::unique_ptr<HDRImage> loadHDR(const std::string& filename);

        // Saves x, y and z of each pixel as an OpenEXR file's R, G and B channels (saveEXR): half or 32-bit floats, ZIP
        // compressed, the top row first
        [[nodiscard]] bool saveAsEXR(const std::string& filename, EXRPixelType pixelType = EXRPixelType::Half) const;

        // Loads an OpenEXR file's R, G and B channels, or its only channel into all three (loadEXR); w is 0. nullptr on
        // failure
        [[nodiscard]] static std::unique_ptr<HDRImage> loadEXR(const std::string& filename);
    };
}
