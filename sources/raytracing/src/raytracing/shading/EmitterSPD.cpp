#include "raytracing/shading/EmitterSPD.h"
#include "../../stdafx.h"

#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/shading/spectral/illuminants.h"

namespace raytracer
{
    spectral::Spectrum sampleEmitter(
        const LightInfo& light, const Float8& wavelengths, const Float bandwidth, const spectral::WavelengthRange& range
    ) noexcept
    {
        switch (light.kind)
        {
        case EmitterKind::Blackbody:
            return spectral::Spectrum{spectral::blackbody(light.temperatureKelvin, wavelengths) * light.intensity};
        case EmitterKind::D65:
            return spectral::Spectrum{spectral::illuminantAt(spectral::Illuminant::D65, wavelengths) * light.intensity};
        case EmitterKind::IlluminantA:
            return spectral::Spectrum{spectral::illuminantAt(spectral::Illuminant::A, wavelengths) * light.intensity};
        case EmitterKind::Tabulated:
            {
                if (!light.spectrum)
                {
                    return spectral::Spectrum::zero();
                }
                const auto& seen =
                    light.spectrum->toSensors && !range.isVisible() ? *light.spectrum->toSensors : *light.spectrum;
                return spectral::Spectrum{seen.at(wavelengths) * light.intensity};
            }
        case EmitterKind::Banded:
            return spectral::Spectrum{
                light.bands ? light.bands->meanAt(wavelengths, bandwidth, range) * light.intensity : Zero<Float8>()
            };
        case EmitterKind::RGB:
        default:
            return spectral::fromRGB(wavelengths, light.emittance.value);
        }
    }
}
