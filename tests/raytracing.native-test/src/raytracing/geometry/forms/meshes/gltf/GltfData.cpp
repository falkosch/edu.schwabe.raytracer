#include "GltfData.h"

#include <fstream>
#include <string_view>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] std::string listOf(const std::vector<std::string>& elements)
        {
            std::string list;
            for (const auto& element : elements)
            {
                list += (list.empty() ? "" : ", ") + element;
            }
            return "[" + list + "]";
        }

        [[nodiscard]] std::string base64(const std::vector<unsigned char>& bytes)
        {
            constexpr std::string_view Digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string text;
            for (std::size_t at = 0; at < bytes.size(); at += 3)
            {
                const auto held = bytes.size() - at;
                const auto bits =
                    bytes[at] << 16 | (held > 1 ? bytes[at + 1] << 8 : 0) | (held > 2 ? bytes[at + 2] : 0);
                text += Digits[bits >> 18 & 63];
                text += Digits[bits >> 12 & 63];
                text += held > 1 ? Digits[bits >> 6 & 63] : '=';
                text += held > 2 ? Digits[bits & 63] : '=';
            }
            return text;
        }

        void append(std::string& file, const std::uint32_t value)
        {
            file.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }
    }

    int GltfData::view(const std::vector<unsigned char>& data, const std::string& more)
    {
        bytes.resize((bytes.size() + 3) / 4 * 4);
        views.push_back(
            "{\"buffer\": 0, \"byteOffset\": " + std::to_string(bytes.size()) + ", \"byteLength\": "
            + std::to_string(data.size()) + more + "}"
        );
        bytes.insert(bytes.end(), data.begin(), data.end());
        return static_cast<int>(views.size()) - 1;
    }

    int GltfData::accessor(
        const std::string& type, const int componentType, const int count, const std::vector<unsigned char>& data,
        const std::string& more
    )
    {
        accessors.push_back(
            "{\"bufferView\": " + std::to_string(view(data)) + ", \"type\": \"" + type + "\", \"componentType\": "
            + std::to_string(componentType) + ", \"count\": " + std::to_string(count) + more + "}"
        );
        return static_cast<int>(accessors.size()) - 1;
    }

    int GltfData::floats(const std::string& type, const std::vector<float>& values)
    {
        return accessor(type, 5126, static_cast<int>(values.size()) / (type.back() - '0'), bytesOf(values));
    }

    int GltfData::indices(const std::vector<std::uint16_t>& values)
    {
        return accessor("SCALAR", 5123, static_cast<int>(values.size()), bytesOf(values));
    }

    std::string GltfData::json(const std::string& members, const std::string& uri) const
    {
        return "{\"asset\": {\"version\": \"2.0\"}, \"buffers\": [{\"byteLength\": " + std::to_string(bytes.size())
            + (uri.empty() ? "" : ", \"uri\": \"" + uri + "\"") + "}], \"bufferViews\": " + listOf(views)
            + ", \"accessors\": " + listOf(accessors) + (members.empty() ? "" : ", " + members) + "}";
    }

    std::string GltfData::embedded(const std::string& members) const
    {
        return json(members, "data:application/octet-stream;base64," + base64(bytes));
    }

    std::string GltfData::binary(const std::string& members) const
    {
        auto text = json(members, {});
        text.resize((text.size() + 3) / 4 * 4, ' ');
        std::string data(bytes.begin(), bytes.end());
        data.resize((data.size() + 3) / 4 * 4);
        std::string file;
        append(file, 0x46546C67);
        append(file, 2);
        append(file, static_cast<std::uint32_t>(28 + text.size() + data.size()));
        append(file, static_cast<std::uint32_t>(text.size()));
        append(file, 0x4E4F534A);
        file += text;
        append(file, static_cast<std::uint32_t>(data.size()));
        append(file, 0x004E4942);
        return file + data;
    }

    void writeBinary(const std::string& file, const std::string& content)
    {
        std::ofstream out{file, std::ios::binary | std::ios::trunc};
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
}
