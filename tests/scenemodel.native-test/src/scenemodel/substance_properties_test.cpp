#include "scenemodel_tests.h"

#include <scenemodel/substance_properties.h>

namespace scenemodel::test
{
    TEST_CLASS (SubstancePropertiesTest)
    {
        public
        :
        TEST_METHOD(everySubstanceKeepsAndConductsHeat)
        {
            for (auto index = 0; index <= static_cast<int>(Substance::Gold); ++index)
            {
                const auto made = substanceProperties(static_cast<Substance>(index));
                // from foam to silver, and from foam to water: nothing solid keeps more heat than water per volume
                Assert::IsTrue(made.conductivity >= static_cast<Float>(0.03), L"W / (m K), foam", LINE_INFO());
                Assert::IsTrue(made.conductivity < static_cast<Float>(430), L"W / (m K), silver", LINE_INFO());
                Assert::IsTrue(made.capacity >= static_cast<Float>(2e4) && made.capacity < static_cast<Float>(4.2e6),
                               L"J / (m^3 K)", LINE_INFO());
                Assert::IsTrue(made.emissivity > Zero<Float>() && made.emissivity < One<Float>(), L"emits",
                               LINE_INFO());
                Assert::IsTrue(made.thickness >= Zero<Float>() && made.thickness <= static_cast<Float>(5), L"mm",
                               LINE_INFO());
            }
        }

        TEST_METHOD(theyDifferAsTheySay)
        {
            const auto effusivity = [](const Substance substance)
            {
                const auto made = substanceProperties(substance);
                return std::sqrt(made.conductivity * made.capacity);
            };
            // what feels cold to the hand
            Assert::IsTrue(effusivity(Substance::Steel) > effusivity(Substance::Stone), L"steel", LINE_INFO());
            Assert::IsTrue(effusivity(Substance::Stone) > effusivity(Substance::Wood), L"stone", LINE_INFO());
            Assert::IsTrue(effusivity(Substance::Wood) > effusivity(Substance::Foam), L"wood", LINE_INFO());
            Assert::IsTrue(substanceProperties(Substance::Copper).emissivity < static_cast<Float>(0.1), L"polished",
                           LINE_INFO());
            Assert::AreEqual(Zero<Float>(), substanceProperties(Substance::Stone).thickness, L"solid", LINE_INFO());
            Assert::IsTrue(substanceProperties(Substance::Steel).thickness > Zero<Float>(), L"a sheet", LINE_INFO());
        }
    };
}
