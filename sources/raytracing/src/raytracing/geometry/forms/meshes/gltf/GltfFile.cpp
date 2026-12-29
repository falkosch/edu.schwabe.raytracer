#include "GltfFile.h"
#include "decode_base64.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>

namespace raytracer
{
    using namespace vectorization;

    namespace
    {
        // A .glb file: its magic number and version, its size; then its chunks, each with its size and type
        constexpr std::uint32_t GlbMagic = 0x46546C67;
        constexpr std::uint32_t JsonChunk = 0x4E4F534A;
        constexpr std::uint32_t BinaryChunk = 0x004E4942;

        // The numbers of a .glb file, little-endian as the processors this runs on
        template <std::size_t Count>
        [[nodiscard]] bool readNumbers(std::ifstream& file, std::array<std::uint32_t, Count>& numbers)
        {
            file.read(reinterpret_cast<char*>(numbers.data()), sizeof(numbers));
            return file.gcount() == sizeof(numbers);
        }

        // A URI without what may surround it, and none of the characters that don't belong in one
        [[nodiscard]] std::string trimmed(std::string_view uri)
        {
            const auto outside = [](const char c) { return static_cast<unsigned char>(c) <= 0x20; };
            while (!uri.empty() && outside(uri.front()))
            {
                uri.remove_prefix(1);
            }
            while (!uri.empty() && outside(uri.back()))
            {
                uri.remove_suffix(1);
            }
            std::string kept{uri};
            std::erase_if(kept, [](const char c) { return c == '\t' || c == '\n' || c == '\r'; });
            return kept;
        }

        // Whether it starts with a scheme ("data:", "https:"; a drive's letter reads as one too)
        [[nodiscard]] bool hasScheme(const std::string_view uri) noexcept
        {
            const auto end = uri.find_first_of(":/?#");
            return end != std::string_view::npos && end > 0 && uri[end] == ':';
        }

        [[nodiscard]] int hexDigit(const char c) noexcept
        {
            return c >= '0' && c <= '9'   ? c - '0'
                   : c >= 'a' && c <= 'f' ? c - 'a' + 10
                   : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                          : -1;
        }

        [[nodiscard]] std::u8string percentDecoded(const std::string_view uri)
        {
            std::u8string decoded;
            decoded.reserve(uri.size());
            for (std::size_t at = 0; at < uri.size(); ++at)
            {
                const auto high = uri[at] == '%' && at + 2 < uri.size() ? hexDigit(uri[at + 1]) : -1;
                const auto low = high >= 0 ? hexDigit(uri[at + 2]) : -1;
                if (low >= 0)
                {
                    decoded.push_back(static_cast<char8_t>(16 * high + low));
                    at += 2;
                    continue;
                }
                decoded.push_back(static_cast<char8_t>(uri[at]));
            }
            return decoded;
        }
    }

    std::optional<GltfFile> GltfFile::open(const std::string& filename, std::string& error)
    {
        GltfFile gltf;
        gltf.path = std::filesystem::path{filename};
        std::ifstream file{gltf.path, std::ios::binary};
        std::error_code failure;
        const auto fileSize = std::filesystem::file_size(gltf.path, failure);
        if (!file || failure)
        {
            error = "it doesn't open";
            return std::nullopt;
        }

        std::string text;
        std::array<std::uint32_t, 3> header{};
        if (readNumbers(file, header) && header[0] == GlbMagic)
        {
            if (header[1] != 2)
            {
                error = "a binary glTF file of version " + std::to_string(header[1]) + ", not 2";
                return std::nullopt;
            }
            // the JSON comes first, then the binary chunk, if any; others are skipped
            std::uint64_t at = sizeof(header);
            std::array<std::uint32_t, 2> chunk{};
            for (auto index = 0; at + sizeof(chunk) <= fileSize; ++index)
            {
                file.seekg(static_cast<std::streamoff>(at));
                if (!readNumbers(file, chunk))
                {
                    break;
                }
                at += sizeof(chunk);
                if (at + chunk[0] > fileSize)
                {
                    error = "a chunk ends beyond the end of the file";
                    return std::nullopt;
                }
                if (index == 0)
                {
                    if (chunk[1] != JsonChunk)
                    {
                        error = "its first chunk isn't JSON";
                        return std::nullopt;
                    }
                    text.resize(chunk[0]);
                    file.read(text.data(), static_cast<std::streamsize>(text.size()));
                }
                else if (chunk[1] == BinaryChunk)
                {
                    gltf.chunkStart = at;
                    gltf.chunkSize = chunk[0];
                    break;
                }
                at += chunk[0];
            }
        }
        else
        {
            file.clear();
            file.seekg(0);
            text.resize(static_cast<std::size_t>(fileSize));
            file.read(text.data(), static_cast<std::streamsize>(text.size()));
            text.resize(static_cast<std::size_t>(file.gcount()));
        }

        // without a byte order mark
        std::string_view json{text};
        if (json.starts_with("\xEF\xBB\xBF"))
        {
            json.remove_prefix(3);
        }
        boost::json::parse_options options;
        options.max_depth = 256;
        boost::system::error_code syntax;
        auto value = boost::json::parse(json, syntax, {}, options);
        if (syntax || !value.is_object())
        {
            error = "it isn't JSON of a glTF file" + (syntax ? ": " + syntax.message() : std::string{});
            return std::nullopt;
        }
        gltf.json = std::move(value.as_object());

        const auto* const asset = object(gltf.json, "asset");
        const auto version = asset ? string(*asset, "version") : std::nullopt;
        if (!version || !version->starts_with("2."))
        {
            error = version ? "glTF of version " + std::string{*version} + ", not 2" : "it names no glTF version";
            return std::nullopt;
        }
        return gltf;
    }

