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

        // An image statement's file name: what follows its options (-o, -s and -t with up to three numbers, -mm with
        // two, the others with one word)
        [[nodiscard]] std::string mtlImageName(std::string_view line)
        {
            for (auto rest = restOfLine(line); !rest.empty() && rest.front() == '-'; rest = restOfLine(line))
            {
                const auto option = takeWord(line);
                if (option == "-o" || option == "-s" || option == "-t")
                {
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
            return std::string(restOfLine(line));
        }
    }

    bool parseMTL(std::string_view text, std::vector<MeshMaterial>& materials, std::string& error)
    {
        materials.clear();
        const auto fail = [&materials, &error](const std::string_view statement)
        {
            error = "the " + std::string(statement) + " of its material '" + materials.back().name + "' doesn't read";
            materials.clear();
            return false;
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
                if (!takeMtlColor(line, color))
                {
                    return fail(statement);
                }
            }
            else if (statement == "Ns" || statement == "Ni" || statement == "Pr" || statement == "Pm")
            {
                if (!takeNumber(line, number))
                {
                    return fail(statement);
                }
                (statement == "Ns" ? material.shininess : statement == "Ni" ? material.ior
                     : statement == "Pr" ? material.roughness : material.metallic) = number;
            }
            else if (statement == "d" || statement == "Tr")
            {
                if (!takeNumber(line, number))
                {
                    return fail(statement);
                }
                material.opacity = statement == "d" ? number : One<Float>() - number;
            }
            else if (statement == "illum")
            {
                if (!takeNumber(line, material.illumination))
                {
                    return fail(statement);
                }
            }
            else if (statement == "map_Kd")
            {
                material.diffuseTexture = mtlImageName(line);
            }
            else if (statement == "map_Ke")
            {
                material.emissionTexture = mtlImageName(line);
            }
            else if (statement == "map_Pr")
            {
                material.roughnessTexture = mtlImageName(line);
            }
        }
        return true;
    }
}
