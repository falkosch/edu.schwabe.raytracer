#pragma once

#include "../common/HDRImage.h"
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

        std::map<std::string, std::unique_ptr<Mesh>> meshes;

        std::map<std::string, std::unique_ptr<HDRImage>> textures;

        std::map<std::string, std::shared_ptr<const PhotometricProfile>> profiles;

        std::map<std::string, std::shared_ptr<const SpotGobo>> gobos;

        // The mesh meshes/<identifier>.off, or the OBJ file meshes/<identifier> where the name ends in .obj (any case:
        // with its texture coordinates, normals and materials, Mesh::loadFromObjFile), loaded once with a KD-tree of
        // the mesh balancer; a file that doesn't load gives a mesh without faces
        [[nodiscard]] Mesh* getMesh(const std::string& identifier);

        // The KD-tree balancer of the meshes (object SAH to start with): the meshes loaded so far rebuild their
        // trees with one of their own, those loaded later get one
        void setMeshTreeBalancer(std::function<std::unique_ptr<const KDTreeBalancer>()> balancerFactory);

        // The image textures/<identifier>, loaded once; nullptr where the file doesn't load. A name with the extension
        // .pfm, .hdr or .exr (any case) is a scene-linear image of that format, taken as it is by both (infinite
        // channels clamped to the image's largest finite value, NaN and negative ones to 0: clampTexels); one with
        // .png, .jpg or .jpeg an image the system decodes (its alpha channel dropped), any other a .ppm (the extension
        // added unless the name has it): both decoded from sRGB (getTexture) or as they are (getLinearTexture)
        [[nodiscard]] HDRImage* getTexture(const std::string& identifier);

        [[nodiscard]] HDRImage* getLinearTexture(const std::string& identifier);

        // The gobo of the image gobos/<identifier>.ppm (a spot's transmission texture), loaded once, decoded from sRGB;
        // nullptr where the file doesn't load
        [[nodiscard]] std::shared_ptr<const SpotGobo> getGobo(const std::string& identifier);

        // The photometric profile ies/<identifier>.ies (an IES LM-63 file, the tilt file it may name beside it), read
        // once; nullptr where it doesn't read
        [[nodiscard]] std::shared_ptr<const PhotometricProfile> getProfile(const std::string& identifier);

    private:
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
