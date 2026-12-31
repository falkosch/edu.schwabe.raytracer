#pragma once

#include "../common/HDRImage.h"
#include "../geometry/forms/landscape/HeightGrid.h"
#include "../geometry/forms/landscape/Landscape.h"
#include "../geometry/forms/landscape/LandscapeParameters.h"
#include "../geometry/forms/tree/Tree.h"
#include "../geometry/forms/tree/TreeParameters.h"
#include "../geometry/forms/meshes/Mesh.h"
#include "../shading/ObjectShader.h"
#include "../shading/PhotometricProfile.h"
#include "../shading/SpotGobo.h"
#include "../shading/shaders/BoxFacesShader.h"
#include "../shading/shaders/ConstShader.h"
#include "../shading/shaders/MultiplyByConstShader.h"
#include "../shading/shaders/TopCapShader.h"

#include <functional>
#include <map>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // The files the scenes name, each loaded once and shared: meshes, textures, gobos and photometric profiles, and
    // their landscapes and trees, each generated once by its parameters. It
    // owns them and hands out plain pointers (the forms and shaders read them per ray). What no scene uses any more
    // goes one scene later: beginScene tells that another scene is opened, and the first build after it
    // (startBuild ... finishBuild, around everything the scene fetches: SceneCompiler's rebuild) releases what
    // neither it nor the scene before fetched. So a reload, edits and switching between two scenes load nothing
    // again, and a session that browses many scenes holds two scenes' files, not all. Without beginScene nothing is
    // released. A file that didn't load is tried again by the build after the next beginScene (retriesLoads tells
    // the compiler to build then, also where the scene's structure stayed: a reload after the file was fixed).
    // Everything on the thread that builds the scene, while nothing renders it
    class Resources
    {
    public:
        using ConstMaterialShader = ConstShader<ObjectShader, FacetIntersection, Float4>;

        using BoxFacesMaterialShader = BoxFacesShader<ObjectShader, FacetIntersection, Float4>;

        using TopCapMaterialShader = TopCapShader<ObjectShader, FacetIntersection, Float4>;

        using MultiplyByConstMaterialShader =
            MultiplyByConstShader<ObjectShader, FacetIntersection, Float4, ObjectShader::MaterialShader>;

        Resources();

        virtual ~Resources();

        // How many files it holds (the three built-in meshes too; a file that didn't load counts until it is tried
        // again), and landscapes and trees
        struct Counts
        {
            ASizeT meshes{};
            ASizeT textures{};
            ASizeT profiles{};
            ASizeT gobos{};
            ASizeT landscapes{};
            ASizeT trees{};

            [[nodiscard]] bool operator==(const Counts&) const = default;
        };

        [[nodiscard]] Counts counts() const noexcept;

        // Another scene is opened or reloaded: its first build releases what the scene before the last one used alone
        void beginScene() noexcept;

        // Whether a build is due though the scene's structure stayed: a scene began and a file didn't load
        [[nodiscard]] bool retriesLoads() const noexcept;

        // Before a build fetches the scene's files, with nothing of the scene before pointing at a mesh any more:
        // after beginScene, the files that didn't load are forgotten (tried again)
        void startBuild();

        // After the build fetched all the scene uses: releases what neither this scene nor the one before fetched
        void finishBuild();

        // The mesh meshes/<identifier>.off, or the OBJ file meshes/<identifier> where the name ends in .obj (any case:
        // with its texture coordinates, normals and materials, Mesh::loadFromObjFile, and its materials' cutouts and
        // normal maps, map_d and map_Bump or norm: PNG or JPEG files of textures/ by their names without folders,
        // kept by the mesh as bytes, Mesh::setCutout and setNormalMap; an image that doesn't load is an error in the
        // log and the mesh without it, an opacity that cuts nothing out no cutout), or the glTF file
        // meshes/<identifier> where it ends in .gltf or .glb (Mesh::loadFromGltfFile, with the same maps from its own
        // images), loaded once with a KD-tree of the mesh balancer; a file that doesn't load gives a mesh without
        // faces. Valid while a scene fetches it: until the second beginScene's build after the last one that did
        // (finishBuild)
        [[nodiscard]] Mesh* getMesh(const std::string& identifier);

        // The landscape of the parameters (generateGround, levelClearings, Mesh::buildLandscapeMesh), with a KD-tree of
        // the mesh balancer: the one held, or generated now, from the ground of one held that differs in its clearings
        // or its depth alone. Held as the files are, but for one that nobody else holds any more, which goes with the
        // next releaseGenerated
        [[nodiscard]] Landscape getLandscape(const LandscapeParameters& parameters);

        // The tree of the parameters (growTree, treeFacets, Mesh::buildTreeMesh), with a KD-tree of the mesh balancer:
        // the one held or grown now, and held as a landscape is
        [[nodiscard]] Tree getTree(const TreeParameters& parameters);

        // Grows the trees that aren't held yet, for getTree to hand out: many at the same time, each on a thread of
        // its own, few one after the other, each on all threads
        void growTrees(const std::vector<TreeParameters>& wanted);

        // Releases the landscapes and trees that this scene fetched and nobody else holds any more: those that an edit
        // replaced (a landscape of 512 x 512 cells takes 93 MB)
        void releaseGenerated();

        // The KD-tree balancer of the meshes (object SAH to start with): the meshes loaded so far rebuild their
        // trees with one of their own, those loaded later get one
        void setMeshTreeBalancer(std::function<std::unique_ptr<const KDTreeBalancer>()> balancerFactory);

        // The image textures/<identifier>, loaded once; nullptr where the file doesn't load (kept as that until the
        // next scene's build, as a gobo's and a profile's). A name with the extension
        // .pfm, .hdr or .exr (any case) is a scene-linear image of that format, taken as it is by both (infinite
        // channels clamped to the image's largest finite value, NaN and negative ones to 0: clampTexels); one with
        // .png, .jpg or .jpeg an image the system decodes (its alpha channel dropped), one like chair.glb#2 the image
        // of that index in the glTF file meshes/chair.glb (GltfImageName; an image file it names that isn't beside it
        // is looked for in textures/), any other a .ppm (the extension
        // added unless the name has it): both decoded from sRGB (getTexture) or as they are (getLinearTexture)
        [[nodiscard]] HDRImage* getTexture(const std::string& identifier);

        [[nodiscard]] HDRImage* getLinearTexture(const std::string& identifier);

        // The gobo of the image gobos/<identifier>.ppm (a spot's transmission texture), loaded once, decoded from sRGB;
        // nullptr where the file doesn't load
        [[nodiscard]] std::shared_ptr<const SpotGobo> getGobo(const std::string& identifier);

        // The photometric profile ies/<identifier>.ies (an IES LM-63 file, the tilt file it may name beside it), read
        // once; nullptr where it doesn't read (kept as that until the next scene's build)
        [[nodiscard]] std::shared_ptr<const PhotometricProfile> getProfile(const std::string& identifier);

    private:
        // A file with the scene that fetched it last (the count of beginScene); a built-in one stays
        template <typename Value>
        struct Kept
        {
            Value value;
            UInt_32 scene{};
            bool builtIn{};
            // the file didn't load: an empty mesh, no texture, profile or gobo
            bool failed{};
        };

        std::map<std::string, Kept<std::unique_ptr<Mesh>>> meshes;

        // A landscape by its parameters, with its ground before the clearings
        struct KeptLandscape
        {
            LandscapeParameters parameters;
            std::shared_ptr<const HeightGrid> ground;
            std::shared_ptr<Mesh> mesh;
            Landscape landscape;
            UInt_32 scene{};
        };

        std::vector<KeptLandscape> landscapes;

        struct KeptTree
        {
            TreeParameters parameters;
            std::shared_ptr<Mesh> mesh;
            Tree tree;
            UInt_32 scene{};
        };

        std::vector<KeptTree> trees;

        // The tree of the parameters, new
        [[nodiscard]] KeptTree grownTree(const TreeParameters& parameters) const;

        std::map<std::string, Kept<std::unique_ptr<HDRImage>>> textures;

        std::map<std::string, Kept<std::shared_ptr<const PhotometricProfile>>> profiles;

        std::map<std::string, Kept<std::shared_ptr<const SpotGobo>>> gobos;

        // The scenes begun, and whether one began since the last build
        UInt_32 scene{};
        bool sceneBegan{};

        std::function<std::unique_ptr<const KDTreeBalancer>()> meshTreeBalancer;

        // The display-encoded image file by its loader (Bitmap::loadPPM, loadPNG, loadJPEG), cached by the key
        [[nodiscard]] HDRImage* loadBitmap(
            const std::string& file, const std::string& cacheKey, bool srgbColorConversion,
            std::unique_ptr<Bitmap> (*loader)(const std::string&)
        );

        // The scene-linear image file by its loader, clamped, cached by the file's name
        [[nodiscard]] HDRImage* loadLinear(
            const std::string& file, std::unique_ptr<HDRImage> (*loader)(const std::string&)
        );

    protected:
        std::vector<std::string, AlignedAllocator<std::string>> revertedNormalsCheckList;

        [[nodiscard]] bool hasRevertedNormals(const std::string& identifier) const noexcept;
    };
}
