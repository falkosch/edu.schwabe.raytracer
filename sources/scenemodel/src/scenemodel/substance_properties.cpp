#include "scenemodel/substance_properties.h"
#include "../stdafx.h"

namespace scenemodel
{
    SubstanceProperties substanceProperties(const Substance substance) noexcept
    {
        // the conductivity (W / (m K)), the density (kg / m^3), the specific heat (J / (kg K)), the emissivity, the
        // thickness (mm)
        const auto of = [](const double conductivity, const double density, const double heat, const double emissivity,
                           const double thickness = 0.0)
        {
            return SubstanceProperties{
                static_cast<Float>(conductivity), static_cast<Float>(density * heat), static_cast<Float>(emissivity),
                static_cast<Float>(thickness)
            };
        };
        switch (substance)
        {
        // (painted)
        case Substance::Plaster: return of(0.4, 1000, 1000, 0.95);
        case Substance::Concrete: return of(1.35, 2000, 1000, 0.94);
        case Substance::Stone: return of(2.8, 2600, 1000, 0.94);
        case Substance::Marble: return of(3.5, 2800, 1000, 0.94);
        case Substance::Brick: return of(0.77, 1700, 1000, 0.93);
        case Substance::Asphalt: return of(0.7, 2100, 1000, 0.95);
        case Substance::Soil: return of(1.5, 1500, 2085, 0.95);
        case Substance::Sand: return of(0.3, 1500, 800, 0.92);
        case Substance::Ceramic: return of(1.3, 2300, 840, 0.92, 5);
        case Substance::Glass: return of(1, 2500, 750, 0.9);
        case Substance::Wood: return of(0.13, 500, 1600, 0.93);
        case Substance::Paper: return of(0.1, 800, 1300, 0.95, 0.3);
        case Substance::Textile: return of(0.06, 200, 1300, 0.95);
        case Substance::Foam: return of(0.035, 20, 1450, 0.9);
        case Substance::Plastic: return of(0.2, 1200, 1200, 0.95, 3);
        case Substance::Rubber: return of(0.17, 1200, 1400, 0.95);
        case Substance::Skin: return of(0.37, 1100, 3400, 0.97);
        case Substance::Leaf: return of(0.4, 800, 3500, 0.97, 0.3);
        case Substance::Water: return of(0.6, 1000, 4190, 0.987);
        case Substance::Ice: return of(2.2, 920, 2000, 0.97);
        case Substance::Snow: return of(0.05, 100, 2000, 0.98);
        case Substance::Steel: return of(50, 7800, 450, 0.05, 2);
        case Substance::StainlessSteel: return of(17, 7900, 500, 0.16, 2);
        case Substance::Aluminium: return of(160, 2800, 880, 0.05, 2);
        case Substance::Copper: return of(380, 8900, 380, 0.03, 2);
        case Substance::Brass: return of(120, 8400, 380, 0.03, 2);
        case Substance::Silver: return of(429, 10500, 235, 0.02, 2);
        case Substance::Gold: return of(317, 19300, 129, 0.02, 2);
        }
        return of(0.4, 1000, 1000, 0.95);
    }
}
