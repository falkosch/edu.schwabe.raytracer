#include "raytracing/shading/spectral/built_in_sensor.h"
#include "../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/heat/HeatContext.h"

#include <array>
#include <span>
#include <vector>

namespace raytracer::spectral
{
    namespace
    {
        // Every response every 10 nm, per its peak
        constexpr auto Step = static_cast<Float>(10);

        // A silicon sensor without filters, 350 to 1100 nm: the electrons per photon of a photodiode 6 um deep below
        // 10 nm that lose theirs, by silicon's absorption (Green 2008, refractiveindex.info's database, CC0), times the
        // wavelength (per power, not per photon). An approximation: a sensor's microlenses and coatings make its own
        constexpr auto Silicon = floatArray({
            0.2221, 0.233, 0.3226, 0.5064, 0.6157, 0.6642, 0.697, 0.7262, 0.7526, 0.7777, // 350-440
            0.8005, 0.8221, 0.8424, 0.862, 0.8813, 0.9, 0.9178, 0.9346, 0.9497, 0.9629, // 450-540
            0.9743, 0.9829, 0.9907, 0.9954, 0.9979, 1.0, 0.9941, 0.9897, 0.9845, 0.974, // 550-640
            0.9597, 0.9431, 0.9278, 0.9062, 0.8859, 0.8636, 0.8476, 0.8319, 0.8011, 0.7722, // 650-740
            0.7431, 0.7059, 0.6772, 0.6547, 0.6141, 0.582, 0.5485, 0.5162, 0.4863, 0.456, // 750-840
            0.4244, 0.3913, 0.361, 0.3292, 0.3016, 0.2727, 0.2487, 0.2248, 0.1998, 0.1781, // 850-940
            0.1547, 0.1351, 0.1159, 0.1, 0.0836, 0.0686, 0.0556, 0.044, 0.0337, 0.0255, // 950-1040
            0.0187, 0.0128, 0.0093, 0.0073, 0.0057, 0.0041 // 1050-1100
        });

        // That behind an infrared filter, 680 to 1100 nm: Kodak's Wratten 89B, half of its light at 717 nm
        constexpr auto InfraredFilter = floatArray({
            0.0015, 0.0227, 0.1566, 0.4448, 0.776, 0.8965, 0.9705, 1.0, 0.9718, 0.9443, // 680-770
            0.9224, 0.8722, 0.8304, 0.7853, 0.7406, 0.6994, 0.6573, 0.613, 0.5653, 0.5227, // 780-870
            0.4771, 0.4371, 0.3952, 0.3605, 0.3259, 0.2896, 0.2582, 0.2242, 0.1958, 0.1681, // 880-970
            0.1449, 0.1212, 0.0994, 0.0806, 0.0637, 0.0489, 0.037, 0.0271, 0.0185, 0.0135, // 980-1070
            0.0106, 0.0083, 0.0059 // 1080-1100
        });

        // That behind an ultraviolet pass filter, 310 to 400 nm: Kodak's Wratten 18A (its curve in "Kodak Wratten
        // Filters", 1965), whose second window beyond 700 nm an infrared cut closes
        constexpr auto Ultraviolet = floatArray({
            0.0074, 0.1438, 0.4374, 0.6507, 0.7762, 0.8275, 1.0, 0.7136, 0.0694, 0.0 // 310-400
        });

        // The photocathodes of image intensifiers, 380 to 940 nm, from the quantum efficiencies of Hamamatsu's data
        // sheet TII0007E, times the wavelength: multialkali
        constexpr auto Multialkali = floatArray({
            0.8369, 0.8826, 0.9302, 0.9665, 0.9901, 1.0, 0.9958, 0.9777, 0.9594, 0.941, // 380-470
            0.9226, 0.892, 0.8737, 0.844, 0.8261, 0.8082, 0.7799, 0.7626, 0.7353, 0.7184, // 480-570
            0.6924, 0.6669, 0.6424, 0.6184, 0.6034, 0.5807, 0.5586, 0.5373, 0.5166, 0.4967, // 580-670
            0.4709, 0.4526, 0.4348, 0.4176, 0.3957, 0.3799, 0.3598, 0.3407, 0.3224, 0.3052, // 680-770
            0.2888, 0.2733, 0.2586, 0.2412, 0.2221, 0.2016, 0.1781, 0.153, 0.1212, 0.0921, // 780-870
            0.0636, 0.0395, 0.0222, 0.0116, 0.0065, 0.0044, 0.0032 // 880-940
        });

        // gallium arsenide
        constexpr auto GalliumArsenide = floatArray({
            0.1149, 0.1507, 0.187, 0.2226, 0.2649, 0.3065, 0.345, 0.3828, 0.4246, 0.4708, // 380-470
            0.5077, 0.5624, 0.6227, 0.6799, 0.7221, 0.7461, 0.7706, 0.7956, 0.81, 0.8358, // 480-570
            0.8505, 0.8651, 0.8798, 0.8944, 0.9216, 0.9364, 0.9513, 0.9662, 0.981, 0.9824, // 580-670
            0.9836, 0.9981, 0.9989, 0.9994, 0.9998, 1.0, 1.0, 0.9998, 0.9859, 0.9721, // 680-770
            0.9714, 0.9574, 0.9435, 0.9297, 0.9035, 0.8779, 0.83, 0.7636, 0.6652, 0.5267, // 780-870
            0.374, 0.2135, 0.0892, 0.0254, 0.0061, 0.0031, 0.0017 // 880-940
        });

