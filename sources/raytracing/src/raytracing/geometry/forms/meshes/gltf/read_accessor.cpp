#include "read_accessor.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    namespace
    {
        // More elements than any memory holds, as those of an accessor without data (zeros) could be
        constexpr ASizeT MostElements = ASizeT{1} << 29;

        // Accessor.componentType
        enum class Component : std::uint32_t
        {
            Byte = 5120,
            UnsignedByte = 5121,
            Short = 5122,
            UnsignedShort = 5123,
            UnsignedInt = 5125,
            Float = 5126,
        };

        [[nodiscard]] std::optional<Component> componentOf(const GltfFile::Object& accessor)
        {
            const auto type = GltfFile::count(accessor, "componentType");
            for (const auto component : {Component::Byte, Component::UnsignedByte, Component::Short,
                                         Component::UnsignedShort, Component::UnsignedInt, Component::Float})
            {
                if (type == static_cast<ASizeT>(component))
                {
                    return component;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] constexpr std::size_t sizeOf(const Component component) noexcept
        {
            switch (component)
            {
            case Component::Byte:
            case Component::UnsignedByte: return 1;
            case Component::Short:
            case Component::UnsignedShort: return 2;
            default: return 4;
            }
        }

        // A number of the file's bytes, wherever they lie
        template <typename Value>
        [[nodiscard]] Value valueAt(const unsigned char* const bytes) noexcept
        {
            Value value;
            std::memcpy(&value, bytes, sizeof(value));
            return value;
        }

        // A component's value: an integer per its largest value where it is normalized, at least -1
        template <typename Value>
        [[nodiscard]] Float numberAt(const unsigned char* const bytes, const Float scale) noexcept
        {
            const auto value = static_cast<Float>(valueAt<Value>(bytes)) * scale;
            return scale == One<Float>() ? value : max(value, NegativeOne<Float>());
        }

        // An accessor's elements as the file has them, one after the other without gaps, the sparse ones in place
        [[nodiscard]] bool readElements(
            GltfFile& gltf, const ASizeT index, const GltfFile::Object& accessor, const std::size_t elementSize,
            const ASizeT count, std::vector<unsigned char>& bytes, std::string& error
        )
        {
            const auto fails = [&error, index](const char* const reason)
            {
                error = "its accessor " + std::to_string(index) + " " + reason;
                return false;
            };
            const auto offset = GltfFile::offset(accessor, "byteOffset");
            if (!offset)
            {
                return fails("has an offset that is no number of bytes");
            }
            if (const auto view = GltfFile::count(accessor, "bufferView"))
            {
                const auto* const described = gltf.element("bufferViews", *view);
                const auto given = described ? GltfFile::offset(*described, "byteStride") : std::nullopt;
                const auto stride = std::uint64_t{given.value_or(Zero<ASizeT>()) == 0 ? elementSize : *given};
                // the specification's strides end at 252; as far as this every product stays in 64 bits
                if (!given || stride < elementSize || stride > 65536)
                {
                    return fails("has elements that overlap");
                }
                if (!gltf.readView(*view, *offset, stride * (count - 1) + elementSize, bytes, error))
                {
                    return false;
                }
                if (stride != elementSize)
                {
                    for (auto element = One<ASizeT>(); element < count; ++element)
                    {
                        std::memmove(&bytes[element * elementSize], &bytes[element * stride], elementSize);
                    }
                    bytes.resize(count * elementSize);
                }
            }
            const auto* const sparse = GltfFile::object(accessor, "sparse");
            if (!sparse)
            {
                return !bytes.empty() || fails("has no data (or in a compression that isn't supported)");
            }
            // zeros, where it has no data but the sparse
            bytes.resize(count * elementSize);

            const auto replaced = GltfFile::count(*sparse, "count");
            const auto* const places = GltfFile::object(*sparse, "indices");
            const auto* const values = GltfFile::object(*sparse, "values");
            const auto placesView = places ? GltfFile::count(*places, "bufferView") : std::nullopt;
            const auto valuesView = values ? GltfFile::count(*values, "bufferView") : std::nullopt;
            const auto component = places ? componentOf(*places) : std::nullopt;
            const auto placesStart = places ? GltfFile::offset(*places, "byteOffset") : std::nullopt;
            const auto valuesStart = values ? GltfFile::offset(*values, "byteOffset") : std::nullopt;
            if (!replaced || !placesView || !valuesView || !component || !placesStart || !valuesStart
                || *replaced > count)
            {
                return fails("has incomplete sparse data");
            }
            const auto placeSize = sizeOf(*component);
            std::vector<unsigned char> placeBytes;
            std::vector<unsigned char> valueBytes;
            if (!gltf.readView(
                    *placesView, *placesStart, std::uint64_t{*replaced} * placeSize, placeBytes, error
                )
                || !gltf.readView(
                    *valuesView, *valuesStart, std::uint64_t{*replaced} * elementSize, valueBytes, error
                ))
            {
                return false;
            }
            for (auto entry = Zero<ASizeT>(); entry < *replaced; ++entry)
            {
                const auto* const at = &placeBytes[entry * placeSize];
                const auto place = placeSize == 1   ? std::uint32_t{*at}
                                   : placeSize == 2 ? std::uint32_t{valueAt<std::uint16_t>(at)}
                                                    : valueAt<std::uint32_t>(at);
                if (place >= count)
                {
                    return fails("has sparse data beyond its end");
                }
                std::memcpy(&bytes[place * elementSize], &valueBytes[entry * elementSize], elementSize);
            }
            return true;
        }
    }

    bool readVectors(
        GltfFile& gltf, const ASizeT accessor, const std::initializer_list<std::string_view> types,
        std::vector<Float4>& vectors, std::string& error
    )
    {
        const auto* const described = gltf.element("accessors", accessor);
        const auto type = described ? GltfFile::string(*described, "type") : std::nullopt;
        const auto component = described ? componentOf(*described) : std::nullopt;
        const auto count = described ? GltfFile::count(*described, "count") : std::nullopt;
        if (!type || !component || !count || *count == Zero<ASizeT>() || *count > MostElements
            || std::ranges::find(types, *type) == types.end())
        {
            error = "its accessor " + std::to_string(accessor) + " isn't there or not of the type that is needed";
            return false;
        }
        const auto components = static_cast<std::size_t>(type->back() - '0');
        const auto componentSize = sizeOf(*component);
        const auto elementSize = components * componentSize;
        std::vector<unsigned char> bytes;
        if (!readElements(gltf, accessor, *described, elementSize, *count, bytes, error))
        {
            return false;
        }

        const auto normalized = GltfFile::flag(*described, "normalized");
        const auto numberOf = [&]() -> Float (*)(const unsigned char*, Float) noexcept
        {
            switch (*component)
            {
            case Component::Byte: return &numberAt<std::int8_t>;
            case Component::UnsignedByte: return &numberAt<std::uint8_t>;
            case Component::Short: return &numberAt<std::int16_t>;
            case Component::UnsignedShort: return &numberAt<std::uint16_t>;
            case Component::UnsignedInt: return &numberAt<std::uint32_t>;
            default: return &numberAt<float>;
            }
        }();
        const auto scale = [&]
        {
            if (!normalized)
            {
                return One<Float>();
            }
            switch (*component)
            {
            case Component::Byte: return static_cast<Float>(1.0 / 127);
            case Component::UnsignedByte: return static_cast<Float>(1.0 / 255);
            case Component::Short: return static_cast<Float>(1.0 / 32767);
            case Component::UnsignedShort: return static_cast<Float>(1.0 / 65535);
            default: return One<Float>();
            }
        }();
        vectors.resize(*count);
        for (auto element = Zero<ASizeT>(); element < *count; ++element)
        {
            const auto* const at = &bytes[element * elementSize];
            std::array<Float, 4> values{};
            for (std::size_t lane = 0; lane < components; ++lane)
            {
                values[lane] = numberOf(at + lane * componentSize, scale);
            }
            vectors[element] = Float4(values[0], values[1], values[2], values[3]);
        }
        return true;
    }

    bool readIndices(
        GltfFile& gltf, const ASizeT accessor, std::vector<std::uint32_t>& indices, std::string& error
    )
    {
        const auto* const described = gltf.element("accessors", accessor);
        const auto component = described ? componentOf(*described) : std::nullopt;
        const auto count = described ? GltfFile::count(*described, "count") : std::nullopt;
        if (!count || *count == Zero<ASizeT>() || *count > MostElements
            || GltfFile::string(*described, "type") != "SCALAR"
            || (component != Component::UnsignedByte && component != Component::UnsignedShort
                && component != Component::UnsignedInt))
        {
            error = "its accessor " + std::to_string(accessor) + " isn't there or holds no indices";
            return false;
        }
        const auto size = sizeOf(*component);
        std::vector<unsigned char> bytes;
        if (!readElements(gltf, accessor, *described, size, *count, bytes, error))
        {
            return false;
        }
        indices.resize(*count);
        for (auto element = Zero<ASizeT>(); element < *count; ++element)
        {
            const auto* const at = &bytes[element * size];
            indices[element] = size == 1   ? std::uint32_t{*at}
                               : size == 2 ? std::uint32_t{valueAt<std::uint16_t>(at)}
                                           : valueAt<std::uint32_t>(at);
        }
        return true;
    }
}
