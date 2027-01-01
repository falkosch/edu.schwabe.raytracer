#include "raytracing/scene/Resources.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/clamp_texels.h"
#include "raytracing/common/load_coded_image.h"
#include "raytracing/geometry/forms/landscape/dig_pits.h"
#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/landscape/level_clearings.h"
#include "raytracing/geometry/forms/tree/damage_tree.h"
#include "raytracing/geometry/forms/tree/grow_tree.h"
#include "raytracing/geometry/forms/tree/tree_facets.h"
#include "raytracing/geometry/forms/meshes/gltf/GltfImageName.h"
#include "raytracing/geometry/forms/meshes/gltf/load_gltf_image.h"
#include "raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/VoxelizationKDTreeTraverser.h"

#include <logging.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <ranges>
#include <string>

static const auto Log = logging::scope("Resources");

namespace raytracer
{
    namespace
    {
        // From so many trees on, each grows on a thread of its own: fewer are done sooner one after the other
        constexpr auto LeastTreesAtOnce = 6;

        // The extension of the name, in lower case
        [[nodiscard]] std::string extensionOf(const std::string& identifier)
        {
            auto extension = std::filesystem::path(identifier).extension().string();
            std::ranges::transform(extension, extension.begin(), [](const unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return extension;
        }

        using LinearLoader = std::unique_ptr<HDRImage> (*)(const std::string&);

        // The loader of a texture's scene-linear file by its extension, or none (a .ppm)
        [[nodiscard]] LinearLoader linearLoaderOf(const std::string& identifier)
        {
            const auto extension = extensionOf(identifier);
            if (extension == ".pfm")
            {
                return &HDRImage::loadPFM;
            }
            if (extension == ".hdr")
            {
                return &HDRImage::loadHDR;
            }
            if (extension == ".exr")
            {
                return &HDRImage::loadEXR;
            }
            return nullptr;
        }

        using BitmapLoader = std::unique_ptr<Bitmap> (*)(const std::string&);

        // The loader of an image the system decodes, by the name's extension (display-encoded, as a .ppm is); none
        // for other names
        [[nodiscard]] BitmapLoader codedImageLoaderOf(const std::string& identifier)
        {
            const auto extension = extensionOf(identifier);
            if (extension == ".png")
            {
                return &Bitmap::loadPNG;
            }
            return extension == ".jpg" || extension == ".jpeg" ? &Bitmap::loadJPEG : nullptr;
        }

        // The bytes of an image of a glTF file in data/meshes, those of a file it names from data/textures where there
        // is none beside it; none, with an error in the log, where it doesn't read
        [[nodiscard]] std::vector<unsigned char> readGltfImage(const GltfImageName& name)
        {
            std::vector<unsigned char> bytes;
            std::string error;
            if (!loadGltfImage("meshes/" + name.file, name.image, "textures/", bytes, error))
            {
                Log.error([name = name.text(), error] { return "Image " + name + " doesn't load: " + error; });
                bytes.clear();
            }
            return bytes;
        }

        // The bitmap of an image of a glTF file, by its name (GltfImageName)
        [[nodiscard]] std::unique_ptr<Bitmap> loadGltfBitmap(const std::string& identifier)
        {
            const auto name = GltfImageName::of(identifier);
            const auto bytes = name ? readGltfImage(*name) : std::vector<unsigned char>{};
            return bytes.empty() ? nullptr : Bitmap::decodeCoded(bytes, identifier);
        }

        // An image of data/textures as a mesh's file names it (the file's name without its folders), or one of a glTF
        // file (GltfImageName), with its alpha: 4 bytes per texel, the rows from the bottom. A PNG or JPEG file; false,
        // with an error in the log, where it doesn't load.
        struct MeshImage
        {
            ASizeT width{};
            ASizeT height{};
            std::vector<unsigned char> bgra;

            [[nodiscard]] bool load(const std::string& written, const std::string& mesh)
            {
                auto w = 0;
                auto h = 0;
                if (const auto embedded = GltfImageName::of(written))
                {
                    const auto bytes = readGltfImage(*embedded);
                    if (bytes.empty() || !decodeCodedImage(bytes, written, w, h, bgra, true) || w <= 0 || h <= 0)
                    {
                        return false;
                    }
                    width = static_cast<ASizeT>(w);
                    height = static_cast<ASizeT>(h);
                    return true;
                }
                const auto name = written.substr(written.find_last_of("/\\") + 1);
                const auto extension = extensionOf(name);
                const auto png = extension == ".png";
                if ((!png && extension != ".jpg" && extension != ".jpeg")
                    || !loadCodedImage("textures/" + name, png ? "PNG" : "JPEG", w, h, bgra, true) || w <= 0 || h <= 0)
                {
                    Log.error([name, mesh]
                    {
                        return mesh + ": its image '" + name + "' doesn't load from data/textures (a PNG or JPEG file)";
                    });
                    return false;
                }
                width = static_cast<ASizeT>(w);
                height = static_cast<ASizeT>(h);
                return true;
            }
        };

        // The cutouts and normal maps of an OBJ or glTF mesh's materials, as its file names them: the mesh's own, as
        // its shape is
        void loadMeshMaps(Mesh& mesh, const std::string& file)
        {
            const auto& materials = mesh.getMaterials();
            for (auto index = Zero<ASizeT>(); index < materials.size(); ++index)
            {
                const auto& material = materials[index];
                if (MeshImage image; !material.opacityTexture.empty() && image.load(material.opacityTexture, file))
                {
                    auto mask = std::make_shared<const CutoutMask>(
                        CutoutMask::ofImage(
                            image.width, image.height, image.bgra, material.opacityChannel, material.opacityThreshold
                        )
                    );
                    // an image that is opaque everywhere takes no test
                    if (mask->cutsAnything())
                    {
                        mesh.setCutout(index + One<ASizeT>(), std::move(mask));
                        Log.info([file, name = material.name, image = material.opacityTexture]
                        {
                            return file + ": its material " + name + " cut out by " + image;
                        });
                    }
                }
                if (MeshImage image; !material.normalTexture.empty()
                    && material.normalStrength != Zero<Float>() && image.load(material.normalTexture, file))
                {
                    mesh.setNormalMap(
                        index + One<ASizeT>(),
                        std::make_shared<const NormalMap>(
                            image.width, image.height, std::move(image.bgra), material.normalStrength
                        )
                    );
                    Log.info([file, name = material.name, image = material.normalTexture]
                    {
                        return file + ": its material " + name + " with the normals of " + image;
                    });
                }
            }
        }

        // Whether two landscapes have the same ground but for their clearings and pits, and how fine their meshes are
        [[nodiscard]] bool sameGround(const LandscapeParameters& a, const LandscapeParameters& b)
        {
            auto other = a;
            other.clearings = b.clearings;
            other.pits = b.pits;
            other.depth = b.depth;
            other.coarseness = b.coarseness;
            return other == b;
        }

        // The name of a .ppm texture without its extension, which the cache keys it by
        [[nodiscard]] std::string ppmNameOf(const std::string& identifier)
        {
            return extensionOf(identifier) == ".ppm" ? identifier.substr(0, identifier.size() - 4) : identifier;
        }
    }

    Resources::Resources()
        : meshTreeBalancer([]
        {
            // return std::make_unique<RotatingAxisKDTreeBalancer>();
            // return std::make_unique<MaxAxisKDTreeBalancer>();
            // return std::make_unique<MedianKDTreeBalancer>();
            // return std::make_unique<ArithmeticMeanKDTreeBalancer>();
            // return std::make_unique<FixedIterationsSAHKDTreeBalancer>(5);
            // return std::make_unique<BruteForceSAHKDTreeBalancer>();
            return std::make_unique<ObjectSAHKDTreeBalancer>();
        })
    {
        meshes["triangle"] = {Mesh::buildTriangleMesh(), scene, true};
        meshes["plane"] = {Mesh::buildPlaneMesh(), scene, true};
        meshes["cube"] = {Mesh::buildCubeMesh(), scene, true};

        // revertedNormalsCheckList.push_back("meshes/cone.off");
        std::ranges::sort(revertedNormalsCheckList);
    }

    Resources::~Resources() = default;

    Resources::Counts Resources::counts() const noexcept
    {
        return {meshes.size(), textures.size(), profiles.size(), gobos.size(), landscapes.size(), trees.size()};
    }

    void Resources::beginScene() noexcept
    {
        sceneBegan = true;
    }

    bool Resources::retriesLoads() const noexcept
    {
        const auto failed = [](const auto& entry) { return entry.second.failed; };
        return sceneBegan
            && (std::ranges::any_of(meshes, failed) || std::ranges::any_of(textures, failed)
                || std::ranges::any_of(profiles, failed) || std::ranges::any_of(gobos, failed));
    }

    void Resources::startBuild()
    {
        if (!sceneBegan)
        {
            return;
        }
        sceneBegan = false;
        ++scene;
        const auto failed = [](const auto& entry) { return entry.second.failed; };
        std::erase_if(meshes, failed);
        std::erase_if(textures, failed);
        std::erase_if(profiles, failed);
        std::erase_if(gobos, failed);
    }

    void Resources::finishBuild()
    {
        releaseGltfImageFile();
        // fetched by this scene or the one before it
        const auto unused = [this](const auto& entry)
        {
            return !entry.second.builtIn && entry.second.scene + One<UInt_32>() < scene;
        };
        const auto before = counts();
        std::erase_if(meshes, unused);
        std::erase_if(textures, unused);
        std::erase_if(profiles, unused);
        std::erase_if(gobos, unused);
        const auto old = [this](const auto& kept) { return kept.scene + One<UInt_32>() < scene; };
        std::erase_if(landscapes, old);
        std::erase_if(trees, old);
        if (const auto after = counts(); after != before)
        {
            Log.info([before, after]
            {
                return "Released " + std::to_string(before.meshes - after.meshes) + " meshes, "
                    + std::to_string(before.textures - after.textures) + " textures, "
                    + std::to_string(before.profiles - after.profiles) + " profiles, "
                    + std::to_string(before.gobos - after.gobos) + " gobos, "
                    + std::to_string(before.landscapes - after.landscapes) + " landscapes and "
                    + std::to_string(before.trees - after.trees) + " trees that the last two scenes don't use";
            });
        }
    }

    bool Resources::hasRevertedNormals(const std::string& identifier) const noexcept
    {
        return std::ranges::binary_search(revertedNormalsCheckList, identifier);
    }

    Mesh* Resources::getMesh(const std::string& identifier)
    {
        auto found = meshes.find(identifier);
        if (found == meshes.end())
        {
            const auto obj = extensionOf(identifier) == ".obj";
            const auto gltf = GltfImageName::isGltfFile(identifier);
            const std::string file = obj || gltf ? "meshes/" + identifier : "meshes/" + identifier + ".off";
            found = meshes.find(file);

            if (found == meshes.end())
            {
                auto traverser = std::make_unique<WideKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<NaiveKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<VoxelizationKDTreeTraverser<FacetIntersection>>();

                auto newMesh =
                    obj ? Mesh::loadFromObjFile(file, std::move(traverser), meshTreeBalancer())
                    : gltf
                        ? Mesh::loadFromGltfFile(file, identifier, std::move(traverser), meshTreeBalancer())
                        : Mesh::loadFromOffFile(
                              file, hasRevertedNormals(file), std::move(traverser), meshTreeBalancer()
                          );
                if (obj || gltf)
                {
                    loadMeshMaps(*newMesh, file);
                }
                auto* ptr = newMesh.get();
                const auto failed = newMesh->getFaceCount() == Zero<ASizeT>();
                meshes[file] = {std::move(newMesh), scene, false, failed};
                return ptr;
            }
        }
        found->second.scene = scene;
        return found->second.value.get();
    }

    Landscape Resources::getLandscape(const LandscapeParameters& parameters)
    {
        const auto held = std::ranges::find(landscapes, parameters, &KeptLandscape::parameters);
        if (held != landscapes.end())
        {
            held->scene = scene;
            return held->landscape;
        }
        const auto start = std::chrono::steady_clock::now();
        const auto alike = std::ranges::find_if(landscapes, [&parameters](const KeptLandscape& kept)
        {
            return sameGround(kept.parameters, parameters);
        });
        KeptLandscape made;
        made.parameters = parameters;
        made.ground = alike != landscapes.end()
                          ? alike->ground
                          : std::make_shared<const HeightGrid>(generateGround(parameters));
        const auto heightSeconds =
            std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - start).count();
        auto levelled = *made.ground;
        made.landscape.clearingHeights = levelClearings(levelled, parameters.clearings);
        if (parameters.coarseness > One<UInt_32>())
        {
            levelled = levelled.coarser(parameters.coarseness);
        }
        const auto dug = digPits(levelled, parameters.pits);
        made.landscape.lowest = min(levelled.lowest(), dug.lowest());
        made.landscape.highest = levelled.highest();
        made.mesh = Mesh::buildLandscapeMesh(
            levelled, parameters.depth, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
            meshTreeBalancer(), dug
        );
        made.landscape.mesh = made.mesh;
        made.landscape.seconds = std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - start).count();
        made.scene = scene;
        Log.info([
            faces = made.mesh->getFaceCount(), bytes = made.mesh->getMemory().total(), seconds = made.landscape.seconds,
            heightSeconds
        ]
        {
            return std::format(
                "Landscape: {} faces, {:.1f} MB, generated in {:.3f}s, its heights in {:.3f}s", faces,
                static_cast<Float_64>(bytes) / 1e6, seconds, heightSeconds
            );
        });
        landscapes.push_back(std::move(made));
        return landscapes.back().landscape;
    }

