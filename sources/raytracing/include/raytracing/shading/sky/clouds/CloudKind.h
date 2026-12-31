#pragma once

namespace raytracer::sky
{
    // What a layer of clouds is made of
    enum class CloudKind
    {
        // Thin streaks of ice, drawn out along the wind
        Cirrus,
        // Thin patches of small puffs, side by side
        Altocumulus,
        // A thick sheet of broad rolls
        Stratocumulus,
        // Thick heaps on a level base, higher where they are larger
        Cumulus,
        // Towers of thunderstorms, whose tops spread under the stratosphere into anvils of ice, drawn along the wind
        Cumulonimbus
    };

    // Whether a kind's layer is so thin that a place of it is as thick as it is dense, seen from any side alike: the
    // thick ones have a shape
    [[nodiscard]] constexpr bool isThin(const CloudKind kind) noexcept
    {
        return kind == CloudKind::Cirrus || kind == CloudKind::Altocumulus;
    }
}