    const GltfFile::Object& GltfFile::root() const noexcept
    {
        return json;
    }

    const GltfFile::Object* GltfFile::element(const std::string_view of, const ASizeT index) const noexcept
    {
        const auto* const elements = array(json, of);
        return elements && index < elements->size() ? (*elements)[index].if_object() : nullptr;
    }

    bool GltfFile::readView(
        const ASizeT view, const std::uint64_t offset, const std::uint64_t size, std::vector<unsigned char>& bytes,
        std::string& error
    )
    {
        const auto* const described = element("bufferViews", view);
        const auto bufferIndex = described ? count(*described, "buffer") : std::nullopt;
        const auto* const buffer = bufferIndex ? element("buffers", *bufferIndex) : nullptr;
        const auto viewSize = described ? count(*described, "byteLength") : std::nullopt;
        const auto bufferSize = buffer ? count(*buffer, "byteLength") : std::nullopt;
        const auto viewStart = described ? GltfFile::offset(*described, "byteOffset") : std::nullopt;
        if (!viewSize || !bufferSize || !viewStart)
        {
            error = "its buffer view " + std::to_string(view) + " isn't there or has no buffer";
            return false;
        }
        // each at most MostCount: no sum wraps around
        const auto start = std::uint64_t{*viewStart};
        if (offset > *viewSize || size > *viewSize - offset || start + *viewSize > *bufferSize)
        {
            error = "its buffer view " + std::to_string(view) + " is too small for what it should hold";
            return false;
        }

        const auto uri = string(*buffer, "uri");
        if (!uri)
        {
            // the binary chunk is the first buffer's
            if (*bufferIndex != 0 || start + offset + size > chunkSize
                || !readRange(path, chunkStart + start + offset, size, bytes))
            {
                error = "its buffer " + std::to_string(*bufferIndex) + " has no such data";
                return false;
            }
            return true;
        }
        if (decoded.size() <= *bufferIndex)
        {
            decoded.resize(*bufferIndex + 1);
        }
        auto& data = decoded[*bufferIndex];
        // (a decoded buffer's URI, all of its data, isn't looked at again: hundreds of accessors read from one)
        if (const auto file = data.empty() ? relativePath(*uri) : std::nullopt)
        {
            if (!readRange(path.parent_path() / *file, start + offset, size, bytes))
            {
                error = "its buffer '" + std::string{*uri} + "' doesn't read, or is too short";
                return false;
            }
            return true;
        }
        if (data.empty() && !readUri(*uri, {}, data, error))
        {
            return false;
        }
        if (start + offset + size > data.size())
        {
            error = "its buffer " + std::to_string(*bufferIndex) + " is shorter than it says";
            return false;
        }
        const auto first = data.begin() + static_cast<std::ptrdiff_t>(start + offset);
        bytes.insert(bytes.end(), first, first + static_cast<std::ptrdiff_t>(size));
        return true;
    }

    bool GltfFile::readView(const ASizeT view, std::vector<unsigned char>& bytes, std::string& error)
    {
        const auto* const described = element("bufferViews", view);
        const auto size = described ? count(*described, "byteLength") : std::nullopt;
        return readView(view, 0, size.value_or(Zero<ASizeT>()), bytes, error);
    }

