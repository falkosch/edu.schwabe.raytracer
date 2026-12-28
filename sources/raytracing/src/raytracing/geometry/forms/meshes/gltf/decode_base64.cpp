#include "decode_base64.h"

#include <array>
#include <cstdint>

namespace raytracer
{
    namespace
    {
        constexpr unsigned char NoDigit = 0xFF;

        // The value of each character, NoDigit for those that are none
        constexpr auto Digits = []
        {
            std::array<unsigned char, 256> digits{};
            digits.fill(NoDigit);
            constexpr std::string_view Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            for (std::size_t index = 0; index < Letters.size(); ++index)
            {
                digits[static_cast<unsigned char>(Letters[index])] = static_cast<unsigned char>(index);
            }
            digits['-'] = digits['+'];
            digits['_'] = digits['/'];
            return digits;
        }();
    }

    bool decodeBase64(std::string_view text, std::vector<unsigned char>& bytes)
    {
        for (auto padding = 0; padding < 2 && text.ends_with('='); ++padding)
        {
            text.remove_suffix(1);
        }
        if (text.size() % 4 == 1)
        {
            return false;
        }
        bytes.reserve(bytes.size() + text.size() / 4 * 3 + 2);
        std::uint32_t bits = 0;
        auto held = 0;
        for (const auto character : text)
        {
            const auto digit = Digits[static_cast<unsigned char>(character)];
            if (digit == NoDigit)
            {
                return false;
            }
            bits = bits << 6 | digit;
            held += 6;
            if (held >= 8)
            {
                held -= 8;
                bytes.push_back(static_cast<unsigned char>(bits >> held));
            }
        }
        return true;
    }
}