        // Kodak Ektachrome Professional Infrared EIR's layers (data sheet TI2323: their sensitivities per energy)
        // behind the Wratten 12 it is exposed through, 500 to 900 nm: the green sensitive one
        constexpr auto FilmGreen = floatArray({
            0.0094, 0.1323, 0.5004, 0.7922, 0.9533, 1.0, 0.8823, 0.6162, 0.345, 0.0882, // 500-590
            0.0139, 0.0012, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, // 600-690
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, // 700-790
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, // 800-890
            0.0 // 900
        });

        // the red sensitive one
        constexpr auto FilmRed = floatArray({
            0.0006, 0.0053, 0.0146, 0.0201, 0.024, 0.0358, 0.0537, 0.0766, 0.1105, 0.1549, // 500-590
            0.2129, 0.2921, 0.402, 0.5802, 0.8392, 1.0, 0.6567, 0.1184, 0.0201, 0.0051, // 600-690
            0.0008, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, // 700-790
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, // 800-890
            0.0 // 900
        });

        // the infrared sensitive one
        constexpr auto FilmInfrared = floatArray({
            0.007, 0.0552, 0.213, 0.4895, 0.2924, 0.2199, 0.2321, 0.2555, 0.284, 0.318, // 500-590
            0.356, 0.3969, 0.4403, 0.4877, 0.5407, 0.5927, 0.6503, 0.7203, 0.7975, 0.8462, // 600-690
            0.9015, 0.9595, 1.0, 1.0, 0.9797, 0.9035, 0.8164, 0.7712, 0.7239, 0.7084, // 700-790
            0.6941, 0.6687, 0.6273, 0.5781, 0.5217, 0.4474, 0.3603, 0.2582, 0.1629, 0.0795, // 800-890
            0.0318 // 900
        });

        // The bands of Landsat 7's ETM+ for vegetation, green (520 to 600 nm), red (630 to 690) and near infrared (770
        // to 900), with edges 20 nm wide, 500 to 920 nm
        constexpr auto BandsFirst = 500;
        constexpr ASizeT BandsSize = 43;

        [[nodiscard]] std::vector<Float> bandOf(const Float from, const Float to)
        {
            std::vector<Float> values(BandsSize);
            for (auto index = Zero<ASizeT>(); index < values.size(); ++index)
            {
                constexpr auto Edge = static_cast<Float>(20);
                const auto wavelength = static_cast<Float>(BandsFirst) + Step * static_cast<Float>(index);
                values[index] = clamp(
                    min(wavelength - from, to - wavelength) / Edge + Half<Float>(), Zero<Float>(), One<Float>()
                );
            }
            return values;
        }

        [[nodiscard]] std::vector<Float> values(const std::span<const Float> table)
        {
            return {table.begin(), table.end()};
        }

        [[nodiscard]] WavelengthRange rangeFrom(const int first, const int last) noexcept
        {
            return WavelengthRange{static_cast<Float>(first), static_cast<Float>(last - first)};
        }

        [[nodiscard]] SensorResponse single(const int first, const int last, const std::span<const Float> table)
        {
            return SensorResponse(rangeFrom(first, last), static_cast<Float>(first), Step, values(table));
        }

        // Green, red and near infrared as blue, green and red
        [[nodiscard]] MFloat4x4 infraredAsRed() noexcept
        {
            return MFloat4x4(OneZ<Float4>(), OneY<Float4>(), OneX<Float4>(), Zero<Float4>());
        }

        // A microbolometer behind a germanium lens: about even from 8 to 14 micrometres. Radiances are per a
        // blackbody's of HeatContext::ReferenceTemperature there, so its response is that per radiance times that
        // blackbody's (Planck's law, any scale)
        [[nodiscard]] SensorResponse thermal()
        {
            constexpr auto First = 8000;
            constexpr auto Last = 14000;
            constexpr auto ThermalStep = 50;
            std::vector<Float> response;
            for (auto wavelength = First; wavelength <= Last; wavelength += ThermalStep)
            {
                const auto micrometres = static_cast<double>(wavelength) / 1000.0;
                const auto exponent =
                    14387.76877 / (micrometres * static_cast<double>(HeatContext::ReferenceTemperature));
                response.push_back(static_cast<Float>(1e6 / (std::pow(micrometres, 5) * std::expm1(exponent))));
            }
            return SensorResponse(
                rangeFrom(First, Last), static_cast<Float>(First), static_cast<Float>(ThermalStep), std::move(response)
            );
        }

        // In Sensor's order, without the observer
        [[nodiscard]] std::vector<SensorResponse> buildSensors()
        {
            std::vector<SensorResponse> sensors;
            sensors.push_back(single(350, 1100, Silicon));
            sensors.push_back(single(680, 1100, InfraredFilter));
            sensors.emplace_back(
                rangeFrom(510, 910), static_cast<Float>(BandsFirst), Step,
                std::vector{
                    bandOf(static_cast<Float>(520), static_cast<Float>(600)),
                    bandOf(static_cast<Float>(630), static_cast<Float>(690)),
                    bandOf(static_cast<Float>(770), static_cast<Float>(900))
                },
                infraredAsRed()
            );
            sensors.emplace_back(
                rangeFrom(500, 900), static_cast<Float>(500), Step,
                std::vector{values(FilmGreen), values(FilmRed), values(FilmInfrared)}, infraredAsRed()
            );
            sensors.push_back(single(380, 940, Multialkali));
            sensors.push_back(single(380, 940, GalliumArsenide));
            sensors.push_back(single(310, 400, Ultraviolet));
            sensors.push_back(thermal());
            return sensors;
        }
    }

    std::shared_ptr<const SensorResponse> builtInSensor(const Sensor sensor) noexcept
    {
        static const auto Sensors = buildSensors();
        if (sensor == Sensor::Observer)
        {
            return nullptr;
        }
        const auto index = static_cast<ASizeT>(sensor) - One<ASizeT>();
        return {std::shared_ptr<const SensorResponse>(), &Sensors[index]};
    }
}
