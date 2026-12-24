#include "raytracing_tests.h"

#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/PointLightTree.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <cmath>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(PointLightTreeTest) {
    // So many point lights in a slab around the origin, some below the floor (y = 0), in clusters of different
    // brightness; every 50th a sphere light, which the tree doesn't hold
    static void addLights(Scene &scene, const int count) {
      for (auto i = 0; i < count; ++i) {
        auto light = std::make_unique<LightInfo>();
        const auto angle = static_cast<Float>(2.4) * static_cast<Float>(i);
        const auto radius = static_cast<Float>(0.3) * std::sqrt(static_cast<Float>(i));
        light->position = Float4(
            radius * std::cos(angle), static_cast<Float>(-0.5) + static_cast<Float>(0.37) * static_cast<Float>(i % 11),
            radius * std::sin(angle), One<Float>()
        );
        const auto bright = i % 7 == 0 ? static_cast<Float>(20) : One<Float>();
        light->emittance = RGBS(bright, bright * Half<Float>(), static_cast<Float>(0.2));
        if (i % 50 == 49) {
          light->radius = static_cast<Float>(0.1);
        }
        scene.getLights().push_back(std::move(light));
      }
    }

    static Float4 point() { return Float4(static_cast<Float>(0.4), Zero<Float>(), static_cast<Float>(-0.7), One<Float>()); }

    static Float4 normal() {
      return normalize3(Float4(static_cast<Float>(0.1), One<Float>(), static_cast<Float>(0.05), Zero<Float>()));
    }

  public:
    TEST_METHOD(fewLightsHaveNoTree) {
      Scene scene{};
      addLights(scene, 40);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      Assert::IsTrue(context.pointLightTree.empty(), L"no tree", LINE_INFO());
      Assert::AreEqual(ASizeT{0}, context.pointLightTree.size(), L"no lights", LINE_INFO());
      Assert::AreEqual(scene.getLights().size(), context.pointLightTree.pick(point(), normal(), Half<Float>()).light,
                       L"no pick", LINE_INFO());
    }

    TEST_METHOD(itHoldsThePlainPointLights) {
      Scene scene{};
      addLights(scene, 500);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const auto &tree = context.pointLightTree;
      Assert::IsFalse(tree.empty(), L"a tree", LINE_INFO());
      Assert::AreEqual(ASizeT{490}, tree.size(), L"its lights", LINE_INFO());
      Assert::AreEqual(ASizeT{10}, tree.others().size(), L"the sphere lights", LINE_INFO());
      for (ASizeT i = 0; i < tree.others().size(); ++i) {
        Assert::AreEqual(static_cast<UInt_32>(50 * i + 49), tree.others()[i], L"in their order", LINE_INFO());
      }
    }

    // Variables all along [0, 1) pick every light that lights the point, as often as the share they tell, in the
    // tree's order (one light's picks in a row), and no other; each pick weighed by its share, they sum to the
    // lights' unshadowed diffuse light (the picks that find no light count as none)
    TEST_METHOD(itsPicksTellTheirShares) {
      Scene scene{};
      addLights(scene, 500);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const auto &tree = context.pointLightTree;
      const auto &lights = scene.getLights();
      std::vector<double> lightOf(lights.size(), 0.0);
      auto whole = 0.0;
      for (ASizeT i = 0; i < lights.size(); ++i) {
        const auto toLight = lights[i]->position - point();
        const auto cosine = static_cast<double>(dot3(toLight, normal()) / length3(toLight));
        if (lights[i]->radius > Zero<Float>() || cosine <= 0.0) {
          continue;
        }
        lightOf[i] = cosine / static_cast<double>(dot3(toLight, toLight))
                     * static_cast<double>(horizontalSum(context.lightEmittance[i].data));
        whole += lightOf[i];
      }
      constexpr int Picks = 200000;
      std::vector<int> picks(lights.size(), 0);
      std::vector<double> shares(lights.size(), 0.0);
      auto estimate = 0.0;
      auto runs = 0;
      auto last = lights.size();
      auto lost = 0;
      for (auto i = 0; i < Picks; ++i) {
        const auto picked =
            tree.pick(point(), normal(), static_cast<Float>((static_cast<double>(i) + 0.5) / Picks));
        // (a pick into a group of lights that its box lets light the point, but none of which does, finds none)
        if (picked.light == lights.size()) {
          ++lost;
          last = picked.light;
          continue;
        }
        Assert::IsTrue(lightOf[picked.light] > 0.0, L"one that lights the point", LINE_INFO());
        Assert::IsTrue(picked.share > Zero<Float>(), L"a share", LINE_INFO());
        ++picks[picked.light];
        shares[picked.light] = static_cast<double>(picked.share);
        estimate += lightOf[picked.light] / static_cast<double>(picked.share) / Picks;
        if (picked.light != last) {
          ++runs;
          last = picked.light;
        }
      }
      Assert::AreEqual(whole, estimate, 1e-3 * whole, L"the lights' light", LINE_INFO());
      Assert::IsTrue(lost < Picks / 20, L"few picks find no light", LINE_INFO());
      auto lit = 0;
      for (ASizeT i = 0; i < lights.size(); ++i) {
        if (lightOf[i] > 0.0) {
          ++lit;
          Assert::AreEqual(shares[i], static_cast<double>(picks[i]) / Picks, 2.0 / Picks + 1e-3 * shares[i],
                           L"as often as its share", LINE_INFO());
        }
      }
      Assert::IsTrue(lit > 300, L"most light the point", LINE_INFO());
      Assert::AreEqual(lit, runs, L"each light's picks in a row", LINE_INFO());
    }
  };
}
