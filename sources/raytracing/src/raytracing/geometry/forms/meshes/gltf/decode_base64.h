#pragma once

#include <string_view>
#include <vector>

namespace raytracer
{
    // Adds the bytes that a base64 text stands for (RFC 4648; the letters of URLs too, the padding may be missing) to
    // the end; false for a text with other characters in it or a length that no bytes give
    [[nodiscard]] bool decodeBase64(std::string_view text, std::vector<unsigned char>& bytes);
}
