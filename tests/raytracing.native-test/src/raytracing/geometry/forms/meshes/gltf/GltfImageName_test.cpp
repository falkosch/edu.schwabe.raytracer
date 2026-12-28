#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/gltf/GltfImageName.h>

namespace raytracer::test
{
    TEST_CLASS(GltfImageNameTest)
    {
    public:
        TEST_METHOD(namesAFilesImageByItsIndex)
        {
            Assert::AreEqual(
                std::string("chair.glb#12"), GltfImageName{"chair.glb", 12}.text(), L"written", LINE_INFO()
            );
            for (const auto* const file : {"chair.glb", "old/chair #2.GLTF"})
            {
                const auto read = GltfImageName::of(GltfImageName{file, 3}.text());
                Assert::IsTrue(read.has_value(), L"read again", LINE_INFO());
                Assert::AreEqual(std::string(file), read->file, L"the file", LINE_INFO());
                Assert::AreEqual(ASizeT{3}, read->image, L"the image", LINE_INFO());
            }
            for (const auto* const other :
                 {"chair.glb", "chair.glb#", "chair.glb#x", "chair.glb#1x", "chair.glb#-1", "chair.png#1", "#1",
                  ".glb#1", "chair.glb#99999999999999999999999", ""})
            {
                Assert::IsFalse(GltfImageName::of(other).has_value(), L"another name", LINE_INFO());
            }
        }
    };
}
