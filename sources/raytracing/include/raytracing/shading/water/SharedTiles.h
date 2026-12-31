#pragma once

#include "TileKey.h"

#include <shading/sampling.h>
#include <vectorization.h>

#include <array>
#include <atomic>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // Tiles that are filled when a ray first asks for them, by the thread it is on, and then are everyone's: a frame
    // sets them up and all of its threads look into the same ones. What a tile holds must follow from its key alone, so
    // that it doesn't show which thread was first. Without a lock: a lookup reads a chain of the tiles whose keys hash
    // alike, a new one goes before them, and who needs one that another thread is filling waits for it
    template <typename Tile>
    class SharedTiles final
    {
    public:
        SharedTiles() noexcept = default;

        SharedTiles(const SharedTiles&) = delete;
        SharedTiles& operator=(const SharedTiles&) = delete;

        ~SharedTiles()
        {
            for (auto& chain : chains)
            {
                for (auto* entry = chain.load(std::memory_order_relaxed); entry;)
                {
                    const auto owned = std::unique_ptr<Entry>(entry);
                    entry = owned->next;
                }
            }
        }

        // The tile of the key, which fill(tile) fills if it is new. fill mustn't ask for tiles of these itself
        template <typename Fill>
        [[nodiscard]] const Tile& get(const TileKey& key, Fill&& fill) noexcept
        {
            auto& chain = chains[slotOf(key)];
            auto* first = chain.load(std::memory_order_acquire);
            if (const auto* const found = find(first, nullptr, key))
            {
                return found->ready();
            }
            auto created = std::make_unique<Entry>(key);
            while (true)
            {
                created->next = first;
                auto* expected = first;
                if (chain.compare_exchange_weak(
                    expected, created.get(), std::memory_order_acq_rel, std::memory_order_acquire
                ))
                {
                    break;
                }
                // others came first: the same one among them?
                if (const auto* const found = find(expected, first, key))
                {
                    return found->ready();
                }
                first = expected;
            }
            auto& entry = *created.release();
            count.fetch_add(One<ASizeT>(), std::memory_order_relaxed);
            fill(entry.tile);
            entry.filled.store(true, std::memory_order_release);
            entry.filled.notify_all();
            return entry.tile;
        }

        // How many there are
        [[nodiscard]] ASizeT size() const noexcept
        {
            return count.load(std::memory_order_relaxed);
        }

    private:
        struct Entry
        {
            explicit Entry(const TileKey& keyIn) noexcept : key(keyIn) {}

            [[nodiscard]] const Tile& ready() const noexcept
            {
                filled.wait(false, std::memory_order_acquire);
                return tile;
            }

            TileKey key;
            Entry* next{};
            std::atomic<bool> filled{};
            Tile tile;
        };

        static constexpr ASizeT Slots = 4096;

        [[nodiscard]] static ASizeT slotOf(const TileKey& key) noexcept
        {
            const auto place = shading::deriveSeed(static_cast<UInt_32>(key.x), static_cast<UInt_32>(key.z));
            return shading::deriveSeed(place, key.level * 0x10000u + key.layer) % Slots;
        }

        // The entry of the key from first on up to before last
        [[nodiscard]] static const Entry* find(const Entry* first, const Entry* const last, const TileKey& key) noexcept
        {
            for (; first != last; first = first->next)
            {
                if (first->key == key)
                {
                    return first;
                }
            }
            return nullptr;
        }

        std::array<std::atomic<Entry*>, Slots> chains{};
        std::atomic<ASizeT> count{};
    };
}
