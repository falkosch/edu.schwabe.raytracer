#include "tests/CityBuilder.h"
#include "../stdafx.h"

#include <algorithm>
#include <string>
#include <utility>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        // Lengths in units of about 25 m (CityPlan)
        constexpr auto FloorHeight = static_cast<Float>(0.13);
        constexpr auto WindowWidth = static_cast<Float>(0.11);
        constexpr auto SidewalkHeight = static_cast<Float>(0.008);
        constexpr auto RoofHeight = static_cast<Float>(0.03);
        constexpr auto LampHeight = static_cast<Float>(0.36);

        // Windows per side of the facades' images (tools/make_city_textures.py): offices left, flats right
        constexpr auto ImageWindows = 64;

        enum Parts : UInt_32
        {
            BuildingsPart = 16,
            TreesPart,
            CarsPart,
            SignsPart,
            CentersPart
        };

        [[nodiscard]] Color linear(const Float_64 red, const Float_64 green, const Float_64 blue) noexcept
        {
            return Color::linearSRGB(static_cast<Float>(red), static_cast<Float>(green), static_cast<Float>(blue));
        }

        [[nodiscard]] MaterialModel matte(const Color& color)
        {
            MaterialModel material;
            material.type = MaterialType::Matte;
            material.color = color;
            return material;
        }

        [[nodiscard]] MaterialModel glowing(const Color& color, const Float brightness)
        {
            MaterialModel material;
            material.type = MaterialType::Emissive;
            material.color = color;
            material.brightness = brightness;
            return material;
        }

        [[nodiscard]] MaterialModel glossy(const Color& color, const Float roughness)
        {
            MaterialModel material;
            material.type = MaterialType::Plastic;
            material.color = color;
            material.roughness = roughness;
            return material;
        }

        // A wall of the colour with its windows, some of them lit
        [[nodiscard]] MaterialModel facade(const Color& color, const Color& glow)
        {
            auto material = matte(color);
            material.channelOverride(MaterialChannel::Diffusion) =
                ChannelModel::product({ChannelModel::image("city_facade.png"), ChannelModel::constant(color)});
            material.channelOverride(MaterialChannel::Emittance) =
                ChannelModel::product({ChannelModel::image("city_windows.png"), ChannelModel::constant(glow)});
            return material;
        }
    }

    CityBuilder::CityBuilder(SceneModel& scene, const UInt_32 seed)
        : scene(scene),
          plan(CityPlan::of(seed)),
          random(seed),
          roof(matte(Color::grey(static_cast<Float>(0.09)))),
          steel(matte(Color::grey(static_cast<Float>(0.2)))),
          beacon(glowing(linear(1, 0.03, 0.02), static_cast<Float>(8)))
    {
        // the first where the catalog's camera looks, the others anywhere behind it
        auto numbers = random.part(CentersPart);
        for (auto& [position, height] : centers)
        {
            const auto across = numbers.between(-13.0, 13.0);
            position = Float2(across, numbers.between(-15.0, 2.0));
            height = numbers.between(0.35, 0.8);
        }
        centers.front() = {
            Float2(x(centers.front().position) / static_cast<Float>(6), static_cast<Float>(-4)), One<Float>()
        };
    }

    void CityBuilder::build()
    {
        layGround();
        const auto buildings = random.part(BuildingsPart);
        for (auto index = Zero<ASizeT>(); index < plan.lots.size(); ++index)
        {
            raiseBuilding(plan.lots[index], std::to_string(index + 1), buildings.part(static_cast<UInt_32>(index)));
        }
        paintRoads();
        plantTrees();
        putUpLamps();
        driveCars();
        hangSigns();
    }

    Float CityBuilder::centralityAt(const Float2& position) const noexcept
    {
        constexpr auto Reach = static_cast<Float>(4.2);
        auto most = Zero<Float>();
        for (const auto& center : centers)
        {
            const auto distance = length(position - center.position) / Reach;
            most = max(most, center.height / (One<Float>() + sqr(sqr(distance))));
        }
        return most;
    }

    ObjectModel& CityBuilder::add(
        std::string name, const FormKind kind, const Float3& middle, const Float3& halfSize,
        const MaterialModel& material
    )
    {
        auto& object = scene.objects.emplace_back();
        object.name = std::move(name);
        object.form.kind = kind;
        object.placement.scale = halfSize;
        object.placement.translation = middle;
        object.material = material;
        return object;
    }

    ObjectModel& CityBuilder::stand(
        std::string name, const FormKind kind, const Float2& at, const Float bottom, const Float2& halfSize,
        const Float height, const MaterialModel& material
    )
    {
        const auto half = Half<Float>() * height;
        return add(
            std::move(name), kind, Float3(x(at), bottom + half, y(at)), Float3(x(halfSize), half, y(halfSize)), material
        );
    }

    void CityBuilder::light(std::string name, const Float3& position, const Color& color, const Float brightness)
    {
        auto& light = scene.lights.emplace_back();
        light.name = std::move(name);
        light.type = LightType::Point;
        light.position = position;
        light.color = color;
        light.brightness = brightness;
    }

    void CityBuilder::layGround()
    {
        auto& asphalt =
            add("asphalt", FormKind::Plane, Zero<Float3>(), One<Float3>(),
                glossy(Color::grey(static_cast<Float>(0.035)), static_cast<Float>(0.22)));
        asphalt.placement.rotation = Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>());
        const auto pavement = matte(Color::grey(static_cast<Float>(0.16)));
        auto number = 0;
        for (const auto& block : plan.blocks)
        {
            stand(
                "block " + std::to_string(++number), FormKind::Box, block.middle(), Zero<Float>(),
                Half<Float2>() * block.size(), SidewalkHeight, pavement
            );
        }
        const auto grass = matte(linear(0.03, 0.075, 0.02));
        number = 0;
        for (const auto& park : plan.parks)
        {
            stand(
                "park " + std::to_string(++number), FormKind::Box, park.middle(), SidewalkHeight,
                Half<Float2>() * park.size(), SidewalkHeight, grass
            );
        }
    }

    void CityBuilder::raiseStorey(
        const std::string& name, const FormKind kind, const Float2& at, const Float bottom, const Float2& halfSize,
        const int floors, const MaterialModel& walls, const bool offices, SeededRandom& numbers
    )
    {
        // (the image's part picked at random)
        const auto height = static_cast<Float>(floors) * FloorHeight;
        auto& body = stand(name, kind, at, bottom, halfSize, height, walls);
        // the windows across: of the wider side, all around a cylinder
        const auto across = kind == FormKind::Cylinder ? Two<Float>() * Pi<Float>() * x(halfSize)
                                                       : Two<Float>() * max(x(halfSize), y(halfSize));
        const auto windows = max(2, static_cast<int>(across / WindowWidth));
        const auto firstColumn = (offices ? 0 : ImageWindows / 2) + numbers.between(0, ImageWindows / 4);
        const auto firstFloor = numbers.between(0, ImageWindows - 1);
        body.textureTransform.scale =
            Float2(static_cast<Float>(windows), static_cast<Float>(floors)) / Float2(static_cast<Float>(ImageWindows));
        body.textureTransform.translation = Float2(static_cast<Float>(firstColumn), static_cast<Float>(firstFloor))
                                            / Float2(static_cast<Float>(ImageWindows));
        constexpr auto Overhang = static_cast<Float>(0.012);
        stand(name + ", roof", kind, at, bottom + height, halfSize + Float2(Overhang), RoofHeight, roof);
    }

    void CityBuilder::raiseBuilding(const CityPlan::Area& lot, const std::string& number, SeededRandom numbers)
    {
        const auto center = centralityAt(lot.middle());
        const auto chance = numbers.next();
        const auto height = static_cast<Float>(0.35) + static_cast<Float>(0.9) * numbers.next()
                            + center * (static_cast<Float>(1.2) + static_cast<Float>(6.5) * chance * chance * chance);
        const auto floors = static_cast<int>(height / FloorHeight);
        const auto halfSize = Half<Float2>() * lot.size();
        const auto shade = numbers.between(0.16, 0.5);
        const auto warmth = numbers.between(-0.12, 0.2);
        const auto color = linear(shade * (One<Float>() + warmth), shade, shade * (One<Float>() - warmth));
        if (floors < 5)
        {
            raiseHouse(lot, number, floors, color, numbers);
        }
        else if (floors < 15)
        {
            raiseFlats(lot.middle(), halfSize, number, floors, color, numbers);
        }
        else
        {
            raiseTower(lot.middle(), halfSize, number, floors, color, numbers);
        }
    }

    void CityBuilder::raiseHouse(
        const CityPlan::Area& lot, const std::string& number, const int floors, const Color& color,
        SeededRandom& numbers
    )
    {
        const auto name = "house " + number;
        const auto halfSize = Half<Float2>() * lot.size() * Float2(static_cast<Float>(0.86));
        raiseStorey(
            name, FormKind::Box, lot.middle(), SidewalkHeight, halfSize, floors,
            facade(color, Color::grey(static_cast<Float>(1.4))), false, numbers
        );
        // a hipped roof, its ridge along the longer side
        auto& top = stand(
            name + ", tiles", FormKind::Pyramid, lot.middle(),
            SidewalkHeight + static_cast<Float>(floors) * FloorHeight + RoofHeight, halfSize,
            static_cast<Float>(0.45) * min(x(halfSize), y(halfSize)), matte(linear(0.16, 0.06, 0.04))
        );
        top.form.topSize = x(halfSize) > y(halfSize) ? OneX<Float2>() : OneY<Float2>();
    }

    void CityBuilder::raiseFlats(
        const Float2& at, const Float2& halfSize, const std::string& number, const int floors, const Color& color,
        SeededRandom& numbers
    )
    {
        const auto name = "flats " + number;
        const auto walls = facade(color, Color::grey(static_cast<Float>(1.4)));
        // two bodies through each other, a little apart in height and depth: corners set back, and the sides'
        // windows not the front's
        const auto along = Float2(One<Float>(), numbers.between(0.82, 0.94));
        raiseStorey(name, FormKind::Box, at, SidewalkHeight, halfSize * along, floors, walls, false, numbers);
        raiseStorey(
            name + ", wing", FormKind::Box, at, SidewalkHeight, halfSize * yx(along), floors - numbers.between(0, 2),
            walls, false, numbers
        );
        const auto top = SidewalkHeight + static_cast<Float>(floors) * FloorHeight + RoofHeight;
        furnishRoof(at, halfSize * Float2(static_cast<Float>(0.7)), top, name, numbers);
    }

    void CityBuilder::raiseTower(
        const Float2& at, const Float2& lotHalfSize, const std::string& number, const int floors, const Color& color,
        SeededRandom& numbers
    )
    {
        const auto name = "tower " + number;
        // each tower's lamps of a white of their own, from warm to cool
        const auto cool = numbers.next();
        const auto glow = numbers.between(1.0, 2.0);
        const auto walls = facade(color, linear(glow, glow * (0.8 + 0.2 * cool), glow * (0.5 + 0.5 * cool)));
        const auto round = numbers.chance(0.15);
        const auto tiers = numbers.between(2, 4);
        auto halfSize = round ? Float2(min(x(lotHalfSize), y(lotHalfSize))) : lotHalfSize;
        auto bottom = SidewalkHeight;
        auto left = floors;
        for (auto tier = 1; tier <= tiers; ++tier)
        {
            // the lowest tiers the highest
            const auto share = tier == tiers ? One<Float>() : numbers.between(0.35, 0.6);
            const auto storeys = max(2, static_cast<int>(static_cast<Float>(left) * share));
            const auto tierName = name + ", tier " + std::to_string(tier);
            if (round)
            {
                raiseStorey(tierName, FormKind::Cylinder, at, bottom, halfSize, storeys, walls, true, numbers);
            }
            else
            {
                const auto along = Float2(One<Float>(), numbers.between(0.78, 0.92));
                raiseStorey(tierName, FormKind::Box, at, bottom, halfSize * along, storeys, walls, true, numbers);
                raiseStorey(
                    tierName + ", wing", FormKind::Box, at, bottom, halfSize * yx(along), max(1, storeys - 1), walls,
                    true, numbers
                );
            }
            bottom += static_cast<Float>(storeys) * FloorHeight;
            left -= storeys;
            if (left < 2)
            {
                break;
            }
            halfSize = halfSize * Float2(numbers.between(0.68, 0.88));
        }
        if (numbers.chance(0.3))
        {
            // a band of light around the top
            const auto tint = numbers.next();
            constexpr auto BandHeight = static_cast<Float>(0.05);
            stand(
                name + ", crown", round ? FormKind::Cylinder : FormKind::Box, at, bottom + RoofHeight,
                halfSize * Float2(static_cast<Float>(0.9)), BandHeight,
                glowing(linear(1 - 0.8 * tint, 0.55, 0.15 + 0.85 * tint), static_cast<Float>(1.5))
            );
            bottom += BandHeight;
            stand(
                name + ", crown's roof", round ? FormKind::Cylinder : FormKind::Box, at, bottom + RoofHeight, halfSize,
                RoofHeight, roof
            );
            bottom += RoofHeight;
        }
        bottom += RoofHeight;
        if (floors > 26)
        {
            const auto mast = numbers.between(0.4, 1.1);
            constexpr auto MastRadius = static_cast<Float>(0.012);
            stand(name + ", mast", FormKind::Cylinder, at, bottom, Float2(MastRadius), mast, steel);
            add(name + ", beacon", FormKind::Sphere, Float3(x(at), bottom + mast, y(at)),
                Float3(static_cast<Float>(0.026)), beacon);
            return;
        }
        furnishRoof(at, halfSize * Float2(static_cast<Float>(0.6)), bottom, name, numbers);
    }

    void CityBuilder::furnishRoof(
        const Float2& at, const Float2& halfSize, const Float bottom, const std::string& name, SeededRandom& numbers
    )
    {
        const auto somewhere = [&]
        {
            const auto u = numbers.between(-1.0, 1.0);
            return at + halfSize * Float2(u, numbers.between(-1.0, 1.0));
        };
        const auto units = numbers.between(1, 4);
        for (auto unit = 0; unit < units; ++unit)
        {
            const auto place = somewhere();
            const auto width = numbers.between(0.03, 0.07);
            const Float2 half(width, numbers.between(0.03, 0.07));
            stand(
                name + ", cooler " + std::to_string(unit + 1), FormKind::Box, place, bottom, half,
                static_cast<Float>(0.06), steel
            );
        }
        if (numbers.chance(0.35))
        {
            const auto place = somewhere();
            constexpr auto TankRadius = static_cast<Float>(0.07);
            constexpr auto TankHeight = static_cast<Float>(0.15);
            const auto wood = matte(linear(0.14, 0.08, 0.045));
            stand(name + ", tank", FormKind::Cylinder, place, bottom, Float2(TankRadius), TankHeight, wood);
            auto& lid = stand(
                name + ", tank's lid", FormKind::Cone, place, bottom + TankHeight, Float2(TankRadius),
                static_cast<Float>(0.05), wood
            );
            lid.form.bottomRadius = One<Float>();
            lid.form.topRadius = Zero<Float>();
        }
    }

    void CityBuilder::paintRoads()
    {
        const auto paint = matte(Color::grey(static_cast<Float>(0.5)));
        auto number = 0;
        for (const auto& [area, alongX, level] : plan.streets)
        {
            if (level > 2)
            {
                continue;
            }
            const auto along = alongX ? 0 : 1;
            constexpr auto Distance = static_cast<Float>(0.36);
            const auto count = static_cast<int>(area.size()[along] / Distance);
            for (auto dash = 0; dash < count; ++dash)
            {
                const auto place = area.least[along] + (static_cast<Float>(dash) + Half<Float>()) * Distance;
                const auto lane = area.middle()[1 - along];
                const Float2 half(static_cast<Float>(0.08), static_cast<Float>(0.007));
                stand(
                    "dash " + std::to_string(++number), FormKind::Box,
                    alongX ? Float2(place, lane) : Float2(lane, place), Zero<Float>(), alongX ? half : yx(half),
                    static_cast<Float>(0.002), paint
                );
            }
        }
    }

    bool CityBuilder::facesStreet(const CityPlan::Area& lot, const Float2& direction) const noexcept
    {
        const auto beyond = CityPlan::SidewalkWidth + static_cast<Float>(0.1);
        const auto point = lot.middle() + direction * (Half<Float2>() * lot.size() + Float2(beyond));
        return std::ranges::any_of(plan.streets, [&](const auto& street) { return street.area.contains(point); });
    }

    void CityBuilder::hangSigns()
    {
        const std::array colors{
            linear(1, 0.05, 0.12),   linear(0.05, 0.5, 1),  linear(0.9, 0.08, 0.8),
            linear(0.05, 0.9, 0.45), linear(1, 0.45, 0.03),
        };
        const std::array directions{OneX<Float2>(), -OneX<Float2>(), OneY<Float2>(), -OneY<Float2>()};
        const auto signs = random.part(SignsPart);
        auto number = 0;
        for (auto index = Zero<ASizeT>(); index < plan.lots.size(); ++index)
        {
            auto numbers = signs.part(static_cast<UInt_32>(index));
            const auto& lot = plan.lots[index];
            for (const auto& direction : directions)
            {
                const auto wanted = numbers.chance(0.14);
                const auto& color =
                    colors[static_cast<ASizeT>(numbers.between(0, static_cast<int>(colors.size()) - 1))];
                const auto height = numbers.between(0.18, 0.4);
                const auto bottom = numbers.between(0.24, 0.36);
                const auto place = numbers.between(-0.7, 0.7);
                if (!wanted || !facesStreet(lot, direction))
                {
                    continue;
                }
                const auto name = "sign " + std::to_string(++number);
                const auto forwards = abs(direction);
                const auto side = lot.middle() + Half<Float2>() * lot.size() * (direction + place * yx(forwards));
                const auto at = side + static_cast<Float>(0.06) * direction;
                stand(
                    name, FormKind::Box, at, bottom,
                    static_cast<Float>(0.045) * forwards + static_cast<Float>(0.009) * yx(forwards), height,
                    glowing(color, static_cast<Float>(1.6))
                );
                const auto front = at + static_cast<Float>(0.07) * direction;
                light(
                    name, Float3(x(front), bottom + Half<Float>() * height, y(front)), color, static_cast<Float>(0.022)
                );
            }
        }
    }

    void CityBuilder::plantTrees()
    {
        auto numbers = random.part(TreesPart);
        const auto bark = matte(linear(0.07, 0.05, 0.035));
        auto number = 0;
        for (const auto& [position, radius] : plan.trees)
        {
            const auto name = "tree " + std::to_string(++number);
            const auto trunk = numbers.between(0.1, 0.16);
            stand(
                name + ", trunk", FormKind::Cylinder, position, SidewalkHeight,
                Float2(static_cast<Float>(0.13) * radius), trunk + Half<Float>() * radius, bark
            );
            const auto green = numbers.between(0.07, 0.16);
            const auto leaves = matte(linear(green * numbers.between(0.35, 0.8), green, green * 0.25));
            stand(
                name, FormKind::Sphere, position, SidewalkHeight + trunk, Float2(radius),
                Two<Float>() * radius * numbers.between(0.9, 1.4), leaves
            );
        }
    }

    void CityBuilder::putUpLamps()
    {
        // the avenues white (LED), the other streets orange (sodium)
        const auto white = Color::blackbody(static_cast<Float>(4200));
        const auto orange = Color::blackbody(static_cast<Float>(2100));
        auto number = 0;
        for (const auto& [position, towardsStreet, level] : plan.lamps)
        {
            const auto name = "street lamp " + std::to_string(++number);
            const auto& color = level < 2 ? white : orange;
            constexpr auto PoleRadius = static_cast<Float>(0.006);
            constexpr auto ArmLength = static_cast<Float>(0.12);
            stand(name + ", pole", FormKind::Cylinder, position, Zero<Float>(), Float2(PoleRadius), LampHeight, steel);
            const auto middle = position + Half<Float>() * ArmLength * towardsStreet;
            const auto along = abs(towardsStreet);
            add(name + ", arm", FormKind::Box, Float3(x(middle), LampHeight, y(middle)),
                Float3(
                    Half<Float>() * ArmLength * x(along) + PoleRadius, PoleRadius,
                    Half<Float>() * ArmLength * y(along) + PoleRadius
                ),
                steel);
            const auto end = position + ArmLength * towardsStreet;
            add(name + ", head", FormKind::Box, Float3(x(end), LampHeight - static_cast<Float>(0.012), y(end)),
                Float3(static_cast<Float>(0.022), static_cast<Float>(0.006), static_cast<Float>(0.022)),
                glowing(color, static_cast<Float>(6)));
            // so far below the head that only the air right above it stays dark: the light on the walls and in the
            // haze over the roofs is the city's glow
            light(
                name, Float3(x(end), LampHeight - static_cast<Float>(0.06), y(end)), color,
                level < 2 ? static_cast<Float>(0.15) : static_cast<Float>(0.08)
            );
        }
    }

    void CityBuilder::driveCars()
    {
        auto numbers = random.part(CarsPart);
        const auto headlight = glowing(Color::blackbody(static_cast<Float>(5000)), static_cast<Float>(7));
        const auto taillight = glowing(linear(1, 0.02, 0.01), static_cast<Float>(3));
        auto number = 0;
        for (const auto& [area, alongX, level] : plan.streets)
        {
            // (the narrow ones are empty)
            if (level > 3)
            {
                continue;
            }
            const auto along = alongX ? 0 : 1;
            const auto length = area.size()[along];
            // on the right of the street's middle line, towards larger and smaller coordinates
            for (const auto direction : {NegativeOne<Float>(), One<Float>()})
            {
                const auto offset = direction * area.size()[1 - along] * static_cast<Float>(0.2)
                                    * (alongX ? One<Float>() : NegativeOne<Float>());
                const auto lane = area.middle()[1 - along] + offset;
                auto place = numbers.between(0.2, 1.0);
                while (place < length - static_cast<Float>(0.2))
                {
                    const auto at = area.least[along] + place;
                    driveCar(
                        "car " + std::to_string(++number), alongX ? Float2(at, lane) : Float2(lane, at),
                        alongX ? Float2(direction, Zero<Float>()) : Float2(Zero<Float>(), direction), numbers,
                        headlight, taillight
                    );
                    place += numbers.between(0.3, 2.2);
                }
            }
        }
    }

    void CityBuilder::driveCar(
        const std::string& name, const Float2& at, const Float2& direction, SeededRandom& numbers,
        const MaterialModel& headlight, const MaterialModel& taillight
    )
    {
        const auto shade = numbers.between(0.03, 0.5);
        const auto red = shade * numbers.between(0.5, 1.4);
        const auto blue = shade * numbers.between(0.5, 1.2);
        const auto paint = glossy(linear(red, 0.8 * shade, blue), static_cast<Float>(0.15));
        const auto forwards = abs(direction);
        const auto sizeOf = [&](const Float halfLength, const Float halfWidth)
        { return halfLength * forwards + halfWidth * yx(forwards); };
        constexpr auto HalfLength = static_cast<Float>(0.09);
        constexpr auto HalfWidth = static_cast<Float>(0.036);
        stand(
            name, FormKind::Box, at, static_cast<Float>(0.012), sizeOf(HalfLength, HalfWidth), static_cast<Float>(0.03),
            paint
        );
        stand(
            name + ", cabin", FormKind::Box, at - static_cast<Float>(0.012) * direction, static_cast<Float>(0.042),
            sizeOf(static_cast<Float>(0.05), static_cast<Float>(0.031)), static_cast<Float>(0.022),
            glossy(Color::grey(static_cast<Float>(0.02)), static_cast<Float>(0.05))
        );
        const auto front = at + HalfLength * direction;
        stand(
            name + ", headlights", FormKind::Box, front, static_cast<Float>(0.024),
            sizeOf(static_cast<Float>(0.002), static_cast<Float>(0.032)), static_cast<Float>(0.009), headlight
        );
        stand(
            name + ", rear lights", FormKind::Box, at - HalfLength * direction, static_cast<Float>(0.026),
            sizeOf(static_cast<Float>(0.002), static_cast<Float>(0.032)), static_cast<Float>(0.008), taillight
        );
    }
}
