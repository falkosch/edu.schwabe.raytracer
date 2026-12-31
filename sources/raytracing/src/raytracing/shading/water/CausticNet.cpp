#include "raytracing/shading/water/CausticNet.h"
#include "../../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

#include <bit>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // How wide a cell is at most per the disc that blurs the light: finer than what blurs as much as the disc (0.6,
        // by the deviations of a tent over two cells and of the disc), as the waves' filter blurs a little too
        constexpr auto CellPerDisc = static_cast<Float>(0.45);

        // The steepest slope that counts, per the root of the mean square of the slopes: one of ten thousand is steeper
        constexpr auto Steepest = static_cast<Float>(3);
        // A tile takes the light of up to this many cells around it, and spreads it by up to this deviation in cells
        constexpr auto MaxMargin = static_cast<Float>(56);
        constexpr auto MaxSpread = static_cast<Float>(8);
        // and a spread ends at this many deviations
        constexpr auto SpreadEnd = static_cast<Float>(3);
        // The waves crowd the water by up to about this share: so far the cells of a tile may have been brought from
        // farther away than its middle
        constexpr auto Crowding = static_cast<Float>(0.35);

        // Slopes whose mean square is below this gather no light that shows
        constexpr auto LeastSlopes = static_cast<Float>(1e-7);

        // A lamp whose light comes in at less than this sine over the horizon throws no net: its light goes from crest
        // to crest
        constexpr auto LeastHeight = static_cast<Float>(0.03);

        // How large a lamp is, in the scene's units
        [[nodiscard]] Float diameterOf(const LightInfo& light) noexcept
        {
            auto radius = light.radius;
            if (light.isBox())
            {
                radius = length3(zeroW(light.halfExtents));
            }
            else if (light.form)
            {
                radius = light.form->boundingRadius;
            }
            else if (light.shape)
            {
                radius = light.shape->boundingRadius();
            }
            return Two<Float>() * radius;
        }

        [[nodiscard]] Int_32 tileOf(const Int_32 cell, const Int_32 cells) noexcept
        {
            return (cell >= 0 ? cell : cell - cells + 1) / cells;
        }
    }

    CausticNet::CausticNet(
        std::shared_ptr<WavePatches> patchesIn, const Float levelIn, const Float etaIn, const LightInfo& lightIn
    ) noexcept
        : patches(std::move(patchesIn)), level(levelIn), eta(etaIn), distant(lightIn.isDirectional()),
          light(distant ? zeroW(lightIn.direction) : zeroW(lightIn.position) - OneY<Float4>() * Float4(levelIn)),
          diameter(eta * (distant ? Two<Float>() * lightIn.angularRadiusSine() : diameterOf(lightIn)))
    {
        // the light's angle to the vertical above and below the water: a distant one's, or a usual one
        const auto cosine = distant ? y(light) : static_cast<Float>(0.7);
        const auto cosineBelow =
            vectorization::sqrt(max(One<Float>() - eta * eta * (One<Float>() - cosine * cosine), Zero<Float>()));
        bending = vectorization::abs(One<Float>() - eta * cosine / cosineBelow) / (cosineBelow * cosineBelow);
        if (distant)
        {
            shiftX = eta * x(light) / cosineBelow;
            shiftZ = eta * z(light) / cosineBelow;
        }
        const auto& waves = *patches->getWaves();
        const auto all = waves.hiddenSlopes(std::numeric_limits<Float>::max());
        still = Levels;
        for (auto detail = Zero<ASizeT>(); detail < Levels; ++detail)
        {
            const auto hidden = max(waves.hiddenSlopes(patches->widthOf(detail)), Zero<Float>());
            const auto shown = all - hidden;
            if (!(shown > LeastSlopes) && still == Levels)
            {
                still = detail;
            }
            throws[detail] = Steepest * bending * vectorization::sqrt(max(shown, LeastSlopes));
            // (half of their mean square is along each axis)
            spreads[detail] = bending * vectorization::sqrt(Half<Float>() * hidden);
            coarsest[detail] = max(throws[detail] / MaxMargin, spreads[detail] / MaxSpread);
            // (the light of most slopes moves by half a cell from one layer to the next)
            spacing[detail] = OneHalf<Float>() * cellOf(detail) / throws[detail];
        }
    }

    Float CausticNet::cellOf(const ASizeT detail) const noexcept
    {
        return patches->cellOf(detail + One<ASizeT>());
    }

    bool CausticNet::reaches(const LightInfo& light, const Float level, const WaterWaves& waves) noexcept
    {
        return light.isDirectional() ? y(light.direction) > LeastHeight
                                     : y(light.position) - level > Two<Float>() * waves.highest();
    }

    bool CausticNet::sameAs(const CausticNet& other) const noexcept
    {
        return patches->getWaves() == other.patches->getWaves() && level == other.level && eta == other.eta
            && distant == other.distant && allTrue3(light == other.light) && diameter == other.diameter;
    }

    ASizeT CausticNet::size() const noexcept
    {
        return tiles.size();
    }

    template <typename Lanes>
    void CausticNet::entryOf(
        const Lanes& x, const Lanes& z, const Float depth, Lanes& entryX, Lanes& entryZ
    ) const noexcept
    {
        if (distant)
        {
            entryX = x + Lanes(shiftX * depth);
            entryZ = z + Lanes(shiftZ * depth);
            return;
        }
        // Snell's law between the lamp and the place: the sine above is the water's index times the one below. From the
        // solution for small angles by Newton's method
        const auto height = vectorization::y(light);
        const auto footX = Lanes(vectorization::x(light));
        const auto footZ = Lanes(vectorization::z(light));
        const auto awayX = x - footX;
        const auto awayZ = z - footZ;
        const auto away = vectorization::sqrt(multiplyAdd(awayX, awayX, awayZ * awayZ));
        const auto heights = Lanes(height * height);
        const auto depths = Lanes(depth * depth);
        const auto index = Lanes(One<Float>() / eta);
        auto entry = away * Lanes(height / (depth * eta + height));
        constexpr auto Steps = 3;
        for (auto step = 0; step < Steps; ++step)
        {
            const auto beyond = away - entry;
            const auto above = One<Lanes>() / vectorization::sqrt(multiplyAdd(entry, entry, heights));
            const auto below = One<Lanes>() / vectorization::sqrt(multiplyAdd(beyond, beyond, depths));
            const auto error = entry * above - index * beyond * below;
            const auto rate = heights * above * above * above + index * depths * below * below * below;
            entry = entry - error / rate;
        }
        // (right below the lamp: straight)
        const auto share = entry / max(away, Lanes(std::numeric_limits<Float>::min()));
        entryX = multiplyAdd(awayX, share, footX);
        entryZ = multiplyAdd(awayZ, share, footZ);
    }

    template <typename Lanes>
    Lanes CausticNet::sendThrough(
        const Lanes& x, const Lanes& height, const Lanes& z, const Lanes& slopeX, const Lanes& slopeZ,
        const Float depth, Lanes& entryX, Lanes& entryZ
    ) const noexcept
    {
        auto towardsX = Lanes(vectorization::x(light));
        auto towardsY = Lanes(vectorization::y(light));
        auto towardsZ = Lanes(vectorization::z(light));
        if (!distant)
        {
            towardsX = towardsX - x;
            towardsY = towardsY - height;
            towardsZ = towardsZ - z;
            const auto perLength = One<Lanes>() / vectorization::sqrt(
                multiplyAdd(towardsX, towardsX, multiplyAdd(towardsY, towardsY, towardsZ * towardsZ))
            );
            towardsX = towardsX * perLength;
            towardsY = towardsY * perLength;
            towardsZ = towardsZ * perLength;
        }
        const auto facing = max(
            towardsY - multiplyAdd(slopeX, towardsX, slopeZ * towardsZ), Zero<Lanes>()
        );
        const auto normalY = One<Lanes>() / vectorization::sqrt(
            multiplyAdd(slopeX, slopeX, multiplyAdd(slopeZ, slopeZ, One<Lanes>()))
        );
        const auto cosine = min(facing * normalY, One<Lanes>());
        const auto ratio = Lanes(eta);
        // (into the water, the denser: there is no total reflection)
        const auto cosineBelow = vectorization::sqrt(max(
            One<Lanes>() - ratio * ratio * (One<Lanes>() - cosine * cosine), Zero<Lanes>()
        ));
        const auto along = (ratio * cosine - cosineBelow) * normalY;
        const auto down = ratio * towardsY - along;
        const auto run = (Lanes(depth) + height) / max(down, Lanes(static_cast<Float>(0.05)));
        entryOf(
            x + run * (-along * slopeX - ratio * towardsX), z + run * (-along * slopeZ - ratio * towardsZ), depth,
            entryX, entryZ
        );
        return facing / max(towardsY, Lanes(LeastHeight));
    }

    Float CausticNet::at(const Float4& point, const Float width) noexcept
    {
        const auto depth = level - y(point);
        if (!(depth > Zero<Float>()) || still == Zero<ASizeT>())
        {
            return One<Float>();
        }
        Float entryX;
        Float entryZ;
        entryOf(x(point), z(point), depth, entryX, entryZ);
        auto disc = diameter * depth;
        if (!distant)
        {
            const auto way = light - Float4(entryX, Zero<Float>(), entryZ, Zero<Float>());
            disc *= rsqrt(dot3(way, way));
        }
        // The first level whose cells are as wide as what blurs the light, and by how much the one before is too fine
        const auto wanted = CellPerDisc * max(width, disc);
        auto detail = Zero<ASizeT>();
        auto missing = Zero<Float>();
        while (detail < still)
        {
            const auto lacks = max(wanted, depth * coarsest[detail]) - cellOf(detail);
            if (!(lacks > Zero<Float>()))
            {
                break;
            }
            missing = lacks;
            ++detail;
        }
        const auto coarse = ofLevel(detail, entryX, entryZ, depth);
        if (detail == Zero<ASizeT>())
        {
            return coarse;
        }
        // (with none of the waves left: as far beyond as the level's cells are wide)
        const auto spare = detail < still
                               ? cellOf(detail) - max(wanted, depth * coarsest[detail])
                               : max(cellOf(detail - One<ASizeT>()) - missing, Zero<Float>());
        const auto share = missing / max(missing + spare, std::numeric_limits<Float>::min());
        const auto fine = ofLevel(detail - One<ASizeT>(), entryX, entryZ, depth);
        return fine + (coarse - fine) * share;
    }

    Float CausticNet::ofLevel(
        const ASizeT detail, const Float entryX, const Float entryZ, const Float depth
    ) noexcept
    {
        if (detail >= still)
        {
            return One<Float>();
        }
        const auto place = depth / spacing[detail];
        const auto layer = vectorization::floor(place);
        const auto part = place - layer;
        const auto above = static_cast<UInt_32>(layer);
        const auto upper = ofLayer(detail, above, entryX, entryZ);
        return upper + (ofLayer(detail, above + 1u, entryX, entryZ) - upper) * part;
    }

    Float CausticNet::ofLayer(
        const ASizeT detail, const UInt_32 layer, const Float entryX, const Float entryZ
    ) noexcept
    {
        // (right under the surface the waves haven't bent it anywhere yet)
        if (layer == Zero<UInt_32>())
        {
            return One<Float>();
        }
        constexpr auto Cells = static_cast<Int_32>(Tile::Cells);
        const auto perCell = One<Float>() / cellOf(detail);
        const auto placeX = entryX * perCell;
        const auto placeZ = entryZ * perCell;
        // (beyond this many cells no Float tells them apart)
        constexpr auto Farthest = static_cast<Float>(1e8);
        if (!(max(vectorization::abs(placeX), vectorization::abs(placeZ)) < Farthest))
        {
            return One<Float>();
        }
        const auto cellX = static_cast<Int_32>(vectorization::floor(placeX));
        const auto cellZ = static_cast<Int_32>(vectorization::floor(placeZ));
        const auto key = TileKey{tileOf(cellX, Cells), tileOf(cellZ, Cells), static_cast<UInt_32>(detail), layer};
        const auto& tile = tiles.get(key, [&](Tile& created) { fill(key, created); });
        const auto partX = placeX - static_cast<Float>(cellX);
        const auto partZ = placeZ - static_cast<Float>(cellZ);
        const auto* const corner =
            tile.light + (cellZ - key.z * Cells) * static_cast<Int_32>(Tile::RowSize) + (cellX - key.x * Cells);
        const auto near0 = corner[0] + (corner[1] - corner[0]) * partX;
        const auto* const next = corner + Tile::RowSize;
        const auto near1 = next[0] + (next[1] - next[0]) * partX;
        return near0 + (near1 - near0) * partZ;
    }

    void CausticNet::fill(const TileKey& key, Tile& tile) const noexcept
    {
        constexpr auto Cells = static_cast<Int_32>(Tile::Cells);
        constexpr auto Lanes = static_cast<Int_32>(Float8::SIZE);
        const auto detail = static_cast<ASizeT>(key.level);
        const auto cell = cellOf(detail);
        const auto depth = static_cast<Float>(key.layer) * spacing[detail];
        const auto& waves = *patches->getWaves();
        const auto middleX = (static_cast<Float>(key.x) + Half<Float>()) * static_cast<Float>(Cells) * cell;
        const auto middleZ = (static_cast<Float>(key.z) + Half<Float>()) * static_cast<Float>(Cells) * cell;

        // the water whose light goes to the tile's middle, by the waves that are longer than it
        const auto wide = max(patches->widthOf(detail), static_cast<Float>(Cells / 4) * cell);
        auto restX = middleX;
        auto restZ = middleZ;
        constexpr auto Steps = 4;
        for (auto step = 0; step < Steps; ++step)
        {
            const auto motion = waves.motionOf(Float4(restX, Zero<Float>(), restZ, One<Float>()), wide);
            Float entryX;
            Float entryZ;
            static_cast<void>(sendThrough(
                restX + x(motion.shift), y(motion.shift), restZ + z(motion.shift), x(motion.slopes), z(motion.slopes),
                depth, entryX, entryZ
            ));
            restX += middleX - entryX;
            restZ += middleZ - entryZ;
        }
        // How the waves that the level doesn't have spread the light: a bell curve, by the cells from its middle
        const auto spread = spreads[detail] * depth / cell;
        constexpr auto MaxReach = static_cast<Int_32>(MaxSpread * SpreadEnd);
        const auto spreadReach = min(static_cast<Int_32>(vectorization::ceil(spread * SpreadEnd)), MaxReach);
        Float shares[static_cast<ASizeT>(MaxReach) + 1]{One<Float>()};
        auto allShares = One<Float>();
        for (auto beside = 1; beside <= spreadReach; ++beside)
        {
            const auto deviations = static_cast<Float>(beside) / spread;
            const auto share = vectorization::exp(-Half<Float>() * deviations * deviations);
            shares[beside] = share;
            allShares += Two<Float>() * share;
        }

        // The patches' nodes around that water, two to a cell
        constexpr auto Pieces = 2;
        const auto margin = static_cast<Int_32>(
            min(throws[detail] * depth / cell, MaxMargin) + Crowding * static_cast<Float>(Cells / 2)
        ) + 2 + spreadReach;
        const auto reach = Pieces * (Cells / 2 + margin);
        const auto patchCell = patches->cellOf(detail);
        const auto centerX = static_cast<Int_32>(vectorization::floor(restX / patchCell));
        const auto centerZ = static_cast<Int_32>(vectorization::floor(restZ / patchCell));
        const auto firstX = tileOf(centerX - reach, Lanes) * Lanes;

        // the light by the tile's nodes, with those around them whose light spreads to them, and one more on each side
        constexpr auto MaxRow = Cells + 1 + 2 * (MaxReach + 1);
        const auto around = spreadReach + 1;
        const auto sumsRow = Cells + 1 + 2 * around;
        Float sums[static_cast<ASizeT>(MaxRow * MaxRow)]{};
        const auto originX = Float8(static_cast<Float>(key.x) * static_cast<Float>(Cells) - static_cast<Float>(around));
        const auto originZ = Float8(static_cast<Float>(key.z) * static_cast<Float>(Cells) - static_cast<Float>(around));
        const auto perCell = Float8(One<Float>() / cell);
        const auto last = Float8(static_cast<Float>(sumsRow - 1));
        const auto steps = Float8(0, 1, 2, 3, 4, 5, 6, 7);
        constexpr auto PatchCells = static_cast<Int_32>(WavePatch::Cells);
        for (auto rowZ = centerZ - reach; rowZ < centerZ + reach; ++rowZ)
        {
            const auto patchZ = tileOf(rowZ, PatchCells);
            const auto placeZ = Float8(static_cast<Float>(rowZ) * patchCell);
            const WavePatch* patch{};
            auto patchX = Zero<Int_32>();
            for (auto columnX = firstX; columnX < centerX + reach; columnX += Lanes)
            {
                if (const auto here = tileOf(columnX, PatchCells); !patch || here != patchX)
                {
                    patchX = here;
                    patch = &patches->at(detail, patchX, patchZ);
                }
                const auto node = static_cast<ASizeT>((rowZ - patchZ * PatchCells) * PatchCells
                    + columnX - patchX * PatchCells);
                const auto placeX = (Float8(static_cast<Float>(columnX)) + steps) * Float8(patchCell);
                Float8 entryX;
                Float8 entryZ;
                const auto taken = sendThrough(
                    placeX + Float8(patch->shiftX + node), Float8(patch->height + node),
                    placeZ + Float8(patch->shiftZ + node), Float8(patch->slopeX + node), Float8(patch->slopeZ + node),
                    depth, entryX, entryZ
                );
                const auto lights = taken * max(Float8(patch->area + node), Zero<Float8>());
                const auto sumX = multiplyAdd(entryX, perCell, -originX);
                const auto sumZ = multiplyAdd(entryZ, perCell, -originZ);
                const auto cellsX = vectorization::floor(sumX);
                const auto cellsZ = vectorization::floor(sumZ);
                const auto within =
                    cellsX >= Zero<Float8>() & cellsX < last & cellsZ >= Zero<Float8>() & cellsZ < last;
                const auto partsX = sumX - cellsX;
                const auto toRight = lights * partsX;
                const auto toLeft = lights - toRight;
                const auto partsZ = sumZ - cellsZ;
                const auto rightFar = toRight * partsZ;
                const auto leftFar = toLeft * partsZ;
                const auto rightNear = toRight - rightFar;
                const auto leftNear = toLeft - leftFar;
                // (they land where they do: one by one)
                for (auto lanes = static_cast<UInt_32>(isNegative(within)); lanes; lanes &= lanes - 1u)
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                    auto* const corner = sums + static_cast<Int_32>(cellsZ[lane]) * sumsRow
                        + static_cast<Int_32>(cellsX[lane]);
                    corner[0] += leftNear[lane];
                    corner[1] += rightNear[lane];
                    corner[sumsRow] += leftFar[lane];
                    corner[sumsRow + 1] += rightFar[lane];
                }
            }
        }

        // Spread along x, then along z
        const auto perNode = One<Float>() / (static_cast<Float>(Pieces * Pieces) * allShares * allShares);
        Float rows[static_cast<ASizeT>(MaxRow) * Tile::RowSize];
        constexpr auto RowSize = static_cast<Int_32>(Tile::RowSize);
        for (auto row = 0; row < sumsRow; ++row)
        {
            const auto* const from = sums + row * sumsRow + around;
            auto* const to = rows + row * RowSize;
            for (auto column = 0; column < RowSize; ++column)
            {
                to[column] = from[column] * perNode;
            }
            for (auto beside = 1; beside <= spreadReach; ++beside)
            {
                const auto share = shares[beside] * perNode;
                for (auto column = 0; column < RowSize; ++column)
                {
                    to[column] += share * (from[column - beside] + from[column + beside]);
                }
            }
        }
        for (auto row = 0; row < RowSize; ++row)
        {
            const auto* const from = rows + (row + around) * RowSize;
            auto* const to = tile.light + row * RowSize;
            for (auto column = 0; column < RowSize; ++column)
            {
                to[column] = from[column];
            }
            for (auto beside = 1; beside <= spreadReach; ++beside)
            {
                const auto share = shares[beside];
                const auto* const before = from - beside * RowSize;
                const auto* const after = from + beside * RowSize;
                for (auto column = 0; column < RowSize; ++column)
                {
                    to[column] += share * (before[column] + after[column]);
                }
            }
        }
    }
}
