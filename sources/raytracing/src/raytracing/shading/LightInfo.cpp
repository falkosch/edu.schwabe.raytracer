#include "raytracing/shading/LightInfo.h"
#include "../../stdafx.h"

#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <cassert>

namespace raytracer
{
    // Photopic Y value matching spectrumToXYZ's convention (Σ(SPD·ȳ)/Σ(ȳ)). Used to
    // normalize SPDs so `brightness=X` lands the spectrum's Y at X — equivalent in
    // perceived luminance to RGB(X, X, X), whose spectrum is D65 of luminance X (spectral::rgbToIlluminant).
    [[nodiscard]] static Float photopicLuminance(const Float8& spd) noexcept
    {
        const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
        const auto cmf = spectral::cmfAt(wavelengths);
        return horizontalSum(spd * cmf.yBar) / horizontalSum(cmf.yBar);
    }

    LightInfo::LightInfo() noexcept
        : position(OneW<Float4>()), halfExtents(Zero<Float4>()), orientation(Identity<MFloat4x4>()),
          direction(Zero<Float4>()), showsDisc(false), radius(Zero<Float>()), emittingFaces(AllFaces),
          kind(EmitterKind::RGB), temperatureKelvin(Zero<Float>()), intensity(One<Float>()), gel(zeroW(One<Float4>())),
          angularRadiusRadians(Zero<Float>()), angularSine(Zero<Float>()), angularCosine(One<Float>()),
          coneSolidAngle(Zero<Float>())
    {
    }

    bool LightInfo::isBox() const noexcept
    {
        return anyTrue3(halfExtents > Zero<Float4>());
    }

    bool LightInfo::isDirectional() const noexcept
    {
        return anyTrue3(direction != Zero<Float4>());
    }

    void LightInfo::setAngularRadius(const Float radians) noexcept
    {
        angularRadiusRadians = radians;
        angularSine = std::sin(radians);
        angularCosine = std::cos(radians);
        const auto halfSine = std::sin(Half<Float>() * radians);
        coneSolidAngle = static_cast<Float>(4) * Pi<Float>() * halfSine * halfSine;
    }

    Float LightInfo::angularRadius() const noexcept
    {
        return angularRadiusRadians;
    }

    Float LightInfo::angularRadiusSine() const noexcept
    {
        return angularSine;
    }

    Float LightInfo::angularRadiusCosine() const noexcept
    {
        return angularCosine;
    }

    Float LightInfo::angularSolidAngle() const noexcept
    {
        return coneSolidAngle;
    }

    bool LightInfo::isSpot() const noexcept
    {
        return spot.has_value();
    }

    bool LightInfo::isShape() const noexcept
    {
        return shape.has_value();
    }

    bool LightInfo::isForm() const noexcept
    {
        return form.has_value();
    }

    bool LightInfo::isPhotometric() const noexcept
    {
        return photometric.has_value();
    }

    bool LightInfo::hasGel() const noexcept
    {
        return anyTrue3(gel != One<Float4>());
    }

    LightInfo LightInfo::blackbody(const Float temperatureKelvin, const Float brightness) noexcept
    {
        // T <= 0 is unphysical: Planck returns Zero<Float8>(), photopic luminance is 0,
        // and brightness/0 would taint the spectrum with infinities. Caller must pass T > 0.
        assert(temperatureKelvin > Zero<Float>());
        const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
        const auto luminance = photopicLuminance(spectral::blackbody(temperatureKelvin, wavelengths));
        LightInfo l;
        l.kind = EmitterKind::Blackbody;
        l.temperatureKelvin = temperatureKelvin;
        l.intensity = brightness / luminance;
        return l;
    }

    LightInfo LightInfo::d65(const Float brightness) noexcept
    {
        const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
        const auto luminance = photopicLuminance(spectral::illuminantAt(spectral::Illuminant::D65, wavelengths));
        LightInfo l;
        l.kind = EmitterKind::D65;
        l.intensity = brightness / luminance;
        return l;
    }

    LightInfo LightInfo::illuminantA(const Float brightness) noexcept
    {
        const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
        const auto luminance = photopicLuminance(spectral::illuminantAt(spectral::Illuminant::A, wavelengths));
        LightInfo l;
        l.kind = EmitterKind::IlluminantA;
        l.intensity = brightness / luminance;
        return l;
    }

    LightInfo
    LightInfo::banded(std::shared_ptr<const spectral::CumulativeSpectrum> bands, const Float brightness) noexcept
    {
        LightInfo l;
        l.kind = EmitterKind::Banded;
        l.bands = std::move(bands);
        l.intensity = brightness;
        return l;
    }
}
