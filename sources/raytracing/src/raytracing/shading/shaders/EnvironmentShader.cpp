#include "raytracing/shading/shaders/EnvironmentShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/color/rgb_luminance.h"
#include "raytracing/shading/shaders/environment_coordinates.h"

#include <shading/sampling.h>

#include <cmath>

namespace raytracer
{
    namespace
    {
        // How many of the image's texels a full turn takes where the projection shows it finest: a latitude-longitude
        // map along its width (and twice its height), the discs at their centers, by how far their radius goes per
        // radian
        [[nodiscard]] ASizeT texelsPerTurn(
            const HDRImage& image, const EnvironmentProjection projection, const Float horizonRadius
        ) noexcept
        {
            const auto resolution = image.getResolution();
            const auto size = static_cast<Float>(std::max(x(resolution), y(resolution)));
            auto turns = One<Float>();
            switch (projection)
            {
            case EnvironmentProjection::LatitudeLongitude:
                return std::max(x(resolution), Two<ASizeT>() * y(resolution));
            case EnvironmentProjection::MirrorBall: turns = Half<Float>() * Pi<Float>();
                break;
            case EnvironmentProjection::AngularMap: break;
            case EnvironmentProjection::AllSkyFisheye: turns = static_cast<Float>(4) * horizonRadius;
                break;
            case EnvironmentProjection::FisheyeDome:
            default: turns = Pi<Float>();
                break;
            }
            return static_cast<ASizeT>(std::ceil(size * max(turns, Zero<Float>())));
        }
    }

    EnvironmentShader::EnvironmentShader(
        const HDRImage& imageIn, const EnvironmentProjection projectionIn, const Float horizonRadiusIn,
        const MFloat4x4& orientationIn, const Float brightnessIn
    )
        : EnvironmentLight(orientationIn, brightnessIn), environmentImage(&imageIn), projection(projectionIn),
          horizonRadius(horizonRadiusIn),
          // A latitude-longitude map's rows end at the poles, the other projections fill a disc that ends at the
          // image's border
          wrap(projectionIn == EnvironmentProjection::LatitudeLongitude ? TextureWrap::ClampV : TextureWrap::Clamp)
    {
        // the luminance of the image's linear sRGB (Rec. 709 weights), in its own frame and unbrightened
        setDirections(std::make_shared<const EnvironmentSampler>(
            [this](const Float4& direction)
            {
                return color::rgbLuminance(imageRGB(direction));
            },
            texelsPerTurn(imageIn, projectionIn, horizonRadiusIn)
        ));
    }

    EnvironmentShader::EnvironmentShader(
        const EnvironmentShader& shader, const MFloat4x4& orientationIn, const Float brightnessIn
    )
        : EnvironmentLight(orientationIn, brightnessIn), environmentImage(shader.environmentImage),
          projection(shader.projection), horizonRadius(shader.horizonRadius), wrap(shader.wrap)
    {
        setDirections(shader.getDirections());
    }

    EnvironmentShader::~EnvironmentShader() = default;

    spectral::Spectrum EnvironmentShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        // The image keeps RGB only: its radiance is upsampled here as the lights' is (fromRGB, a sigmoid spectrum
        // under D65), a plausible spectrum of the image's colour, not the spectrum of the light it captured. Spectral
        // effects under it (metamerism, dispersion) are the upsampling's, not the scene's
        return query.spectralContext.fromRGB(rgb(query.direction, query.spread));
    }

    Float4 EnvironmentShader::meanRGB() const noexcept
    {
        if (black())
        {
            return Zero<Float4>();
        }
        // the mean's colour from directions picked by the brightness (a small sun counts as much as it lights), its
        // luminance the sampler's, which has seen all of the image
        constexpr ASizeT Samples = 4096;
        const auto offset = shading::sequenceOffset2D(Zero<UInt_32>());
        auto sum = Zero<Float4>();
        for (auto first = Zero<ASizeT>(); first < Samples; first += Float8::SIZE)
        {
            Float8 xiX, xiY, densities;
            shading::sequencePoints2D(offset, first, xiX, xiY);
            const auto sampled = sampleDirections(xiX, xiY, densities);
            const auto weights = select(densities > Zero<Float8>(), One<Float8>() / densities, Zero<Float8>());
            // the image's lookups one by one
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                sum += rgb(convert<Float4>(aos(sampled, lane))) * Float4(weights[lane]);
            }
        }
        const auto luminance = color::rgbLuminance(sum);
        return luminance > Zero<Float>()
                   ? zeroW(sum) * Float4(getBrightness() * getDirections()->meanLuminance() / luminance)
                   : Zero<Float4>();
    }

    bool EnvironmentShader::samplesImage() const noexcept
    {
        return true;
    }

    Float4 EnvironmentShader::imageRGB(const Float4& imageDirection, const Float spread) const noexcept
    {
        const auto coordinates = environmentCoordinates(projection, imageDirection, horizonRadius);
        // a branch: the light sampling and the rays that share the background with it take the image at its point
        if (!(spread > Zero<Float>()))
        {
            return environmentImage->sampleBilinear(coordinates, wrap);
        }
        return environmentImage->sampleFiltered(
            coordinates, environmentFootprint(projection, imageDirection, spread, horizonRadius), wrap
        );
    }

    Float4 EnvironmentShader::rgb(const Float4& direction, const Float spread) const noexcept
    {
        return imageRGB(toFrame(direction), spread) * Float4(getBrightness());
    }

    bool EnvironmentShader::shows(
        const HDRImage& image, const EnvironmentProjection imageProjection, const Float imageHorizonRadius
    ) const noexcept
    {
        return environmentImage == &image && projection == imageProjection && horizonRadius == imageHorizonRadius;
    }
}
