#include "raytracing/shading/shaders/EnvironmentShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/shaders/environment_coordinates.h"

namespace raytracer
{
    EnvironmentShader::EnvironmentShader(
        const HDRImage& imageIn, const EnvironmentProjection projectionIn, const Float horizonRadiusIn
    )
        : environmentImage(&imageIn), projection(projectionIn), horizonRadius(horizonRadiusIn),
          // A latitude-longitude map's rows end at the poles, the other projections fill a disc that ends at the
          // image's border
          wrap(projectionIn == EnvironmentProjection::LatitudeLongitude ? TextureWrap::ClampV : TextureWrap::Clamp),
          // the luminance of the linear sRGB (Rec. 709 weights)
          directions([this](const Float4& direction)
          {
              return dot3(rgb(direction), Float4(0.2126f, 0.7152f, 0.0722f, 0.0f));
          })
    {
    }

    EnvironmentShader::~EnvironmentShader() = default;

    spectral::Spectrum EnvironmentShader::sample(const SceneShader&, const BackgroundQuery& query) const
    {
        return query.spectralContext.fromRGB(rgb(query.direction));
    }

    Float4 EnvironmentShader::rgb(const Float4& direction) const
    {
        return environmentImage->sampleBilinear(environmentCoordinates(projection, direction, horizonRadius), wrap);
    }

    const EnvironmentSampler& EnvironmentShader::sampler() const
    {
        return directions;
    }
}
