#include "raytracing_tests.h"

#include <raytracing/RenderProgress.h>

#include <memory>

namespace raytracer::test {
  TEST_CLASS(RenderProgressTest) {
    static RenderProgress progressOf(const Size2 &resolution, const ASizeT tileSize) {
      return RenderProgress(7, std::make_shared<HDRImage>(resolution), ImageTiles(resolution, tileSize), true);
    }

  public:
    TEST_METHOD(startsPendingWithNoTileRendered) {
      const auto progress = progressOf(Size2(16, 8), 8);
      Assert::AreEqual(ASizeT{7}, progress.runId(), L"run", LINE_INFO());
      Assert::IsTrue(RenderProgress::Pass::Pending == progress.pass(), L"pass", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), progress.fraction(), L"fraction", LINE_INFO());
      Assert::AreEqual(2, progress.tiles().count(), L"tiles", LINE_INFO());
      Assert::AreEqual(Zero<UInt_32>(), progress.tileRenders(0), L"tile 0", LINE_INFO());
      Assert::AreEqual(Zero<UInt_32>(), progress.tileRenders(1), L"tile 1", LINE_INFO());
    }

    TEST_METHOD(tilesCountTheirRendersAndThePassesFraction) {
      auto progress = progressOf(Size2(16, 16), 8);
      progress.beginPass(RenderProgress::Pass::FirstRound, 4);
      progress.tileRendered(2);
      Assert::IsTrue(RenderProgress::Pass::FirstRound == progress.pass(), L"pass", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.25), progress.fraction(), L"one of four", LINE_INFO());
      Assert::AreEqual(One<UInt_32>(), progress.tileRenders(2), L"rendered tile", LINE_INFO());
      Assert::AreEqual(Zero<UInt_32>(), progress.tileRenders(0), L"other tile", LINE_INFO());

      // the further rounds start at 0 again; a tile they refine counts once more, one they leave doesn't
      progress.beginPass(RenderProgress::Pass::FurtherRounds, 4);
      Assert::AreEqual(Zero<Float>(), progress.fraction(), L"new pass", LINE_INFO());
      progress.tileRendered(2);
      progress.advance(1);
      Assert::AreEqual(Half<Float>(), progress.fraction(), L"two of four", LINE_INFO());
      Assert::AreEqual(Two<UInt_32>(), progress.tileRenders(2), L"refined tile", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, progress.tilesRendered(), L"tiles rendered in all", LINE_INFO());
      Assert::IsTrue(progress.cancellable(), L"cancellable", LINE_INFO());

      progress.finish();
      Assert::IsTrue(RenderProgress::Pass::Done == progress.pass(), L"done", LINE_INFO());
    }

    TEST_METHOD(aPassWithoutItemsHasNoFraction) {
      auto progress = progressOf(Size2(8, 8), 8);
      progress.beginPass(RenderProgress::Pass::Denoising, 0);
      Assert::AreEqual(Zero<Float>(), progress.fraction(), L"fraction", LINE_INFO());
    }
  };
}
