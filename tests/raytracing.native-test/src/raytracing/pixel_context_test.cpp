#include "raytracing_tests.h"

#include <raytracing/pixel_context.h>

#include <bit>

namespace raytracer::test {
  TEST_CLASS(PixelContextTest) {
    // The contexts that the size x size pixels from (x0, y0) on take, as bits
    static UInt_32 contextsTaken(const int x0, const int y0, const int size, const ASizeT contexts) {
      auto taken = Zero<UInt_32>();
      for (auto py = y0; py < y0 + size; ++py) {
        for (auto px = x0; px < x0 + size; ++px) {
          taken |= One<UInt_32>() << pixelContext(Size2(px, py), contexts);
        }
      }
      return taken;
    }

  public:
    TEST_METHOD(everyFiveByFivePixelsTakeAllEightContexts) {
      // the denoiser's first pass averages them all; every 3 x 3 pixels take at least 6
      constexpr auto Contexts = static_cast<ASizeT>(8);
      const auto all = (One<UInt_32>() << Contexts) - One<UInt_32>();
      for (auto py = 0; py < 64; ++py) {
        for (auto px = 0; px < 64; ++px) {
          Assert::AreEqual(all, contextsTaken(px, py, 5, Contexts), L"5 x 5", LINE_INFO());
          Assert::IsTrue(std::popcount(contextsTaken(px, py, 3, Contexts)) >= 6, L"3 x 3", LINE_INFO());
        }
      }
    }

    TEST_METHOD(aPixelsContextIsOneOfTheSubSamples) {
      for (const auto contexts : {One<ASizeT>(), Two<ASizeT>(), static_cast<ASizeT>(4), static_cast<ASizeT>(8)}) {
        for (auto py = 0; py < 32; ++py) {
          for (auto px = 0; px < 32; ++px) {
            Assert::IsTrue(pixelContext(Size2(px, py), contexts) < contexts, L"within the count", LINE_INFO());
          }
        }
      }
    }
  };
}
