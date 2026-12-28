#include "rgba_png.h"

#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace raytracer::test
{
    namespace
    {
        using Bytes = std::vector<unsigned char>;

        void append(Bytes& bytes, const std::uint32_t value)
        {
            for (const auto shift : {24, 16, 8, 0})
            {
                bytes.push_back(static_cast<unsigned char>(value >> shift));
            }
        }

        // A chunk: its size, type, data and their CRC-32
        void appendChunk(Bytes& png, const std::string_view type, const Bytes& data)
        {
            append(png, static_cast<std::uint32_t>(data.size()));
            const auto start = png.size();
            png.insert(png.end(), type.begin(), type.end());
            png.insert(png.end(), data.begin(), data.end());
            std::uint32_t crc = 0xFFFFFFFF;
            for (auto at = start; at < png.size(); ++at)
            {
                crc ^= png[at];
                for (auto bit = 0; bit < 8; ++bit)
                {
                    crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
                }
            }
            append(png, ~crc);
        }
    }

    std::vector<unsigned char>
    rgbaPNG(const unsigned width, const unsigned height, const std::vector<unsigned char>& rgba)
    {
        // the rows, each after its filter (none), in one stored block of a zlib stream
        Bytes rows;
        for (unsigned row = 0; row < height; ++row)
        {
            rows.push_back(0);
            const auto first = rgba.begin() + 4 * row * width;
            rows.insert(rows.end(), first, first + 4 * width);
        }
        const auto size = static_cast<std::uint32_t>(rows.size());
        Bytes stream{0x78, 0x01, 0x01};
        for (const auto part : {size, size >> 8, ~size, ~size >> 8})
        {
            stream.push_back(static_cast<unsigned char>(part));
        }
        std::uint32_t low = 1;
        std::uint32_t high = 0;
        for (const auto value : rows)
        {
            stream.push_back(value);
            low = (low + value) % 65521;
            high = (high + low) % 65521;
        }
        append(stream, high << 16 | low);

        Bytes png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        Bytes header;
        append(header, width);
        append(header, height);
        // 8 bits per channel, red, green, blue and alpha
        header.insert(header.end(), {8, 6, 0, 0, 0});
        appendChunk(png, "IHDR", header);
        appendChunk(png, "IDAT", stream);
        appendChunk(png, "IEND", {});
        return png;
    }
}
