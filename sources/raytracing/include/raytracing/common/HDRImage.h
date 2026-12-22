#pragma once

#include "Bitmap.h"
#include "EXRPixelType.h"
#include "TextureWrap.h"

#include <memory>
#include <string>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage final : public Image<Float4>
    {
    public:
        using VectorType = Float4;
        using SelectorFunction = VectorType (*const)(const VectorType&, const VectorType&);

    private:
        Size2 resolution;

        Float4 resolutionf;

        // The coordinates of the last column and row, (x, y) of resolutionf minus 1
        Float4 lastTexelf;

        // Width, height, width, height: the lanes of the texel corners in sampleBilinear
        Int4 resolutioni;

        // The last column and row in those lanes
        Int4 lastTexeli;

        std::unique_ptr<VectorType[]> data;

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
