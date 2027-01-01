#pragma once

#include "ImageTiles.h"

#include "common/HDRImage.h"

#include <atomic>
#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // How far a render is, written by the render's threads and read by the UI while it runs: the pass and the share
    // of its work done, and per image tile how often it was rendered (once by the first round, again by the further
    // rounds of adaptive sampling). A tile's count changes after its pixels are written: the UI may read the pixels
    // of a tile whose count it has seen, while other tiles are still being rendered (a tile the further rounds are
    // refining holds whole pixels of either round).
    class RenderProgress
    {
    public:
        enum class Pass : UInt_32
        {
            Pending,
            // the nets of light in water with waves: those of the frame before go (CausticNets)
            WaterNets,
            CausticPhotons,
            IrradianceRecords,
            FirstRound,
            FurtherRounds,
            Denoising,
            Done
        };

        RenderProgress(
            ASizeT runId, std::shared_ptr<const HDRImage> image, const ImageTiles& tiles, bool cancellable
        );

        // The render's threads: a pass of that many items (records, tiles) begins
        void beginPass(Pass pass, ASizeT items) noexcept;

        // Items of the pass that aren't tiles are done
        void advance(ASizeT items) noexcept;

        // The tile's pixels are written, for the pass
        void tileRendered(int tile) noexcept;

        // The render is over
        void finish() noexcept;

        // RaytraceConfiguration::runId of the render
        [[nodiscard]] ASizeT runId() const noexcept;

        // What the rendered tiles show: the image the render writes to, or where the denoiser takes a pattern out of it
        // that of the tiles without it (evenPixelContexts)
        [[nodiscard]] const std::shared_ptr<const HDRImage>& image() const noexcept;

        [[nodiscard]] const ImageTiles& tiles() const noexcept;

        // RaytraceParameters::cancellable of the render: a newer request stops it
        [[nodiscard]] bool cancellable() const noexcept;

        // How many tiles had their pixels written so far (each once per pass that wrote it)
        [[nodiscard]] ASizeT tilesRendered() const noexcept;

        [[nodiscard]] Pass pass() const noexcept;

        // The share of the pass's items done, in [0, 1]
        [[nodiscard]] Float fraction() const noexcept;

        // How often the tile was rendered so far
        [[nodiscard]] UInt_32 tileRenders(int tile) const noexcept;

    private:
        ASizeT run;
        std::shared_ptr<const HDRImage> renderedImage;
        ImageTiles imageTiles;
        bool stoppable;
        std::atomic<ASizeT> renderedTiles;
        std::atomic<Pass> currentPass;
        std::atomic<ASizeT> passItems;
        std::atomic<ASizeT> doneItems;
        std::vector<std::atomic<UInt_32>> renders;
    };
}