    bool GltfFile::readUri(
        const std::string_view uri, const std::string& fallbackFolder, std::vector<unsigned char>& bytes,
        std::string& error
    ) const
    {
        const auto readFile = [&bytes](const std::filesystem::path& file)
        {
            std::error_code failure;
            const auto size = std::filesystem::file_size(file, failure);
            return !failure && size <= MostCount && readRange(file, 0, size, bytes);
        };
        if (const auto file = relativePath(uri))
        {
            if (readFile(path.parent_path() / *file)
                || (!fallbackFolder.empty() && readFile(std::filesystem::path{fallbackFolder} / file->filename())))
            {
                return true;
            }
            error = "its file '" + std::string{uri} + "' doesn't read";
            return false;
        }
        const auto written = trimmed(uri);
        const auto comma = written.find(',');
        if (!written.starts_with("data:") || comma == std::string::npos)
        {
            error = "'" + written.substr(0, 64) + "' is neither a file beside it nor a data URI";
            return false;
        }
        if (!std::string_view{written}.substr(0, comma).ends_with(";base64")
            || !decodeBase64(std::string_view{written}.substr(comma + 1), bytes))
        {
            error = "a data URI isn't base64";
            return false;
        }
        return true;
    }

    bool GltfFile::readRange(
        const std::filesystem::path& file, const std::uint64_t offset, const std::uint64_t size,
        std::vector<unsigned char>& bytes
    )
    {
        std::ifstream stream{file, std::ios::binary};
        std::error_code failure;
        const auto fileSize = std::filesystem::file_size(file, failure);
        if (!stream || failure || offset > fileSize || size > fileSize - offset)
        {
            return false;
        }
        const auto before = bytes.size();
        bytes.resize(before + static_cast<std::size_t>(size));
        stream.seekg(static_cast<std::streamoff>(offset));
        stream.read(reinterpret_cast<char*>(bytes.data() + before), static_cast<std::streamsize>(size));
        return stream.gcount() == static_cast<std::streamsize>(size);
    }

    std::optional<std::filesystem::path> GltfFile::relativePath(const std::string_view uri)
    {
        auto written = trimmed(uri);
        std::ranges::replace(written, '\\', '/');
        if (written.empty() || written.front() == '/' || hasScheme(written))
        {
            return std::nullopt;
        }
        const auto file = std::filesystem::path{percentDecoded(written)}.lexically_normal();
        // also not by what the percent signs hid
        return file.has_root_path() ? std::nullopt : std::optional{file};
    }

    const GltfFile::Object* GltfFile::object(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        return value ? value->if_object() : nullptr;
    }

    const boost::json::array* GltfFile::array(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        return value ? value->if_array() : nullptr;
    }

    std::optional<std::string_view> GltfFile::string(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        const auto* const text = value ? value->if_string() : nullptr;
        return text ? std::optional<std::string_view>{std::string_view{text->data(), text->size()}} : std::nullopt;
    }

    std::optional<double> GltfFile::number(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        if (!value || !value->is_number())
        {
            return std::nullopt;
        }
        const auto read = value->is_double()  ? value->get_double()
                          : value->is_int64() ? static_cast<double>(value->get_int64())
                                              : static_cast<double>(value->get_uint64());
        return std::isfinite(read) ? std::optional{read} : std::nullopt;
    }

    bool GltfFile::flag(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        return value && value->is_bool() && value->get_bool();
    }

    std::optional<ASizeT> GltfFile::count(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        return value ? count(*value) : std::nullopt;
    }

    std::optional<ASizeT> GltfFile::count(const boost::json::value& value) noexcept
    {
        // some writers give whole numbers with a fraction of 0
        if (value.is_double())
        {
            const auto read = value.get_double();
            return read >= 0 && read <= static_cast<double>(MostCount) && read == std::floor(read)
                       ? std::optional{static_cast<ASizeT>(read)}
                       : std::nullopt;
        }
        if (value.is_int64())
        {
            const auto read = value.get_int64();
            return read >= 0 && static_cast<std::uint64_t>(read) <= MostCount ? std::optional{static_cast<ASizeT>(read)}
                                                                             : std::nullopt;
        }
        return std::nullopt;
    }

    std::optional<ASizeT> GltfFile::offset(const Object& of, const std::string_view key) noexcept
    {
        const auto* const value = of.if_contains(key);
        return value ? count(*value) : std::optional{Zero<ASizeT>()};
    }

    const GltfFile::Object* GltfFile::extension(const Object& of, const std::string_view name) noexcept
    {
        const auto* const extensions = object(of, "extensions");
        return extensions ? object(*extensions, name) : nullptr;
    }
}