    Tree Resources::getTree(const TreeParameters& parameters)
    {
        const auto held = std::ranges::find(trees, parameters, &KeptTree::parameters);
        if (held != trees.end())
        {
            held->scene = scene;
            return held->tree;
        }
        trees.push_back(grownTree(parameters));
        return trees.back().tree;
    }

    void Resources::growTrees(const std::vector<TreeParameters>& wanted)
    {
        std::vector<const TreeParameters*> missing;
        for (const auto& parameters : wanted)
        {
            if (std::ranges::find(trees, parameters, &KeptTree::parameters) == trees.end()
                && std::ranges::none_of(missing, [&](const auto* const other) { return *other == parameters; }))
            {
                missing.push_back(&parameters);
            }
        }
        std::vector<KeptTree> grown(missing.size());
        const auto count = static_cast<int>(missing.size());
        // (within the threads of this loop, a tree's own loops take one thread each)
#pragma omp parallel for schedule(dynamic, 1) if (count >= LeastTreesAtOnce)
        for (auto index = 0; index < count; ++index)
        {
            grown[static_cast<ASizeT>(index)] = grownTree(*missing[static_cast<ASizeT>(index)]);
        }
        std::ranges::move(grown, std::back_inserter(trees));
    }

    Resources::KeptTree Resources::grownTree(const TreeParameters& parameters) const
    {
        const auto start = std::chrono::steady_clock::now();
        KeptTree made;
        made.parameters = parameters;
        const auto grown = growTree(parameters);
        const auto damaged = parameters.damage.isNone() ? std::optional<TreeSkeleton>{}
                                                        : damageTree(grown, parameters.damage);
        const auto& skeleton = damaged ? *damaged : grown;
        made.mesh = Mesh::buildTreeMesh(
            treeFacets(skeleton, parameters.leaves.shape, parameters.leaves.width),
            std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), meshTreeBalancer()
        );
        made.tree.mesh = made.mesh;
        for (const auto& level : skeleton.levels)
        {
            made.tree.branches += level.getCount();
        }
        made.tree.leaves = skeleton.leafCount;
        made.tree.limited = skeleton.limited;
        made.tree.seconds = std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - start).count();
        made.scene = scene;
        // (without the tree itself: the log would hold its mesh for a while)
        Log.info([
            branches = made.tree.branches, leaves = made.tree.leaves, faces = made.mesh->getFaceCount(),
            bytes = made.mesh->getMemory().total(), seconds = made.tree.seconds
        ]
        {
            return std::format(
                "Tree: {} branches, {} leaves, {} faces, {:.1f} MB, generated in {:.3f}s", branches, leaves, faces,
                static_cast<Float_64>(bytes) / 1e6, seconds
            );
        });
        if (made.tree.limited)
        {
            Log.warn([] { return "Tree: more facets than a mesh takes, some of its branches or leaves are left out"; });
        }
        return made;
    }

    void Resources::releaseGenerated()
    {
        // by the kept one itself: its mesh, and what it hands out
        const auto unheld = [this](const auto& kept)
        {
            constexpr auto Held = 2;
            return kept.scene == scene && kept.mesh.use_count() == Held;
        };
        std::erase_if(landscapes, unheld);
        std::erase_if(trees, unheld);
    }

    void Resources::setMeshTreeBalancer(std::function<std::unique_ptr<const KDTreeBalancer>()> balancerFactory)
    {
        meshTreeBalancer = std::move(balancerFactory);
        for (const auto& kept : meshes | std::views::values)
        {
            // a file that didn't load has no facets to build a tree over
            if (kept.value->getFaceCount() > Zero<ASizeT>())
            {
                kept.value->setTreeBalancer(meshTreeBalancer());
            }
        }
        for (const auto& kept : landscapes)
        {
            kept.mesh->setTreeBalancer(meshTreeBalancer());
        }
        for (const auto& kept : trees)
        {
            // (one of a trunk too thin for an area has no facets)
            if (kept.mesh->getFaceCount() > Zero<ASizeT>())
            {
                kept.mesh->setTreeBalancer(meshTreeBalancer());
            }
        }
    }

    HDRImage* Resources::loadBitmap(
        const std::string& file, const std::string& cacheKey, const bool srgbColorConversion,
        std::unique_ptr<Bitmap> (*const loader)(const std::string&)
    )
    {
        if (const auto found = textures.find(cacheKey); found != textures.end())
        {
            found->second.scene = scene;
            return found->second.value.get();
        }
        const auto loadedBitmap = loader(file);
        if (!loadedBitmap)
        {
            // a texture named in a scene file that doesn't exist: the caller decides; not tried again in this scene
            textures[cacheKey] = {nullptr, scene, false, true};
            return nullptr;
        }

        auto image = std::make_unique<HDRImage>(*loadedBitmap, srgbColorConversion);
        image->buildMipLevels();
        auto* ptr = image.get();
        textures[cacheKey] = {std::move(image), scene};
        return ptr;
    }

    HDRImage* Resources::loadLinear(
        const std::string& file, std::unique_ptr<HDRImage> (*const loader)(const std::string&)
    )
    {
        if (const auto found = textures.find(file); found != textures.end())
        {
            found->second.scene = scene;
            return found->second.value.get();
        }
        auto image = loader(file);
        if (!image)
        {
            // a texture named in a scene file that doesn't exist: the caller decides; not tried again in this scene
            textures[file] = {nullptr, scene, false, true};
            return nullptr;
        }
        clampTexels(*image);
        image->buildMipLevels();
        auto* const loaded = image.get();
        textures[file] = {std::move(image), scene};
        return loaded;
    }

    HDRImage* Resources::getTexture(const std::string& identifier)
    {
        if (const auto loader = linearLoaderOf(identifier))
        {
            return loadLinear("textures/" + identifier, loader);
        }
        if (GltfImageName::of(identifier))
        {
            return loadBitmap(identifier, identifier, true, &loadGltfBitmap);
        }
        if (const auto coded = codedImageLoaderOf(identifier))
        {
            return loadBitmap("textures/" + identifier, identifier, true, coded);
        }
        const auto name = ppmNameOf(identifier);
        return loadBitmap("textures/" + name + ".ppm", name, true, &Bitmap::loadPPM);
    }

    HDRImage* Resources::getLinearTexture(const std::string& identifier)
    {
        if (const auto loader = linearLoaderOf(identifier))
        {
            return loadLinear("textures/" + identifier, loader);
        }
        if (GltfImageName::of(identifier))
        {
            return loadBitmap(identifier, "linear:" + identifier, false, &loadGltfBitmap);
        }
        if (const auto coded = codedImageLoaderOf(identifier))
        {
            return loadBitmap("textures/" + identifier, "linear:" + identifier, false, coded);
        }
        const auto name = ppmNameOf(identifier);
        return loadBitmap("textures/" + name + ".ppm", "linear:" + name, false, &Bitmap::loadPPM);
    }

    std::shared_ptr<const SpotGobo> Resources::getGobo(const std::string& identifier)
    {
        if (const auto found = gobos.find(identifier); found != gobos.end())
        {
            found->second.scene = scene;
            return found->second.value;
        }
        const auto bitmap = Bitmap::loadPPM("gobos/" + identifier + ".ppm");
        if (!bitmap)
        {
            // named in a scene file but missing: tried again with the next scene
            gobos[identifier] = {nullptr, scene, false, true};
            return nullptr;
        }
        auto loaded = std::make_shared<const SpotGobo>(std::make_unique<const HDRImage>(*bitmap, true));
        gobos[identifier] = {loaded, scene};
        return loaded;
    }

    std::shared_ptr<const PhotometricProfile> Resources::getProfile(const std::string& identifier)
    {
        if (const auto found = profiles.find(identifier); found != profiles.end())
        {
            found->second.scene = scene;
            return found->second.value;
        }
        const auto read = [](const std::string& name) -> std::optional<std::string>
        {
            std::ifstream file("ies/" + name, std::ios::binary);
            if (!file)
            {
                return std::nullopt;
            }
            return std::string{std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
        };
        std::shared_ptr<const PhotometricProfile> loaded;
        if (const auto text = read(identifier + ".ies"))
        {
            // the tilt file by its name alone: the file may give a path on the computer that wrote it
            const auto tiltFile = [&](const std::string_view path)
            {
                const auto name = std::string{path.substr(path.find_last_of("/\\:") + One<ASizeT>())};
                auto data = read(name);
                if (!data)
                {
                    Log.warn([identifier, name]
                    {
                        return "Profile '" + identifier + "': no tilt file '" + name
                            + "' in data/ies, its light doesn't depend on its tilt";
                    });
                }
                return data;
            };
            if (auto profile = PhotometricProfile::parse(*text, tiltFile))
            {
                loaded = std::make_shared<const PhotometricProfile>(std::move(*profile));
            }
            else
            {
                Log.error([identifier, reason = std::move(profile.error())]
                {
                    return "Profile 'ies/" + identifier + ".ies' doesn't read: " + reason;
                });
            }
        }
        else
        {
            Log.error([identifier] { return "Profile 'ies/" + identifier + ".ies' not found"; });
        }
        profiles[identifier] = {loaded, scene, false, !loaded};
        return loaded;
    }
}
