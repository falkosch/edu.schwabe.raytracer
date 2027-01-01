#include "render_pass_name.h"
#include "stdafx.h"

namespace raytracerui
{
    const char* renderPassName(const raytracer::RenderProgress::Pass pass) noexcept
    {
        using Pass = raytracer::RenderProgress::Pass;
        switch (pass)
        {
        case Pass::Pending: return "starting";
        case Pass::WaterNets: return "water's nets of light";
        case Pass::CausticPhotons: return "caustics";
        case Pass::IrradianceRecords: return "irradiance records";
        case Pass::FirstRound: return "first round";
        case Pass::FurtherRounds: return "adaptive rounds";
        case Pass::Denoising: return "denoising";
        case Pass::Done: return "done";
        }
        return "";
    }
}
