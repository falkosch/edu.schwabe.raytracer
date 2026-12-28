#include "raytracing/geometry/forms/meshes/gltf/GltfImageName.h"
#include "../../../../../stdafx.h"

#include <algorithm>
#include <charconv>

namespace raytracer
{
    namespace
    {
        // The end of a name without regard to its case (the ending in lower case)
        [[nodiscard]] bool endsWith(const std::string_view name, const std::string_view ending) noexcept
        {
            return name.size() > ending.size()
                && std::ranges::equal(name.substr(name.size() - ending.size()), ending, [](const char a, const char b)
                {
                    return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
                });
        }
    }

    std::string GltfImageName::text() const
    {
        return file + "#" + std::to_string(image);
    }

    std::optional<GltfImageName> GltfImageName::of(const std::string_view name)
    {
        const auto separator = name.rfind('#');
        if (separator == std::string_view::npos || !isGltfFile(name.substr(0, separator)))
        {
            return std::nullopt;
        }
        const auto digits = name.substr(separator + 1);
        auto image = Zero<ASizeT>();
        const auto [end, failure] = std::from_chars(digits.data(), digits.data() + digits.size(), image);
        if (digits.empty() || failure != std::errc{} || end != digits.data() + digits.size())
        {
            return std::nullopt;
        }
        return GltfImageName{std::string{name.substr(0, separator)}, image};
    }

    bool GltfImageName::isGltfFile(const std::string_view name) noexcept
    {
        return endsWith(name, ".gltf") || endsWith(name, ".glb");
    }
}
