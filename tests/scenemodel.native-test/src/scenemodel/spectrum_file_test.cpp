#include "scenemodel_tests.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <utility>

namespace scenemodel::test
{
    namespace
    {
        std::wstring wide(const std::string& text)
        {
            return {text.begin(), text.end()};
        }

        void assertError(
            const std::string_view text, const std::string& expected,
            const SpectrumQuantity quantity = SpectrumQuantity::Fraction
        )
        {
            const auto table = parseSpectrum(text, "test", quantity);
            Assert::IsFalse(table.has_value(), wide(std::string{text}).c_str(), LINE_INFO());
            Assert::IsTrue(table.error().find(expected) != std::string::npos, wide(table.error()).c_str(), LINE_INFO());
        }
    }

    TEST_CLASS (SpectrumFileTest)
    {
        public
        :
        // Commas, semicolons or white space between the columns, '#' comments, blank lines, CR LF
        TEST_METHOD(parsesColumnsAndComments)
        {
            const auto table = parseSpectrum(
                "# a reflectance\r\n400,0.25\r\n\r\n410; 0.5 # the middle\n 420\t0.75\n430 1e0\n", "name"
            );
            if (!table)
            {
                Assert::Fail(wide(table.error()).c_str(), LINE_INFO());
            }
            Assert::AreEqual(std::string{"name"}, table->file, L"named", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(400), table->first, L"first", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), table->step, L"step", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, table->values.size(), L"values", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), table->values[2], L"the third", LINE_INFO());
            Assert::AreEqual(One<Float>(), table->values[3], L"an exponent", LINE_INFO());

            // as spreadsheets save UTF-8
            const auto marked = parseSpectrum("\xEF\xBB\xBF" "400,0.25\n410,0.5\n", "marked");
            Assert::IsTrue(marked.has_value() && marked->values.size() == 2, L"a byte order mark", LINE_INFO());

