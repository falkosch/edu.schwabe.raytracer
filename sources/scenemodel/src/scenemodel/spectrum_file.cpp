#include "scenemodel/spectrum_file.h"
#include "../stdafx.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <sstream>

namespace scenemodel
{
    namespace
    {
        // How far a wavelength may lie from its place on the even steps, per step
        constexpr auto StepTolerance = static_cast<Float>(1e-4);

        [[nodiscard]] bool isSeparator(const char c) noexcept
        {
            return c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\r';
        }

        // The numbers of a line, as far as they read
        [[nodiscard]] std::vector<double> numbersOf(std::string_view line)
        {
            std::vector<double> numbers;
            while (!line.empty())
            {
                const auto start = std::ranges::find_if_not(line, isSeparator);
                line.remove_prefix(static_cast<ASizeT>(start - line.begin()));
                if (line.empty())
                {
                    break;
                }
                auto value = Zero<double>();
                const auto [end, error] = std::from_chars(line.data(), line.data() + line.size(), value);
                if (error != std::errc{} || (end != line.data() + line.size() && !isSeparator(*end)))
                {
                    return {};
                }
                numbers.push_back(value);
                line.remove_prefix(static_cast<ASizeT>(end - line.data()));
            }
            return numbers;
        }

        // The file's text, or nothing where it doesn't open
        [[nodiscard]] std::optional<std::string> readFile(const std::filesystem::path& path)
        {
            std::ifstream file{path, std::ios::binary};
            if (!file)
            {
                return std::nullopt;
            }
            std::ostringstream text;
            text << file.rdbuf();
            return text.str();
        }

        [[nodiscard]] std::filesystem::path spectrumPath(const std::string& name, const std::string_view directory)
        {
            return std::filesystem::path{directory} / (name + ".csv");
        }
    }

    std::expected<SpectrumTable, std::string>
    parseSpectrum(std::string_view text, std::string name, const SpectrumQuantity quantity)
    {
        std::vector<double> wavelengths;
        std::vector<Float> values;
        auto lineNumber = Zero<ASizeT>();
        // (the byte order mark that spreadsheets put before UTF-8)
        if (constexpr std::string_view ByteOrderMark = "\xEF\xBB\xBF"; text.starts_with(ByteOrderMark))
        {
            text.remove_prefix(ByteOrderMark.size());
        }
        while (!text.empty())
        {
            ++lineNumber;
            const auto newline = text.find('\n');
            auto line = text.substr(0, newline);
            text.remove_prefix(newline == std::string_view::npos ? text.size() : newline + 1);
            if (const auto comment = line.find('#'); comment != std::string_view::npos)
            {
                line = line.substr(0, comment);
            }
            if (std::ranges::all_of(line, isSeparator))
            {
                continue;
            }
            const auto numbers = numbersOf(line);
            if (numbers.size() != 2 || !std::isfinite(numbers[0]) || !std::isfinite(numbers[1]))
            {
                return std::unexpected("line " + std::to_string(lineNumber) + ": expected a wavelength and a value");
            }
            if (!wavelengths.empty() && !(numbers[0] > wavelengths.back()))
            {
                return std::unexpected("line " + std::to_string(lineNumber) + ": the wavelengths must increase");
            }
            if (numbers[1] < Zero<double>())
            {
                return std::unexpected(std::format("line {}: {:g} is below 0", lineNumber, numbers[1]));
            }
            if (quantity == SpectrumQuantity::Fraction && numbers[1] > One<double>())
            {
                return std::unexpected(std::format(
                    "line {}: {:g} is above 1 (a reflectance or transmittance is a fraction, not in percent)",
                    lineNumber, numbers[1]
                ));
            }
            wavelengths.push_back(numbers[0]);
            values.push_back(static_cast<Float>(numbers[1]));
        }
        if (values.empty())
        {
            return std::unexpected(std::string{"no values"});
        }
        // even steps: each wavelength where the first and the last put it
        const auto step = values.size() > 1
                              ? (wavelengths.back() - wavelengths.front()) / static_cast<double>(values.size() - 1)
                              : Zero<double>();
        for (auto index = Zero<ASizeT>(); index < wavelengths.size(); ++index)
        {
            const auto expected = wavelengths.front() + static_cast<double>(index) * step;
            if (std::abs(wavelengths[index] - expected) > static_cast<double>(StepTolerance) * step)
            {
                return std::unexpected(
                    std::format("the wavelengths must be evenly spaced ({:g} nm isn't)", wavelengths[index])
                );
            }
        }
        return SpectrumTable{
            std::move(name), static_cast<Float>(wavelengths.front()), static_cast<Float>(step), std::move(values)
        };
    }

    std::expected<std::shared_ptr<const SpectrumTable>, std::string>
    loadSpectrumFile(const std::string& name, const std::string_view directory)
    {
        const auto path = spectrumPath(name, directory);
        const auto text = readFile(path);
        if (!text)
        {
            return std::unexpected(path.generic_string() + ": not found");
        }
        auto table = parseSpectrum(
            *text, name, directory == EmissionsDirectory ? SpectrumQuantity::Power : SpectrumQuantity::Fraction
        );
        if (!table)
        {
            return std::unexpected(path.generic_string() + ": " + table.error());
        }
        return std::make_shared<const SpectrumTable>(std::move(*table));
    }

    std::vector<std::string> spectrumFiles(const std::string_view directory)
    {
        std::vector<std::string> names;
        std::error_code error;
        for (std::filesystem::directory_iterator entry{std::filesystem::path{directory}, error}, end; !error && entry != end;
             entry.increment(error))
        {
            if (entry->path().extension() == ".csv")
            {
                names.push_back(entry->path().stem().string());
            }
        }
        std::ranges::sort(names);
        return names;
    }

    std::string spectrumLabel(std::string_view text)
    {
        constexpr std::string_view Blank = " \t\r";
        while (!text.empty())
        {
            const auto newline = text.find('\n');
            auto line = text.substr(0, newline);
            text.remove_prefix(newline == std::string_view::npos ? text.size() : newline + 1);
            const auto start = line.find_first_not_of(Blank);
            if (start == std::string_view::npos)
            {
                continue;
            }
            if (line[start] != '#')
            {
                // a value comes first
                return {};
            }
            line.remove_prefix(start + 1);
            const auto first = line.find_first_not_of(Blank);
            if (first == std::string_view::npos)
            {
                // an empty comment line names nothing: the next one may
                continue;
            }
            const auto last = line.find_last_not_of(Blank);
            return std::string{line.substr(first, last - first + 1)};
        }
        return {};
    }

    std::string spectrumFileLabel(const std::string& name, const std::string_view directory)
    {
        const auto text = readFile(spectrumPath(name, directory));
        auto label = text ? spectrumLabel(*text) : std::string{};
        return label.empty() ? name : label;
    }
}
