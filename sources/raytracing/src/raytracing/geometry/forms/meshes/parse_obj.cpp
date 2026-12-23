#include "raytracing/geometry/forms/meshes/parse_obj.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/next_line.h"
#include "raytracing/geometry/forms/meshes/take_number.h"
#include "raytracing/geometry/forms/meshes/take_word.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace raytracer
{
    namespace
    {
        // The index a face's corner names in a list of count entries: from 1, or below 0 back from the last entry;
        // false where the text is no number or names no entry
        [[nodiscard]] bool objIndex(std::string_view text, const ASizeT count, UInt& index)
        {
            auto written = std::int64_t{0};
            if (!takeNumber(text, written) || !text.empty() || written == 0)
            {
                return false;
            }
            const auto entries = static_cast<std::int64_t>(count);
            const auto resolved = written > 0 ? written - 1 : entries + written;
            if (resolved < 0 || resolved >= entries)
            {
                return false;
            }
            index = static_cast<UInt>(resolved);
            return true;
        }

        // Takes the part up to the next slash off a corner's word
        [[nodiscard]] std::string_view takeObjPart(std::string_view& word) noexcept
        {
            const auto slash = word.find('/');
            const auto part = word.substr(0, slash);
            word.remove_prefix(slash == std::string_view::npos ? word.size() : slash + 1);
            return part;
        }

        // A face's corner: what it names (position, texture coordinates, normal), ObjFacet::None for none
        using ObjCorner = std::array<UInt, 3>;

        [[nodiscard]] bool objCorner(std::string_view word, const ObjModel& model, ObjCorner& corner)
        {
            corner = {ObjFacet::None, ObjFacet::None, ObjFacet::None};
            if (!objIndex(takeObjPart(word), model.positions.size(), corner[0]))
            {
                return false;
            }
            const auto texCoord = takeObjPart(word);
            if (!texCoord.empty() && !objIndex(texCoord, model.texCoords.size(), corner[1]))
            {
                return false;
            }
            const auto normal = takeObjPart(word);
            return normal.empty() || objIndex(normal, model.normals.size(), corner[2]);
        }

        [[nodiscard]] bool takeObjVector(std::string_view& line, Float& x, Float& y, Float& z)
        {
            return takeNumber(line, x) && takeNumber(line, y) && takeNumber(line, z);
        }
    }

    bool parseOBJ(std::string_view text, ObjModel& model, std::string& error)
    {
        model = ObjModel{};
        const auto fail = [&model, &error](std::string reason)
        {
            model = ObjModel{};
            error = std::move(reason);
            return false;
        };

        auto material = Zero<UInt_32>();
        auto smoothingGroup = Zero<UInt_32>();
        std::vector<ObjCorner> corners;
        auto faces = Zero<ASizeT>();
        std::string_view line;
        while (nextLine(text, line))
        {
            const auto statement = takeWord(line);
            auto x = Zero<Float>();
            auto y = Zero<Float>();
            auto z = Zero<Float>();
            if (statement == "v")
            {
                if (!takeObjVector(line, x, y, z))
                {
                    return fail("its vertex " + std::to_string(model.positions.size() + 1) + " doesn't read");
                }
                model.positions.emplace_back(x, y, z, One<Float>());
            }
            else if (statement == "vt")
            {
                // a second coordinate is optional (0), a third one is skipped
                if (!takeNumber(line, x) || (!restOfLine(line).empty() && !takeNumber(line, y)))
                {
                    return fail(
                        "its texture coordinates " + std::to_string(model.texCoords.size() + 1) + " don't read"
                    );
                }
                model.texCoords.emplace_back(x, y);
            }
            else if (statement == "vn")
            {
                if (!takeObjVector(line, x, y, z))
                {
                    return fail("its normal " + std::to_string(model.normals.size() + 1) + " doesn't read");
                }
                model.normals.emplace_back(x, y, z, Zero<Float>());
            }
            else if (statement == "f")
            {
                ++faces;
                corners.clear();
                for (auto word = takeWord(line); !word.empty(); word = takeWord(line))
                {
                    if (!objCorner(word, model, corners.emplace_back()))
                    {
                        return fail(
                            "its face " + std::to_string(faces) + " doesn't read or names something that isn't there"
                        );
                    }
                }
                if (corners.size() < 3)
                {
                    return fail("its face " + std::to_string(faces) + " has fewer than three corners");
                }
                for (auto next = Two<ASizeT>(); next < corners.size(); ++next)
                {
                    const auto& a = corners.front();
                    const auto& b = corners[next - 1];
                    const auto& c = corners[next];
                    model.facets.push_back(ObjFacet{
                        {a[0], b[0], c[0]}, {a[1], b[1], c[1]}, {a[2], b[2], c[2]}, material, smoothingGroup
                    });
                }
            }
            else if (statement == "usemtl")
            {
                const auto name = restOfLine(line);
                const auto found = std::ranges::find(model.materials, name);
                if (name.empty())
                {
                    material = Zero<UInt_32>();
                }
                else
                {
                    material = static_cast<UInt_32>(found - model.materials.begin()) + One<UInt_32>();
                    if (found == model.materials.end())
                    {
                        model.materials.emplace_back(name);
                    }
                }
            }
            else if (statement == "mtllib")
            {
                const auto name = restOfLine(line);
                if (!name.empty() && std::ranges::find(model.libraries, name) == model.libraries.end())
                {
                    model.libraries.emplace_back(name);
                }
            }
            else if (statement == "s")
            {
                // "off", or what is no number: none
                auto group = Zero<UInt_32>();
                smoothingGroup = takeNumber(line, group) ? group : Zero<UInt_32>();
            }
        }
        if (model.facets.empty())
        {
            return fail("it has no faces");
        }
        return true;
    }
}
