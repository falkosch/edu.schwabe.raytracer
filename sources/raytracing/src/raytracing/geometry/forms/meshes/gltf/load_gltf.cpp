#include "raytracing/geometry/forms/meshes/gltf/load_gltf.h"

#include "GltfFile.h"
#include "GltfTexturePlacement.h"
#include "read_accessor.h"
#include "read_material.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    namespace
    {
        using Object = GltfFile::Object;

        // More facets, or corners, than any memory holds
        constexpr std::uint64_t MostFacets = std::uint64_t{1} << 29;

        // The extensions whose data are read
        constexpr std::array ReadExtensions{
            std::string_view{"KHR_texture_transform"}, std::string_view{"KHR_mesh_quantization"},
            std::string_view{"KHR_materials_emissive_strength"}, std::string_view{"KHR_materials_ior"},
            std::string_view{"KHR_materials_transmission"},
        };

        // The numbers of a node's property; false where they are given and aren't as many finite ones
        template <std::size_t Count>
        [[nodiscard]] bool
        takeNumbers(const Object& node, const std::string_view key, std::array<Float, Count>& numbers)
        {
            if (!node.contains(key))
            {
                return true;
            }
            const auto* const values = GltfFile::array(node, key);
            if (!values || values->size() != Count)
            {
                return false;
            }
            for (std::size_t index = 0; index < Count; ++index)
            {
                const auto& value = (*values)[index];
                const auto number =
                    value.is_number() ? value.to_number<double>() : std::numeric_limits<double>::infinity();
                numbers[index] = static_cast<Float>(number);
                if (!std::isfinite(numbers[index]))
                {
                    return false;
                }
            }
            return true;
        }

        // A node's transform: its matrix, or its scale, rotation and translation
        [[nodiscard]] std::optional<MFloat4x4> transformOf(const Object& node)
        {
            if (node.contains("matrix"))
            {
                // column by column
                std::array<Float, 16> m{};
                if (!takeNumbers(node, "matrix", m))
                {
                    return std::nullopt;
                }
                return transpose(MFloat4x4(
                    Float4(m[0], m[1], m[2], m[3]), Float4(m[4], m[5], m[6], m[7]), Float4(m[8], m[9], m[10], m[11]),
                    Float4(m[12], m[13], m[14], m[15])
                ));
            }
            std::array t{Zero<Float>(), Zero<Float>(), Zero<Float>()};
            std::array r{Zero<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()};
            std::array s{One<Float>(), One<Float>(), One<Float>()};
            if (!takeNumbers(node, "translation", t) || !takeNumbers(node, "rotation", r)
                || !takeNumbers(node, "scale", s)) {
                return std::nullopt;
            }
            // the quaternion's rotation matrix, its columns the turned axes
            const auto given = Float4(r[0], r[1], r[2], r[3]);
            const auto squared = horizontalSum(given * given);
            const auto q = squared > Zero<Float>() ? given / Float4(vectorization::sqrt(squared)) : OneW<Float4>();
            const auto two = Two<Float4>();
            const auto xs = two * q * xxxx(q);
            const auto ys = two * q * yyyy(q);
            const auto zs = two * q * zzzz(q);
            const auto scaling = Float4(s[0], s[1], s[2], One<Float>());
            return MFloat4x4(
                Float4(One<Float>() - y(ys) - z(zs), y(xs) - w(zs), z(xs) + w(ys), t[0]) * scaling,
                Float4(y(xs) + w(zs), One<Float>() - x(xs) - z(zs), z(ys) - w(xs), t[1]) * scaling,
                Float4(z(xs) - w(ys), z(ys) + w(xs), One<Float>() - x(xs) - y(ys), t[2]) * scaling, OneW<Float4>()
            );
        }

        // How a node's transform takes directions
        struct Directions
        {
            // the transform's axes, w 0
            Float4 columns[3];
            // normals: the cofactors, times the determinant's sign
            Float4 cofactors[3];
            // whether it mirrors
            bool mirrored{};

            explicit Directions(const MFloat4x4& transform) noexcept
            {
                const auto axes = transpose(transform);
                columns[0] = zeroW(axes.row0);
                columns[1] = zeroW(axes.row1);
                columns[2] = zeroW(axes.row2);
                cofactors[0] = cross3(columns[1], columns[2]);
                mirrored = dot3(columns[0], cofactors[0]) < Zero<Float>();
                const auto sign = Float4(mirrored ? NegativeOne<Float>() : One<Float>());
                cofactors[0] = cofactors[0] * sign;
                cofactors[1] = cross3(columns[2], columns[0]) * sign;
                cofactors[2] = cross3(columns[0], columns[1]) * sign;
            }

            [[nodiscard]] static Float4 combined(const Float4 (&axes)[3], const Float4& v) noexcept
            {
                return zeroW(axes[0] * xxxx(v) + axes[1] * yyyy(v) + axes[2] * zzzz(v));
            }
        };

        // A material as the primitives take it
        struct ReadMaterial
        {
            // its number in the facets, 0 before its first use
            UInt_32 number{};
            GltfTexturePlacement placement;
            bool invisible{};
            bool hasNormalMap{};
        };

        class Reader
        {
        public:
            Reader(GltfFile& gltfIn, const std::string& nameIn, GltfModel& modelIn, std::string& errorIn)
                : gltf(gltfIn), name(nameIn), model(modelIn), error(errorIn)
            {
            }

            [[nodiscard]] bool read()
            {
                if (!takesExtensions())
                {
                    return false;
                }
                const auto* const all = GltfFile::array(gltf.root(), "materials");
                materials.resize(all ? all->size() : 0);
                if (!readNodes())
                {
                    return false;
                }
                if (model.mesh.facets.empty())
                {
                    error = "it has no triangles";
                    return false;
                }
                if (!model.tangents.empty())
                {
                    fillTangents();
                }
                model.warnings.assign(warnings.begin(), warnings.end());
                return true;
            }

        private:
            GltfFile& gltf;
            const std::string& name;
            GltfModel& model;
            std::string& error;
            std::vector<ReadMaterial> materials;
            std::set<std::string> warnings;

            [[nodiscard]] bool fails(std::string reason)
            {
                error = std::move(reason);
                return false;
            }

            // The names of a list of extensions that aren't read
            [[nodiscard]] std::vector<std::string_view> unreadOf(const std::string_view list) const
            {
                std::vector<std::string_view> unread;
                const auto* const names = GltfFile::array(gltf.root(), list);
                for (std::size_t index = 0; names && index < names->size(); ++index)
                {
                    const auto* const text = (*names)[index].if_string();
                    const auto given = text ? std::string_view{text->data(), text->size()} : std::string_view{};
                    if (text && std::ranges::find(ReadExtensions, given) == ReadExtensions.end())
                    {
                        unread.push_back(given);
                    }
                }
                return unread;
            }

            // Refuses a file that its reader has to know an extension for, but for those that change how it looks alone
            [[nodiscard]] bool takesExtensions()
            {
                for (const auto required : unreadOf("extensionsRequired"))
                {
                    if (!required.starts_with("KHR_materials_") && required != "KHR_lights_punctual")
                    {
                        return fails("it needs the extension " + std::string{required} + ", which isn't supported");
                    }
                }
                if (const auto unread = unreadOf("extensionsUsed"); !unread.empty())
                {
                    std::string list;
                    for (const auto extension : unread)
                    {
                        list += (list.empty() ? "" : ", ") + std::string{extension};
                    }
                    warnings.insert("without its extensions " + list);
                }
                return true;
            }

            // The nodes to start from: those of the scene to show, or, without scenes, those that no other one holds
            [[nodiscard]] std::vector<ASizeT> rootNodes() const
            {
                std::vector<ASizeT> roots;
                const auto take = [&roots](const boost::json::array* const nodes)
                {
                    for (std::size_t index = 0; nodes && index < nodes->size(); ++index)
                    {
                        if (const auto node = GltfFile::count((*nodes)[index]))
                        {
                            roots.push_back(*node);
                        }
                    }
                };
                const auto shown = GltfFile::count(gltf.root(), "scene").value_or(Zero<ASizeT>());
                if (const auto* const scene = gltf.element("scenes", shown))
                {
                    take(GltfFile::array(*scene, "nodes"));
                    return roots;
                }
                const auto* const nodes = GltfFile::array(gltf.root(), "nodes");
                std::vector<bool> held(nodes ? nodes->size() : 0);
                for (std::size_t index = 0; index < held.size(); ++index)
                {
                    const auto* const node = gltf.element("nodes", index);
                    const auto* const children = node ? GltfFile::array(*node, "children") : nullptr;
                    for (std::size_t child = 0; children && child < children->size(); ++child)
                    {
                        if (const auto place = GltfFile::count((*children)[child]); place && *place < held.size())
                        {
                            held[*place] = true;
                        }
                    }
                }
                for (std::size_t index = 0; index < held.size(); ++index)
                {
                    if (!held[index])
                    {
                        roots.push_back(index);
                    }
                }
                return roots;
            }

            [[nodiscard]] bool readNodes()
            {
                struct Placed
                {
                    ASizeT node{};
                    MFloat4x4 parent;
                };
                const auto* const nodes = GltfFile::array(gltf.root(), "nodes");
                std::vector<bool> visited(nodes ? nodes->size() : 0);
                std::vector<Placed> open;
                const auto roots = rootNodes();
                for (const auto root : roots | std::views::reverse)
                {
                    open.push_back({root, Identity<MFloat4x4>()});
                }
                if (visited.empty())
                {
                    // a library of meshes: all of them
                    for (auto mesh = Zero<ASizeT>(); gltf.element("meshes", mesh); ++mesh)
                    {
                        if (!readMesh(mesh, Identity<MFloat4x4>()))
                        {
                            return false;
                        }
                    }
                }
                while (!open.empty())
                {
                    const auto placed = open.back();
                    open.pop_back();
                    const auto* const node = gltf.element("nodes", placed.node);
                    if (!node || visited[placed.node])
                    {
                        return fails("its nodes are no trees: node " + std::to_string(placed.node));
                    }
                    visited[placed.node] = true;
                    const auto local = transformOf(*node);
                    if (!local)
                    {
                        return fails("its node " + std::to_string(placed.node) + " has a transform that doesn't read");
                    }
                    const auto transform = placed.parent * *local;
                    if (const auto mesh = GltfFile::count(*node, "mesh"))
                    {
                        // a skinned mesh is placed by its bones alone, which leave it as it is in its bind pose
                        const auto skinned = node->contains("skin");
                        if (skinned)
                        {
                            warnings.insert("without its skin: the mesh as in its bind pose");
                        }
                        if (!readMesh(*mesh, skinned ? Identity<MFloat4x4>() : transform))
                        {
                            return false;
                        }
                    }
                    const auto* const children = GltfFile::array(*node, "children");
                    for (auto child = children ? children->size() : 0; child > 0; --child)
                    {
                        const auto index = GltfFile::count((*children)[child - 1]);
                        open.push_back({index.value_or(visited.size()), transform});
                    }
                }
                return true;
            }

            [[nodiscard]] bool readMesh(const ASizeT index, const MFloat4x4& transform)
            {
                const auto* const mesh = gltf.element("meshes", index);
                const auto* const primitives = mesh ? GltfFile::array(*mesh, "primitives") : nullptr;
                if (!primitives)
                {
                    return fails("its mesh " + std::to_string(index) + " isn't there");
                }
                for (std::size_t place = 0; place < primitives->size(); ++place)
                {
                    const auto* const primitive = (*primitives)[place].if_object();
                    if (!primitive || !readPrimitive(*primitive, transform))
                    {
                        return !error.empty() ? false : fails("its mesh " + std::to_string(index) + " doesn't read");
                    }
                }
                return true;
            }

            // The material of a primitive, read at its first use; nullptr where it has none
            [[nodiscard]] const ReadMaterial* materialOf(const Object& primitive)
            {
                const auto index = GltfFile::count(primitive, "material");
                if (!index || *index >= materials.size())
                {
                    return nullptr;
                }
                auto& material = materials[*index];
                if (material.number == Zero<UInt_32>())
                {
                    auto described = readMaterial(gltf, *index, name, material.placement, warnings);
                    // the scene's replacements find a mesh's materials by their names
                    const auto taken = [this](const std::string& given)
                    {
                        return std::ranges::find(model.mesh.materials, given) != model.mesh.materials.end();
                    };
                    if (taken(described.name))
                    {
                        described.name += " (" + std::to_string(*index) + ")";
                    }
                    material.invisible = described.invisible;
                    material.hasNormalMap = !described.normalTexture.empty();
                    model.mesh.materials.push_back(described.name);
                    model.materials.push_back(std::move(described));
                    material.number = static_cast<UInt_32>(model.materials.size());
                }
                return &material;
            }

            // The vectors of one of a primitive's attributes, as many as it has vertices; none where it isn't there
            [[nodiscard]] bool readAttribute(
                const Object& attributes, const std::string& key, const std::string_view type, const std::size_t count,
                std::vector<Float4>& vectors
            )
            {
                const auto accessor = GltfFile::count(attributes, key);
                if (!accessor)
                {
                    return true;
                }
                if (!readVectors(gltf, *accessor, {type}, vectors, error))
                {
                    return false;
                }
                return vectors.size() == count || fails("a primitive's " + key + " aren't as many as its positions");
            }

            [[nodiscard]] bool readPrimitive(const Object& primitive, const MFloat4x4& transform)
            {
                constexpr ASizeT Triangles = 4;
                constexpr ASizeT Strip = 5;
                constexpr ASizeT Fan = 6;
                const auto mode = GltfFile::count(primitive, "mode").value_or(Triangles);
                if (mode < Triangles || mode > Fan)
                {
                    warnings.insert("without its points and lines");
                    return true;
                }
                const auto* const attributes = GltfFile::object(primitive, "attributes");
                const auto positionsAt = attributes ? GltfFile::count(*attributes, "POSITION") : std::nullopt;
                if (!positionsAt)
                {
                    return fails("a primitive has no positions");
                }
                const auto* const material = materialOf(primitive);
                if (material && material->invisible)
                {
                    warnings.insert("without the facets of its materials that are cut out as a whole");
                    return true;
                }
                if (primitive.contains("targets"))
                {
                    warnings.insert("without its morph targets");
                }
                if (attributes->contains("COLOR_0"))
                {
                    warnings.insert("without its vertices' colours");
                }

                std::vector<Float4> positions;
                std::vector<Float4> normals;
                std::vector<Float4> tangents;
                std::vector<Float4> texCoords;
                const auto placement = material ? material->placement : GltfTexturePlacement{};
                if (!readVectors(gltf, *positionsAt, {"VEC3"}, positions, error)
                    || !readAttribute(*attributes, "NORMAL", "VEC3", positions.size(), normals)
                    || !readAttribute(
                        *attributes, "TEXCOORD_" + std::to_string(placement.set), "VEC2", positions.size(), texCoords
                    )
                    // without normals of its own a primitive is flat, and its tangents don't count
                    || (material && material->hasNormalMap && !normals.empty()
                        && !readAttribute(*attributes, "TANGENT", "VEC4", positions.size(), tangents)))
                {
                    return false;
                }

                std::vector<std::uint32_t> indices;
                if (primitive.contains("indices"))
                {
                    // (one that is no number names none)
                    if (!readIndices(gltf, GltfFile::count(primitive, "indices").value_or(MostFacets), indices, error))
                    {
                        return false;
                    }
                }
                const auto indexed = !indices.empty();
                const auto corners = indexed ? indices.size() : positions.size();
                const auto facetCount = mode == Triangles ? corners / 3 : corners < 3 ? 0 : corners - 2;
                auto& mesh = model.mesh;
                if (mesh.facets.size() + facetCount > MostFacets
                    || mesh.positions.size() + positions.size() > MostFacets)
                {
                    return fails("it has too many facets");
                }

                const auto firstPosition = static_cast<UInt>(mesh.positions.size());
                const auto firstNormal = static_cast<UInt>(mesh.normals.size());
                const auto firstTexCoord = static_cast<UInt>(mesh.texCoords.size());
                const Directions directions(transform);
                const auto most = Float4(std::numeric_limits<Float>::max());
                for (const auto& position : positions)
                {
                    const auto placed = oneW(transform * oneW(position));
                    // (not for one that is no number either)
                    if (!allTrue(abs(placed) <= most))
                    {
                        return fails("a position is no finite number");
                    }
                    mesh.positions.push_back(placed);
                }
                for (const auto& normal : normals)
                {
                    mesh.normals.push_back(Directions::combined(directions.cofactors, normal));
                }
                for (const auto& texCoord : texCoords)
                {
                    mesh.texCoords.push_back(placement.place(texCoord));
                }

                if (!tangents.empty())
                {
                    fillTangents();
                }
                mesh.facets.reserve(mesh.facets.size() + facetCount);
                for (auto facet = Zero<ASizeT>(); facet < facetCount; ++facet)
                {
                    // the specification's order of a strip's and a fan's corners
                    std::array<ASizeT, 3> at{3 * facet, 3 * facet + 1, 3 * facet + 2};
                    if (mode == Strip)
                    {
                        at = {facet, facet + 1 + facet % 2, facet + 2 - facet % 2};
                    }
                    else if (mode == Fan)
                    {
                        at = {facet + 1, facet + 2, Zero<ASizeT>()};
                    }
                    if (directions.mirrored)
                    {
                        std::swap(at[1], at[2]);
                    }
                    ObjFacet added;
                    std::array<UInt, 3> vertices{};
                    for (std::size_t corner = 0; corner < 3; ++corner)
                    {
                        const auto vertex =
                            indexed ? static_cast<UInt>(indices[at[corner]]) : static_cast<UInt>(at[corner]);
                        if (vertex >= positions.size())
                        {
                            return fails("a facet names a vertex that isn't there");
                        }
                        vertices[corner] = vertex;
                        added.positions[corner] = firstPosition + vertex;
                        added.normals[corner] = normals.empty() ? ObjFacet::None : firstNormal + vertex;
                        added.texCoords[corner] = texCoords.empty() ? ObjFacet::None : firstTexCoord + vertex;
                    }
                    added.material = material ? material->number : Zero<UInt_32>();
                    mesh.facets.push_back(added);
                    if (!tangents.empty())
                    {
                        const auto tangentOf = [&](const UInt vertex)
                        {
                            const auto turned = Directions::combined(directions.columns, tangents[vertex]);
                            const auto square = dot3(turned, turned);
                            // (none where it is no number either)
                            return square > Zero<Float>() && square <= std::numeric_limits<Float>::max()
                                       ? normalize3(turned)
                                       : Zero<Float4>();
                        };
                        // the bitangent's side: a mirrored cross product points the other way
                        const auto side =
                            w(tangents[vertices[0]]) < Zero<Float>() ? NegativeOne<Float>() : One<Float>();
                        model.tangents.emplace_back(
                            replaceW(tangentOf(vertices[0]), directions.mirrored ? -side : side),
                            tangentOf(vertices[1]), tangentOf(vertices[2])
                        );
                    }
                }
                return true;
            }

            // The facets so far that came without tangents
            void fillTangents()
            {
                model.tangents.resize(model.mesh.facets.size(), Facet{Zero<Float4>(), Zero<Float4>(), Zero<Float4>()});
            }
        };
    }

    bool loadGltf(const std::string& filename, const std::string& name, GltfModel& model, std::string& error)
    {
        model = GltfModel{};
        error.clear();
        try
        {
            if (auto gltf = GltfFile::open(filename, error); gltf && Reader(*gltf, name, model, error).read())
            {
                return true;
            }
        }
        catch (const std::exception& failure)
        {
            // out of memory
            error = failure.what();
        }
        model = GltfModel{};
        return false;
    }
}
