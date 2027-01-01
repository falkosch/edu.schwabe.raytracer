#include "raytracerui_tests.h"

#include <PaintGate.h>

#include <algorithm>
#include <functional>

namespace raytracerui::test
{
    TEST_CLASS (PaintGateTest)
    {
        public
        :
        TEST_METHOD(onePaintAfterTheOtherRuns)
        {
            PaintGate gate;
            Assert::IsTrue(gate.enter(), L"the first", LINE_INFO());
            Assert::IsFalse(gate.leave(), L"nothing asked for meanwhile", LINE_INFO());
            Assert::IsTrue(gate.enter(), L"the second", LINE_INFO());
            Assert::IsFalse(gate.leave(), L"nothing again", LINE_INFO());
        }

        // A window whose frame runs its messages, as a panel's file dialog does: the paints among them begin no frame
        // within the frame, and the window is painted once more after it, however many were refused
        TEST_METHOD(aPaintWithinAPaintWaitsForItsEnd)
        {
            PaintGate gate;
            auto frames = 0;
            auto deepest = 0;
            auto depth = 0;
            auto invalidated = 0;
            std::function<void(int)> paint = [&](const int nested)
            {
                if (!gate.enter())
                {
                    return;
                }
                ++frames;
                deepest = std::max(deepest, ++depth);
                for (auto message = 0; message < nested; ++message)
                {
                    paint(nested);
                }
                --depth;
                invalidated += gate.leave() ? 1 : 0;
            };
            paint(3);
            Assert::AreEqual(1, frames, L"one frame", LINE_INFO());
            Assert::AreEqual(1, deepest, L"none within it", LINE_INFO());
            Assert::AreEqual(1, invalidated, L"painted once more", LINE_INFO());
            paint(0);
            Assert::AreEqual(2, frames, L"the paint asked for", LINE_INFO());
            Assert::AreEqual(1, invalidated, L"and no further one", LINE_INFO());
        }
    };
}
