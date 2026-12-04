#include "raytracing/common/StatisticsCookie.h"
#include "../../stdafx.h"

namespace raytracer
{
    thread_local StatisticsCookie* StatisticsCookie::current = nullptr;

    StatisticsCookie::StatisticsCookie() noexcept
        : primaryRays(), missedPrimaryRays(), secondaryRays(), missedSecondaryRays(), shadowRays(), missedShadowRays(),
          objectShadowRays(), objectMissedShadowRays(), kdTreeNodesVisited(), sceneRootOverlapMisses(),
          intersectionTicks(), shadingTicks()
    {
    }

    void StatisticsCookie::merge(const StatisticsCookie& other) noexcept
    {
        this->primaryRays += other.primaryRays;
        this->missedPrimaryRays += other.missedPrimaryRays;
        this->secondaryRays += other.secondaryRays;
        this->missedSecondaryRays += other.missedSecondaryRays;
        this->shadowRays += other.shadowRays;
        this->missedShadowRays += other.missedShadowRays;
        this->objectShadowRays += other.objectShadowRays;
        this->objectMissedShadowRays += other.objectMissedShadowRays;
        this->kdTreeNodesVisited += other.kdTreeNodesVisited;
        this->sceneRootOverlapMisses += other.sceneRootOverlapMisses;
        this->intersectionTicks += other.intersectionTicks;
        this->shadingTicks += other.shadingTicks;
    }
}
