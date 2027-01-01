#include "raytracerui_tests.h"

#include <render_pass_name.h>

#include <set>
#include <string>

namespace raytracerui::test
{
    TEST_CLASS(RenderPassNameTest)
    {
    public:
        // Every pass from the first to the last has a name of its own (a table of them had missed the photons')
        TEST_METHOD(everyPassHasItsName)
        {
            using Pass = raytracer::RenderProgress::Pass;
            std::set<std::string> names;
            const auto count = static_cast<UInt_32>(Pass::Done) + One<UInt_32>();
            for (auto pass = Zero<UInt_32>(); pass < count; ++pass)
            {
                const std::string name = renderPassName(static_cast<Pass>(pass));
                Assert::IsFalse(name.empty(), L"named", LINE_INFO());
                names.insert(name);
            }
            Assert::AreEqual(static_cast<ASizeT>(count), names.size(), L"each its own", LINE_INFO());
            Assert::AreEqual("water's nets of light", renderPassName(Pass::WaterNets), L"the water", LINE_INFO());
            Assert::AreEqual("caustics", renderPassName(Pass::CausticPhotons), L"the photons", LINE_INFO());
            Assert::AreEqual("denoising", renderPassName(Pass::Denoising), L"the last", LINE_INFO());
        }
    };
}
