#pragma once

#include <vectorization.h>

#include <boost/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    // A glTF 2.0 file's JSON and the bytes its buffers hold, read as they are asked for. Everything it hands out is
    // checked against the file: nothing that the JSON says is taken for granted. Only for the sources that read glTF
    // files (compiled with exceptions, as Boost.JSON throws where memory runs out)
    class GltfFile final
    {
    public:
        using Object = boost::json::object;

        // The largest number taken for an index, a count or a size in bytes: sums and products of two stay in 64 bits
        static constexpr std::uint64_t MostCount = std::uint64_t{1} << 31;

        // Reads the JSON of a .gltf or .glb file, by its content; nullopt, with the reason, where it isn't glTF 2.0
        [[nodiscard]] static std::optional<GltfFile> open(const std::string& filename, std::string& error);

        [[nodiscard]] const Object& root() const noexcept;

        // An element of one of the root's arrays ("nodes", "meshes", ...); nullptr where there is none
        [[nodiscard]] const Object* element(std::string_view array, vectorization::ASizeT index) const noexcept;

        // Adds the bytes of a buffer view to the end, those from the offset on: size of them. False, with the reason,
        // where the view or its buffer isn't there or is smaller
        [[nodiscard]] bool readView(
            vectorization::ASizeT view, std::uint64_t offset, std::uint64_t size, std::vector<unsigned char>& bytes,
            std::string& error
        );

        // The bytes of a buffer view, all of them
        [[nodiscard]] bool readView(vectorization::ASizeT view, std::vector<unsigned char>& bytes, std::string& error);

        // The bytes that a URI stands for: a data URI's own, or those of a file beside this one, which is looked for
        // by its name in the fallback folder where it isn't there (none if empty)
        [[nodiscard]] bool readUri(
            std::string_view uri, const std::string& fallbackFolder, std::vector<unsigned char>& bytes,
            std::string& error
        ) const;

        // The members of a JSON object, nullptr or nullopt where it has none of that name and type

        [[nodiscard]] static const Object* object(const Object& of, std::string_view key) noexcept;
        [[nodiscard]] static const boost::json::array* array(const Object& of, std::string_view key) noexcept;
        [[nodiscard]] static std::optional<std::string_view> string(const Object& of, std::string_view key) noexcept;
        [[nodiscard]] static std::optional<double> number(const Object& of, std::string_view key) noexcept;
        [[nodiscard]] static bool flag(const Object& of, std::string_view key) noexcept;
        // A whole number from 0 to MostCount
        [[nodiscard]] static std::optional<vectorization::ASizeT>
        count(const Object& of, std::string_view key) noexcept;
        [[nodiscard]] static std::optional<vectorization::ASizeT> count(const boost::json::value& value) noexcept;
        // An offset: 0 where the object has none, nullopt where it is no whole number from 0 to MostCount
        [[nodiscard]] static std::optional<vectorization::ASizeT>
        offset(const Object& of, std::string_view key) noexcept;
        // An extension of the object
        [[nodiscard]] static const Object* extension(const Object& of, std::string_view name) noexcept;

    private:
        // A file's bytes from the offset on, size of them, added to the end
        [[nodiscard]] static bool readRange(
            const std::filesystem::path& file, std::uint64_t offset, std::uint64_t size,
            std::vector<unsigned char>& bytes
        );

        // The file that a relative URI names; nullopt for other URIs
        [[nodiscard]] static std::optional<std::filesystem::path> relativePath(std::string_view uri);

        std::filesystem::path path;
        Object json;
        // A .glb file's binary chunk: where it starts and its size, 0 without one
        std::uint64_t chunkStart{};
        std::uint64_t chunkSize{};
        // The buffers of data URIs, decoded once
        std::vector<std::vector<unsigned char>> decoded;
    };
}
