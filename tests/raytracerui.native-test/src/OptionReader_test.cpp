#include "raytracerui_tests.h"

#include <OptionReader.h>

namespace raytracerui::test
{
    TEST_CLASS(OptionReaderTest)
    {
    public:
        TEST_METHOD(readsTheNumbersAfterTheNames)
        {
            OptionReader options;
            Assert::AreEqual(ASizeT{12}, options.count("--n=12", "--n=", 3), L"a count", LINE_INFO());
            Assert::AreEqual(Zero<ASizeT>(), options.count("--n=0", "--n=", 3), L"none", LINE_INFO());
            Assert::AreEqual(ASizeT{4294967295}, options.count("--n=4294967295", "--n=", 3), L"most", LINE_INFO());
            Assert::IsTrue(options.flag("--on=1", "--on=", false), L"on", LINE_INFO());
            Assert::IsFalse(options.flag("--on=0", "--on=", true), L"off", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(-1.5), options.number("--stops=-1.5", "--stops=", One<Float>()), L"a number",
                LINE_INFO()
            );
            Assert::AreEqual(
                Two<Float>(), options.number("--stops=+2", "--stops=", One<Float>()), L"with its sign", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.001), options.number("--stops=1e-3", "--stops=", One<Float>()), L"an exponent",
                LINE_INFO()
            );
            Assert::IsTrue(options.valid(), L"all read", LINE_INFO());
        }

        TEST_METHOD(keepsTheValueWhereTheOptionDoesntRead)
        {
            for (const std::string value : {"", "x", "-1", "1.5", "12x", " 12", "+3", "4294967296"})
            {
                OptionReader options;
                Assert::AreEqual(ASizeT{3}, options.count("--n=" + value, "--n=", 3), L"a count", LINE_INFO());
                Assert::IsFalse(options.valid(), L"not a count", LINE_INFO());
            }
            for (const std::string value : {"", "2", "on", "01", "true"})
            {
                OptionReader options;
                Assert::IsTrue(options.flag("--on=" + value, "--on=", true), L"a flag", LINE_INFO());
                Assert::IsFalse(options.valid(), L"not a flag", LINE_INFO());
            }
            for (const std::string value : {"", "x", "1,5", "nan", "inf", "1e999", "2 "})
            {
                OptionReader options;
                Assert::AreEqual(
                    One<Float>(), options.number("--stops=" + value, "--stops=", One<Float>()), L"a number", LINE_INFO()
                );
                Assert::IsFalse(options.valid(), L"not a number", LINE_INFO());
            }
        }

        TEST_METHOD(anotherOptionsRefusalCountsToo)
        {
            OptionReader options;
            options.refuse();
            Assert::AreEqual(ASizeT{12}, options.count("--n=12", "--n=", 3), L"reads on", LINE_INFO());
            Assert::IsFalse(options.valid(), L"refused", LINE_INFO());
        }
    };
}
