#include "raytracing/shading/color/palette_color.h"

#include "raytracing/shading/spectral/conversion.h"

#include <array>

namespace raytracer::color
{
    namespace
    {
        constexpr ASizeT Steps = 8;

        using Colors = std::array<Float4, Steps + 1>;

        [[nodiscard]] Float4 encoded(const Float_64 red, const Float_64 green, const Float_64 blue) noexcept
        {
            return Float4(static_cast<Float>(red), static_cast<Float>(green), static_cast<Float>(blue), One<Float>());
        }

        // From black to the colour, whose hue every value keeps
        [[nodiscard]] Colors shadesOf(const Float4& color) noexcept
        {
            Colors colors;
            for (auto step = Zero<ASizeT>(); step <= Steps; ++step)
            {
                colors[step] = oneW(color * Float4(static_cast<Float>(step) / static_cast<Float>(Steps)));
            }
            return colors;
        }

        // A phosphor's light by its chromaticity (CIE 1931), as bright as the display shows it: what the display can't
        // show of its saturation is left out
        [[nodiscard]] Float4 phosphor(const Float_64 x, const Float_64 y) noexcept
        {
            const auto light = max(
                zeroW(spectral::xyzToDisplayRGB(Float4(
                    static_cast<Float>(x / y), One<Float>(), static_cast<Float>((1 - x - y) / y), Zero<Float>()
                )).value),
                Zero<Float4>()
            );
            const auto brightest = max(max(xxxx(light), yyyy(light)), zzzz(light));
            // (the display's power, which agx() encodes for)
            return pow(light / brightest, reciprocal(static_cast<Float>(2.2)));
        }

        [[nodiscard]] Colors reversed(const Colors& colors) noexcept
        {
            Colors turned;
            for (auto step = Zero<ASizeT>(); step <= Steps; ++step)
            {
                turned[step] = colors[Steps - step];
            }
            return turned;
        }

        [[nodiscard]] std::array<Colors, Palettes> buildPalettes() noexcept
        {
            const auto greys = shadesOf(One<Float4>());
            return {
                greys, reversed(greys),
                // P43 (Gd2O2S:Tb) and P45 (Y2O2S:Tb)
                shadesOf(phosphor(0.334, 0.561)), shadesOf(phosphor(0.269, 0.311)),
                Colors{
                    encoded(0, 0, 0.02), encoded(0.12, 0, 0.42), encoded(0.36, 0, 0.60), encoded(0.62, 0.02, 0.60),
                    encoded(0.82, 0.17, 0.40), encoded(0.93, 0.37, 0.09), encoded(0.98, 0.59, 0),
                    encoded(1, 0.82, 0.20), encoded(1, 1, 0.96)
                },
                Colors{
                    encoded(0, 0, 0.18), encoded(0.05, 0.10, 0.72), encoded(0, 0.45, 0.98), encoded(0, 0.80, 0.80),
                    encoded(0.10, 0.80, 0.20), encoded(0.80, 0.90, 0), encoded(1, 0.55, 0), encoded(0.90, 0.10, 0.05),
                    encoded(1, 0.92, 0.92)
                }
            };
        }
    }

    Float4 paletteColor(const Palette palette, const Float value) noexcept
    {
        static const auto Tables = buildPalettes();
        const auto& colors = Tables[static_cast<ASizeT>(palette)];
        // (no number is black: it compares false)
        const auto position =
            value > Zero<Float>() ? min(value, One<Float>()) * static_cast<Float>(Steps) : Zero<Float>();
        const auto step = min(static_cast<ASizeT>(position), Steps - One<ASizeT>());
        const auto& lower = colors[step];
        return lower + (colors[step + One<ASizeT>()] - lower) * Float4(position - static_cast<Float>(step));
    }
}
