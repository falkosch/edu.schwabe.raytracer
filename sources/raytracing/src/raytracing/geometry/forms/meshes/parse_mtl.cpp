#include "raytracing/geometry/forms/meshes/parse_mtl.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/next_line.h"
#include "raytracing/geometry/forms/meshes/take_number.h"
#include "raytracing/geometry/forms/meshes/take_word.h"

#include <array>

namespace raytracer
{
    namespace
    {
        // A colour statement's r g b, or its one number for all three
        [[nodiscard]] bool takeMtlColor(std::string_view line, Float3& color)
        {
            auto r = Zero<Float>();
            if (!takeNumber(line, r))
            {
                return false;
            }
            if (restOfLine(line).empty())
            {
                color = Float3{r, r, r};
                return true;
            }
            auto g = Zero<Float>();
            auto b = Zero<Float>();
            if (!takeNumber(line, g) || !takeNumber(line, b))
            {
                return false;
            }
            color = Float3{r, g, b};
            return true;
        }

        // What an image statement tells: the file's name and the options that are read
        struct MtlImage
        {
            std::string name;
            // -imfchan r, g, b, m or l
            ImageChannel channel{ImageChannel::All};
            // -bm
            Float strength{One<Float>()};
            // -o, -s or -t: it lies elsewhere on the surface than without them
            bool placed{};
        };

        // An image statement's file name, what follows its options (-o, -s and -t with up to three numbers, -mm with
        // two, the others with one word), and of the options the channel (-imfchan), the bump multiplier (-bm) and
        // whether one of them moves, scales or bends the image
        [[nodiscard]] MtlImage mtlImage(std::string_view line)
        {
            MtlImage image;
            for (auto rest = restOfLine(line); !rest.empty() && rest.front() == '-'; rest = restOfLine(line))
            {
                const auto option = takeWord(line);
                if (option == "-imfchan")
                {
                    const auto channel = takeWord(line);
                    image.channel = channel == "r"   ? ImageChannel::Red
                                    : channel == "g" ? ImageChannel::Green
                                    : channel == "b" ? ImageChannel::Blue
                                    : channel == "m" ? ImageChannel::Alpha
                                    : channel == "l" ? ImageChannel::Luminance
                                                     : ImageChannel::All;
                    continue;
                }
                if (option == "-bm")
                {
                    // a multiplier that doesn't read leaves the image as it is
                    auto ahead = line;
                    if (auto strength = One<Float>(); takeNumber(ahead, strength))
                    {
                        image.strength = strength;
                        line = ahead;
                    }
                    else
                    {
                        static_cast<void>(takeWord(line));
                    }
                    continue;
                }
                if (option == "-o" || option == "-s" || option == "-t")
                {
                    const auto unplaced = option == "-s" ? One<Float>() : Zero<Float>();
                    auto number = Zero<Float>();
                    for (auto count = 0; count < 3; ++count)
                    {
                        auto ahead = line;
                        // a number that goes on as a word is the file's name ("2k_wood.png")
                        if (!takeNumber(ahead, number)
                            || (!ahead.empty() && TextBlanks.find(ahead.front()) == std::string_view::npos))
                        {
                            break;
                        }
                        image.placed = image.placed || number != unplaced;
                        line = ahead;
                    }
                }
                else
                {
                    // the option's values aren't read, only taken off the line
                    static_cast<void>(takeWord(line));
                    if (option == "-mm")
                    {
                        static_cast<void>(takeWord(line));
                    }
                }
            }
            image.name = restOfLine(line);
            return image;
        }
    }

    std::vector<MeshMaterial> parseMTL(std::string_view text, std::vector<std::string>& warnings)
    {
        std::vector<MeshMaterial> materials;
        warnings.clear();
        const auto warn = [&materials, &warnings](const std::string_view statement, const std::string_view what)
        {
            warnings.push_back(
                "the " + std::string(statement) + " of its material '" + materials.back().name + "' "
                + std::string(what)
            );
        };
        const auto unread = [&warn](const std::string_view statement)
        {
            warn(statement, "doesn't read, it is skipped");
        };
        const auto imageOf = [&warn](const std::string_view statement, const std::string_view rest)
        {
            auto image = mtlImage(rest);
            if (image.placed)
            {
                warn(statement, "without its options -o, -s and -t: the image lies as the texture coordinates say");
            }
            return image;
        };

        std::string_view line;
        while (nextLine(text, line))
        {
            const auto statement = takeWord(line);
            if (statement == "newmtl")
            {
                materials.emplace_back().name = restOfLine(line);
                continue;
            }
            if (materials.empty())
            {
                continue;
            }
            auto& material = materials.back();
            auto number = Zero<Float>();
            if (statement == "Kd" || statement == "Ks" || statement == "Ke")
            {
                auto& color = statement == "Kd" ? material.diffuse : statement == "Ks" ? material.specular
                                                                                         : material.emission;
                // (a colour by a spectrum's file or as XYZ isn't read)
                if (auto read = color; takeMtlColor(line, read))
                {
                    color = read;
                }
                else
                {
                    unread(statement);
                }
            }
            else if (statement == "Ns" || statement == "Ni" || statement == "Pr" || statement == "Pm")
            {
                if (!takeNumber(line, number))
                {
                    unread(statement);
                    continue;
                }
                (statement == "Ns" ? material.shininess : statement == "Ni" ? material.ior
                     : statement == "Pr" ? material.roughness : material.metallic) = number;
            }
            else if (statement == "d" || statement == "Tr")
            {
                // -halo: more opaque where the surface is seen edge-on; its opacity head-on is taken
                if (restOfLine(line).starts_with("-halo"))
                {
                    static_cast<void>(takeWord(line));
                }
                if (!takeNumber(line, number))
                {
                    unread(statement);
                    continue;
                }
                material.opacity = statement == "d" ? number : One<Float>() - number;
            }
            else if (statement == "illum")
            {
                if (auto illumination = material.illumination; takeNumber(line, illumination))
                {
                    material.illumination = illumination;
                }
                else
                {
                    unread(statement);
                }
            }
            else if (statement == "map_Kd")
            {
                material.diffuseTexture = imageOf(statement, line).name;
            }
            else if (statement == "map_Ke")
            {
                material.emissionTexture = imageOf(statement, line).name;
            }
            else if (statement == "map_Pr")
            {
                auto image = imageOf(statement, line);
                material.roughnessTexture = std::move(image.name);
                material.roughnessChannel = image.channel;
            }
            else if (statement == "map_Pm")
            {
                auto image = imageOf(statement, line);
                material.metallicTexture = std::move(image.name);
                material.metallicChannel = image.channel;
            }
            else if (statement == "map_d")
            {
                auto image = imageOf(statement, line);
                material.opacityTexture = std::move(image.name);
                material.opacityChannel = image.channel;
            }
            else if (statement == "map_Bump" || statement == "map_bump" || statement == "bump" || statement == "norm")
            {
                auto image = imageOf(statement, line);
                material.normalTexture = std::move(image.name);
                material.normalStrength = image.strength;
            }
        }
        return materials;
    }
}
