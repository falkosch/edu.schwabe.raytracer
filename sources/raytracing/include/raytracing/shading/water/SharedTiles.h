#pragma once

#include "TileKey.h"

#include <shading/sampling.h>
#include <vectorization.h>

#include <array>
#include <atomic>
#include <memory>
#include <new>

namespace raytracer
{
    using namespace vectorization;

    // Tiles that are filled when a ray first asks for them, by the thread it is on, and then are everyone's: a frame
    // sets them up and all of its threads look into the same ones. What a tile holds must follow from its key alone, so
    // that it doesn't show which thread was first. Without a lock: a lookup reads a chain of the tiles whose keys hash
    // alike, a new one goes before them, and who needs one that another thread is filling waits for it.
    // The tiles lie in chunks of 4 MB, which go as a whole: freed one by one, 50000 patches of waves (98 KB each, a
    // preview of a lake in a large window) kept the next frame waiting for 29 to 38 s, now 0.5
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
                    auto* const next = entry->next;
                    release(entry);
                    entry = next;
                }
            }
            for (auto& chunk : chunks)
            {
                if (auto* const memory = chunk.load(std::memory_order_relaxed))
                {
                    ::operator delete(memory, std::align_val_t{alignof(Entry)});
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
            auto* const created = create(key);
            while (true)
            {
                created->next = first;
                auto* expected = first;
                if (chain.compare_exchange_weak(expected, created, std::memory_order_acq_rel, std::memory_order_acquire))
                {
                    break;
                }
                // others came first: the same one among them?
                if (const auto* const found = find(expected, first, key))
                {
                    // (its place in the chunk stays empty: rare)
                    release(created);
                    return found->ready();
                }
                first = expected;
            }
            auto& entry = *created;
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
            // not in a chunk: beyond the chunks there are
            bool alone{};
            Tile tile;
        };

        static constexpr ASizeT Slots = 4096;
        static constexpr ASizeT ChunkBytes = ASizeT{1} << 22;
        static constexpr ASizeT ChunkEntries = ChunkBytes / sizeof(Entry) > 0 ? ChunkBytes / sizeof(Entry) : 1;
        // (64 GB of tiles)
        static constexpr ASizeT Chunks = 16384;

        // A new entry, in the next free place of the chunks
        [[nodiscard]] Entry* create(const TileKey& key) noexcept
        {
            const auto place = placed.fetch_add(One<ASizeT>(), std::memory_order_relaxed);
            const auto index = place / ChunkEntries;
            if (index >= Chunks)
            {
                auto* const entry = new Entry(key);
                entry->alone = true;
                return entry;
            }
            auto& chunk = chunks[index];
            auto* memory = chunk.load(std::memory_order_acquire);
            if (!memory)
            {
                auto* const fresh = ::operator new(ChunkEntries * sizeof(Entry), std::align_val_t{alignof(Entry)});
                if (chunk.compare_exchange_strong(
                    memory, fresh, std::memory_order_acq_rel, std::memory_order_acquire
                ))
                {
                    memory = fresh;
                }
                else
                {
                    // (another thread's was first)
                    ::operator delete(fresh, std::align_val_t{alignof(Entry)});
                }
            }
            return new (static_cast<std::byte*>(memory) + (place % ChunkEntries) * sizeof(Entry)) Entry(key);
        }

        static void release(Entry* const entry) noexcept
        {
            if (entry->alone)
            {
                delete entry;
            }
            else
            {
                std::destroy_at(entry);
            }
        }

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
        std::array<std::atomic<void*>, Chunks> chunks{};
        std::atomic<ASizeT> placed{};
        std::atomic<ASizeT> count{};
    };
}
