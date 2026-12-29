#include "OptionReader.h"
#include "stdafx.h"

#include <logging.h>

#include <charconv>
#include <cmath>
#include <optional>

static const auto Log = logging::scope("Main");

namespace raytracerui
{
    namespace
    {
        // The number that all of the text is
        template <typename Number>
        [[nodiscard]] std::optional<Number> read(const std::string_view text) noexcept
        {
            Number value{};
            const auto* const end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, value);
            return error == std::errc{} && last == end ? std::optional(value) : std::nullopt;
        }

        [[nodiscard]] std::string_view valueOf(const std::string_view argument, const std::string_view option) noexcept
        {
            return argument.substr(option.size());
        }
    }

    ASizeT OptionReader::count(const std::string& argument, const std::string_view option, const ASizeT current)
    {
        if (const auto found = read<UInt_32>(valueOf(argument, option)))
        {
            return *found;
        }
        refuse(argument, "a whole number of at least 0");
        return current;
    }

    bool OptionReader::flag(const std::string& argument, const std::string_view option, const bool current)
    {
        const auto value = valueOf(argument, option);
        if (value == "0" || value == "1")
        {
            return value == "1";
        }
        refuse(argument, "0 or 1");
        return current;
    }

    Float OptionReader::number(const std::string& argument, const std::string_view option, const Float current)
    {
        auto value = valueOf(argument, option);
        if (value.starts_with('+'))
        {
            value.remove_prefix(1);
        }
        if (const auto found = read<Float>(value); found && std::isfinite(*found))
        {
            return *found;
        }
        refuse(argument, "a number");
        return current;
    }

    void OptionReader::refuse() noexcept
    {
        allRead = false;
    }

    bool OptionReader::valid() const noexcept
    {
        return allRead;
    }

    void OptionReader::refuse(const std::string& argument, const std::string_view expected)
    {
        allRead = false;
        Log.error([argument, what = std::string(expected)] { return "Ignoring " + argument + ": it takes " + what; });
    }
}
