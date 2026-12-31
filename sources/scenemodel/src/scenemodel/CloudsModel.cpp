#include "scenemodel/CloudsModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    using raytracer::sky::CloudKind;

    CloudsModel CloudsModel::of(const CloudKind kind)
    {
        CloudsModel clouds;
        clouds.kind = kind;
        const auto set = [&](
            const double cover, const int height, const int thickness, const int size, const int distance,
            const int windSpeed
        )
        {
            clouds.cover = static_cast<Float>(cover);
            clouds.height = static_cast<Float>(height);
            clouds.thickness = static_cast<Float>(thickness);
            clouds.size = static_cast<Float>(size);
            clouds.distance = static_cast<Float>(distance);
            clouds.windSpeed = static_cast<Float>(windSpeed);
        };
        switch (kind)
        {
        case CloudKind::Cirrus:
            set(0.6, 9000, 1000, 9000, 1500, 30);
            break;
        case CloudKind::Altocumulus:
            set(0.5, 4000, 400, 700, 100, 15);
            break;
        case CloudKind::Stratocumulus:
            set(0.7, 1000, 600, 1500, 30, 8);
            break;
        case CloudKind::Cumulonimbus:
            set(0.35, 1000, 10000, 9000, 40, 12);
            clouds.rain = static_cast<Float>(20);
            break;
        case CloudKind::Cumulus:
            break;
        }
        return clouds;
    }
}
