#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace raytracer::test
{
    // The binary data of a glTF file for the tests: buffer views and accessors as they are added, all in one buffer
    struct GltfData
    {
        std::vector<unsigned char> bytes;
        std::vector<std::string> views;
        std::vector<std::string> accessors;

        // Adds a buffer view of the bytes (at a multiple of 4); its index. more: further members (", ...")
        int view(const std::vector<unsigned char>& data, const std::string& more = {});

        // Adds an accessor over a view of its own; its index
        int accessor(
            const std::string& type, int componentType, int count, const std::vector<unsigned char>& data,
            const std::string& more = {}
        );

        int floats(const std::string& type, const std::vector<float>& values);

        int indices(const std::vector<std::uint16_t>& values);

        // The JSON of a file with the data and the other members of its root ("\"nodes\": ..."). uri: where the buffer
        // is; empty: in the binary chunk
        [[nodiscard]] std::string json(const std::string& members, const std::string& uri) const;

        // A .gltf file with the data as a data URI
        [[nodiscard]] std::string embedded(const std::string& members) const;

        // A .glb file
        [[nodiscard]] std::string binary(const std::string& members) const;
    };

    // The bytes of the numbers
    template <typename Value>
    [[nodiscard]] std::vector<unsigned char> bytesOf(const std::vector<Value>& values)
    {
        const auto* const first = reinterpret_cast<const unsigned char*>(values.data());
        return {first, first + values.size() * sizeof(Value)};
    }

    // Writes a file as it is
    void writeBinary(const std::string& file, const std::string& content);
}
