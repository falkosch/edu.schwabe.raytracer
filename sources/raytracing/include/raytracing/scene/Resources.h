#pragma once

#include "../common/HDRImage.h"
#include "../geometry/forms/meshes/Mesh.h"
#include "../shading/ObjectShader.h"
#include "../shading/shaders/BoxFacesShader.h"
#include "../shading/shaders/ConstShader.h"
#include "../shading/shaders/MultiplyByConstShader.h"

#include <map>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    class Resources
    {
    public:
        typedef ConstShader<ObjectShader, FacetIntersection, Float4> ConstMaterialShader;

        typedef BoxFacesShader<ObjectShader, FacetIntersection, Float4> BoxFacesMaterialShader;

        typedef MultiplyByConstShader<ObjectShader, FacetIntersection, Float4, ObjectShader::MaterialShader>
        MultiplyByConstMaterialShader;

        Resources();

        virtual ~Resources();

        std::map<std::string, std::unique_ptr<Mesh>> meshes;

        std::map<std::string, std::unique_ptr<HDRImage>> textures;

        // The mesh meshes/<identifier>.off, loaded once; a file that doesn't load gives a mesh without faces
        Mesh* getMesh(const std::string& identifier);

        // The image textures/<identifier>.ppm, loaded once, decoded from sRGB (getPPM) or as it is (getLinearPPM);
        // nullptr where the file doesn't load
        HDRImage* getPPM(const std::string& identifier);

        HDRImage* getLinearPPM(const std::string& identifier);

    private:
        HDRImage* loadPPM(const std::string& identifier, const std::string& cacheKey, bool srgbColorConversion);

    protected:
        std::vector<std::string, AlignedAllocator<std::string>> revertedNormalsCheckList;

        bool hasRevertedNormals(const std::string& identifier) const;
    };
}
