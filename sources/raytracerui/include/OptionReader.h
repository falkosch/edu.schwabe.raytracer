#pragma once

#include <vectorization.h>

#include <string>
#include <string_view>

namespace raytracerui
{
    using namespace vectorization;

    // Reads the numbers of command-line options (--name=<number>). What isn't a number as the option takes it is logged
    // and leaves the value it had; valid() then tells that the command line isn't what its writer meant (a script's
    // render, --exit-after-render, doesn't start with it).
    class OptionReader
    {
    public:
        // The whole number after the option's name, from 0 to the largest 32-bit one
        [[nodiscard]] ASizeT count(const std::string& argument, std::string_view option, ASizeT current);

        // 0 or 1 after the option's name
        [[nodiscard]] bool flag(const std::string& argument, std::string_view option, bool current);

        // The finite number after the option's name
        [[nodiscard]] Float number(const std::string& argument, std::string_view option, Float current);

        // Another option's value isn't one it takes
        void refuse() noexcept;

        [[nodiscard]] bool valid() const noexcept;

    private:
        bool allRead{true};

        void refuse(const std::string& argument, std::string_view expected);
    };
}
