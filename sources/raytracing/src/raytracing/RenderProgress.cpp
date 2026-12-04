#include "raytracing/RenderProgress.h"
#include "../stdafx.h"

namespace raytracer
{
    RenderProgress::RenderProgress(
        const ASizeT runId, std::shared_ptr<const HDRImage> image, const ImageTiles& tiles, const bool cancellable
    )
        : run(runId), renderedImage(std::move(image)), imageTiles(tiles), stoppable(cancellable), renderedTiles(),
          currentPass(Pass::Pending), passItems(), doneItems(), renders(static_cast<size_t>(tiles.count()))
    {
    }

    void RenderProgress::beginPass(const Pass pass, const ASizeT items) noexcept
    {
        doneItems.store(Zero<ASizeT>());
        passItems.store(items);
        currentPass.store(pass);
    }

    void RenderProgress::advance(const ASizeT items) noexcept
    {
        doneItems.fetch_add(items, std::memory_order_relaxed);
    }

    void RenderProgress::tileRendered(const int tile) noexcept
    {
        // after the tile's pixels: a reader that sees the count sees them
        renders[static_cast<size_t>(tile)].fetch_add(One<UInt_32>());
        renderedTiles.fetch_add(One<ASizeT>(), std::memory_order_relaxed);
        doneItems.fetch_add(One<ASizeT>(), std::memory_order_relaxed);
    }

    void RenderProgress::finish() noexcept
    {
        currentPass.store(Pass::Done);
    }

    ASizeT RenderProgress::runId() const noexcept
    {
        return run;
    }

    const std::shared_ptr<const HDRImage>& RenderProgress::image() const noexcept
    {
        return renderedImage;
    }

    const ImageTiles& RenderProgress::tiles() const noexcept
    {
        return imageTiles;
    }

    bool RenderProgress::cancellable() const noexcept
    {
        return stoppable;
    }

    ASizeT RenderProgress::tilesRendered() const noexcept
    {
        return renderedTiles.load(std::memory_order_relaxed);
    }

    RenderProgress::Pass RenderProgress::pass() const noexcept
    {
        return currentPass.load();
    }

    Float RenderProgress::fraction() const noexcept
    {
        const auto items = passItems.load();
        if (items == Zero<ASizeT>())
        {
            return Zero<Float>();
        }
        // a pass beginning between the two loads may leave more done than items
        return min(One<Float>(), static_cast<Float>(doneItems.load()) / static_cast<Float>(items));
    }

    UInt_32 RenderProgress::tileRenders(const int tile) const noexcept
    {
        return renders[static_cast<size_t>(tile)].load();
    }
}
