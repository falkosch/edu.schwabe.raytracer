#include "scenemodel_tests.h"

namespace scenemodel::test
{
    TEST_CLASS (ObjectModelTest)
    {
        public
        :
        TEST_METHOD(differsByItsTemperature)
        {
            const ObjectModel given;
            Assert::IsTrue(given == ObjectModel{}, L"the same", LINE_INFO());
            auto warm = given;
            warm.temperature.celsius = static_cast<Float>(20);
            Assert::IsTrue(warm != given, L"a temperature, also the air's", LINE_INFO());
            auto passing = warm;
            passing.temperature.conductance = static_cast<Float>(3);
            Assert::IsTrue(passing != warm, L"inside, not at the surface", LINE_INFO());
            auto part = given;
            part.material.heat.temperature = TemperatureModel{};
            Assert::IsTrue(part != given, L"a material's own", LINE_INFO());
            auto patterned = given;
            patterned.temperature.pattern = ChannelModel::image("checker");
            Assert::IsTrue(patterned != given, L"a pattern", LINE_INFO());
            auto span = given;
            span.temperature.span += One<Float>();
            Assert::IsTrue(span != given, L"another span", LINE_INFO());
        }

        TEST_METHOD(differsByItsPlants)
        {
            ObjectModel wooded;
            wooded.plants.emplace_back();
            Assert::IsTrue(wooded != ObjectModel{}, L"plants", LINE_INFO());
            auto denser = wooded;
            denser.plants[0].density += One<Float>();
            Assert::IsTrue(denser != wooded, L"more of them", LINE_INFO());
            auto stormy = wooded;
            stormy.storm.speed += One<Float>();
            Assert::IsTrue(stormy != wooded, L"a storm", LINE_INFO());
        }
    };
}