            const auto single = parseSpectrum("555 0.5", "one");
            Assert::IsTrue(single.has_value() && single->values.size() == 1, L"a single value", LINE_INFO());
        }

        TEST_METHOD(reportsWhatIsWrong)
        {
            assertError("", "no values");
            assertError("# nothing\n", "no values");
            assertError("400\n", "line 1: expected a wavelength and a value");
            assertError("400,1,2\n", "line 1: expected a wavelength and a value");
            assertError("400,1\n410,x\n", "line 2: expected a wavelength and a value");
            assertError("400,1\n400,1\n", "line 2: the wavelengths must increase");
            assertError("410,1\n400,1\n", "line 2: the wavelengths must increase");
            assertError("400,1\n410,1\n430,1\n", "evenly spaced");
        }

        // A reflectance or transmittance is a fraction: a file in percent, which would reflect more light than
        // arrives, is refused with its line and value, as a negative value is; an emission has no upper bound
        TEST_METHOD(refusesValuesOutsideTheirQuantitysRange)
        {
            assertError("400,0.5\n410,45.2\n", "line 2: 45.2 is above 1");
            assertError("400,0.5\n410,45.2\n", "not in percent");
            assertError("400,-0.25\n410,0.5\n", "line 1: -0.25 is below 0");
            assertError("400,1\n410,-1e-3\n", "line 2: -0.001 is below 0", SpectrumQuantity::Power);
            Assert::IsTrue(parseSpectrum("400,0\n410,1\n", "bounds").has_value(), L"0 and 1 are within", LINE_INFO());
            const auto power = parseSpectrum("400,0\n410,117.8\n", "power", SpectrumQuantity::Power);
            Assert::IsTrue(power.has_value() && power->values[1] == static_cast<Float>(117.8), L"a power above 1",
                           LINE_INFO());
        }

        // The first comment line before the values names the spectrum, trimmed; none after a value
        TEST_METHOD(namesASpectrumByItsFirstCommentLine)
        {
            Assert::AreEqual(std::string{"TCS09 strong red"},
                             spectrumLabel("\n  #  TCS09 strong red \r\n# a source\n400,1\n"), L"trimmed", LINE_INFO());
            Assert::AreEqual(std::string{"named"}, spectrumLabel("#\n# named\n400,1\n"), L"an empty one skipped",
                             LINE_INFO());
            Assert::AreEqual(std::string{}, spectrumLabel("400,1 # a comment\n# too late\n410,1\n"), L"after a value",
                             LINE_INFO());
            Assert::AreEqual(std::string{}, spectrumLabel(""), L"nothing", LINE_INFO());
        }

        // The files of data/spectra: the CIE's test colour samples, 360 to 830 nm every 5 nm
        TEST_METHOD(readsTheSpectrumFilesOfTheDataDirectory)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto names = spectrumFiles();
            const auto table = loadSpectrumFile("cie-tcs09");
            const auto missing = loadSpectrumFile("no-such-spectrum");
            const auto label = spectrumFileLabel("cie-tcs09");
            const auto missingLabel = spectrumFileLabel("no-such-spectrum");
            std::filesystem::current_path(previous);

            Assert::IsTrue(std::ranges::is_sorted(names), L"sorted", LINE_INFO());
            for (const auto* name : {"cie-tcs01", "cie-tcs08", "cie-tcs14"})
            {
                Assert::IsTrue(std::ranges::find(names, name) != names.end(), wide(name).c_str(), LINE_INFO());
            }
            if (!table)
            {
                Assert::Fail(wide(table.error()).c_str(), LINE_INFO());
            }
            Assert::AreEqual(std::string{"cie-tcs09"}, (*table)->file, L"its name", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(360), (*table)->first, L"from 360 nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(5), (*table)->step, L"every 5 nm", LINE_INFO());
            Assert::AreEqual(ASizeT{95}, (*table)->values.size(), L"to 830 nm", LINE_INFO());
            Assert::AreEqual(std::string{"TCS09 strong red"}, label, L"its label", LINE_INFO());
            Assert::AreEqual(std::string{"no-such-spectrum"}, missingLabel, L"the name without a file", LINE_INFO());
            Assert::IsFalse(missing.has_value(), L"no file", LINE_INFO());
            Assert::IsTrue(missing.error().find("spectra/no-such-spectrum.csv") != std::string::npos,
                           wide(missing.error()).c_str(), LINE_INFO());
        }

        // The files of data/emissions: the CIE's daylight illuminants D50 (300 to 830 nm every nm), D55 and D75 (300
        // to 780 nm every 5 nm), of their chromaticities (CIE 015:2018, table 2: the 2 degree observer)
        TEST_METHOD(readsTheEmissionFilesOfTheDataDirectory)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto names = spectrumFiles(EmissionsDirectory);
            const auto d50 = loadSpectrumFile("cie-d50", EmissionsDirectory);
            const auto d55 = loadSpectrumFile("cie-d55", EmissionsDirectory);
            const auto d75 = loadSpectrumFile("cie-d75", EmissionsDirectory);
            const auto label = spectrumFileLabel("cie-d50", EmissionsDirectory);
            const auto elsewhere = loadSpectrumFile("cie-d50");
            std::filesystem::current_path(previous);

            for (const auto* name : {"cie-d50", "cie-d55", "cie-d75"})
            {
                Assert::IsTrue(std::ranges::find(names, name) != names.end(), wide(name).c_str(), LINE_INFO());
            }
            Assert::IsFalse(elsewhere.has_value(), L"not a spectrum of data/spectra", LINE_INFO());
            Assert::AreEqual(std::string{"D50 daylight, about 5000 K"}, label, L"its label", LINE_INFO());
            for (const auto* table : {&d50, &d55, &d75})
            {
                if (!*table)
                {
                    Assert::Fail(wide(table->error()).c_str(), LINE_INFO());
                }
            }
            Assert::AreEqual(static_cast<Float>(300), (*d50)->first, L"from 300 nm", LINE_INFO());
            Assert::AreEqual(One<Float>(), (*d50)->step, L"every nm", LINE_INFO());
            Assert::AreEqual(ASizeT{531}, (*d50)->values.size(), L"to 830 nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(5), (*d55)->step, L"every 5 nm", LINE_INFO());
            Assert::AreEqual(ASizeT{97}, (*d75)->values.size(), L"to 780 nm", LINE_INFO());
            const std::array expected{
                std::pair{&d50, Float2(static_cast<Float>(0.3457), static_cast<Float>(0.3585))},
                std::pair{&d55, Float2(static_cast<Float>(0.3324), static_cast<Float>(0.3474))},
                std::pair{&d75, Float2(static_cast<Float>(0.2990), static_cast<Float>(0.3149))},
            };
            for (const auto& [table, xy] : expected)
            {
                const auto xyY = xyzToXyY(emissionXYZ(*table->value()));
                Assert::AreEqual(x(xy), x(xyY), static_cast<Float>(1e-3), L"its x", LINE_INFO());
                Assert::AreEqual(y(xy), y(xyY), static_cast<Float>(1e-3), L"its y", LINE_INFO());
            }
        }
    };
}
