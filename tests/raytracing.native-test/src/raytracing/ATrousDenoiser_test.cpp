#include "raytracing_tests.h"

#include <raytracing/ATrousDenoiser.h>
#include <raytracing/common/float_array.h>
#include <raytracing/pixel_context.h>

#include <cmath>
#include <limits>

namespace raytracer::test {
  TEST_CLASS(ATrousDenoiserTest) {
    static constexpr int Size = 64;

    // A surface for each half of the image (left, right): its normal, depth, albedo and brightness
    struct Half {
      Float4 normal;
      Float depth;
      Float albedo;
      Float brightness;
    };

    // An image of the two halves, each grey of its brightness with noise of +-amplitude (a hash per pixel), and the
    // guides of their surfaces
    struct TwoSurfaces {
      HDRImage image{Size2(Size, Size)};
      HDRImage guides{Size2(Size, Size)};
      HDRImage albedos{Size2(Size, Size)};

      TwoSurfaces(const Half &left, const Half &right, const Float amplitude) {
        for (auto py = 0; py < Size; ++py) {
          for (auto px = 0; px < Size; ++px) {
            const auto index = static_cast<ASizeT>(py * Size + px);
            const auto &half = px < Size / 2 ? left : right;
            const auto noise =
                x(sequencePoint2D(deriveSeed(17u, static_cast<UInt_32>(index)), 0)) * Two<Float>() - One<Float>();
            image[index] = zeroW(Float4(half.brightness + amplitude * noise));
            guides[index] = Float4(x(half.normal), y(half.normal), z(half.normal), half.depth);
            albedos[index] = zeroW(Float4(half.albedo));
          }
        }
      }
    };

    static Half plane(const Float brightness, const Float albedo = vectorization::Half<Float>()) {
      return Half{
          Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()), Two<Float>(), albedo, brightness
      };
    }

    // The mean and the standard deviation of the red channel of the columns from x0 to x1 (excluded)
    static std::pair<Float, Float> columns(const HDRImage &image, const int x0, const int x1) {
      auto sum = 0.0;
      auto squares = 0.0;
      for (auto py = 0; py < Size; ++py) {
        for (auto px = x0; px < x1; ++px) {
          const auto value = static_cast<double>(x(image[static_cast<ASizeT>(py * Size + px)]));
          sum += value;
          squares += value * value;
        }
      }
      const auto count = static_cast<double>(Size * (x1 - x0));
      const auto mean = sum / count;
      return {static_cast<Float>(mean), static_cast<Float>(std::sqrt(squares / count - mean * mean))};
    }

    static void denoise(TwoSurfaces &scene, const ASizeT contexts = One<ASizeT>()) {
      ATrousDenoiser(scene.guides, scene.albedos).denoise(scene.image, nullptr, contexts);
    }

    // The pixel contexts of a preview (pixelContext)
    static constexpr auto PreviewContexts = static_cast<ASizeT>(8);

    // Two halves of one plane whose pixels see a lamp's line as the tents of a preview's pixel contexts hold it (3 of
    // the 8: 1/2, 1 and 1/2), besides light that all of them see, each with noise of +-20 % (a hash per pixel)
    struct DitheredLine : TwoSurfaces {
      DitheredLine() : TwoSurfaces(plane(Zero<Float>()), plane(Zero<Float>()), Zero<Float>()) {
        constexpr auto shares = floatArray({0.0, 0.0, 0.5, 1.0, 0.5, 0.0, 0.0, 0.0});
        for (auto py = 0; py < Size; ++py) {
          for (auto px = 0; px < Size; ++px) {
            const auto index = static_cast<ASizeT>(py * Size + px);
            const auto context = pixelContext(Size2(px, py), PreviewContexts);
            const auto noise = x(sequencePoint2D(deriveSeed(29u, static_cast<UInt_32>(index)), 0));
            const auto light = static_cast<Float>(0.1) + static_cast<Float>(0.8) * shares[context];
            image[index] = zeroW(Float4(light * (static_cast<Float>(0.8) + static_cast<Float>(0.4) * noise)));
          }
        }
      }
    };

  public:
    TEST_METHOD(noiseOfASurfaceFadesAndItsMeanStays) {
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.2)
      );
      const auto [mean, spread] = columns(scene.image, 0, Size);
      denoise(scene);
      const auto [denoisedMean, denoisedSpread] = columns(scene.image, 0, Size);
      Assert::IsTrue(denoisedSpread < static_cast<Float>(0.2) * spread, L"less noise", LINE_INFO());
      Assert::AreEqual(mean, denoisedMean, static_cast<Float>(0.01) * mean, L"mean", LINE_INFO());
    }

    TEST_METHOD(aSinglePixelFarBrighterThanItsSurfaceIsLimited) {
      // one sample's rare bright path: the luminance weights would keep it as a speck. Its light above its
      // neighbours' mean spreads over the surface and stays in the image (19.5 of its 20: 0.0048 of the mean;
      // dropped, the mean was 0.5000)
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.05)
      );
      const auto speck = static_cast<ASizeT>(20 * Size + 20);
      scene.image[speck] = zeroW(Float4(static_cast<Float>(20)));
      const auto [mean, spread] = columns(scene.image, 0, Size);
      denoise(scene);
      Assert::IsTrue(x(scene.image[speck]) < static_cast<Float>(0.6), L"no speck", LINE_INFO());
      const auto [denoisedMean, denoisedSpread] = columns(scene.image, 0, Size);
      Assert::AreEqual(mean, denoisedMean, static_cast<Float>(0.001), L"its light stays", LINE_INFO());
      Assert::IsTrue(denoisedSpread < static_cast<Float>(0.02), L"spread wide", LINE_INFO());
    }

    // The sums of the image's channels
    static Float4 channelSums(const HDRImage &image) {
      auto sums = Zero<Float4>();
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        sums += zeroW(image[i]);
      }
      return sums;
    }

    TEST_METHOD(sparseBrightPixelsKeepTheirLightAndColour) {
      // a small source seen through rough glass in a preview: a dark surface on which one pixel in 30 found the
      // light, the brighter ones green, the others purple. The limit took 85 % of the light of a slit behind a rough
      // prism and turned the band behind a dispersing one purple (the green pixels, the brightest, lost the most);
      // their light above their neighbours' mean now spreads over the surface: 89 % of the red and blue and 93 % of
      // the green stay, the brightest pixel at 0.10
      auto scene = TwoSurfaces(
          plane(static_cast<Float>(0.01)), plane(static_cast<Float>(0.01)), static_cast<Float>(0.002)
      );
      auto brightest = Zero<Float>();
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        const auto chance = sequencePoint2D(deriveSeed(41u, static_cast<UInt_32>(i)), 0);
        if (x(chance) < static_cast<Float>(1.0 / 30.0)) {
          const auto green = y(chance) > vectorization::Half<Float>();
          scene.image[i] = green ? Float4(One<Float>(), static_cast<Float>(4), One<Float>(), Zero<Float>())
                                 : Float4(One<Float>(), static_cast<Float>(0.25), One<Float>(), Zero<Float>());
        }
      }
      const auto before = channelSums(scene.image);
      denoise(scene);
      const auto after = channelSums(scene.image);
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        brightest = std::max(brightest, y(scene.image[i]));
      }
      Assert::IsTrue(x(after) > static_cast<Float>(0.85) * x(before), L"red and blue stay", LINE_INFO());
      Assert::IsTrue(y(after) > static_cast<Float>(0.9) * y(before), L"green stays", LINE_INFO());
      Assert::IsTrue(x(after) < static_cast<Float>(1.02) * x(before), L"no more red and blue", LINE_INFO());
      Assert::IsTrue(y(after) < static_cast<Float>(1.02) * y(before), L"no more green", LINE_INFO());
      Assert::IsTrue(brightest < static_cast<Float>(0.5), L"no specks", LINE_INFO());
    }

    TEST_METHOD(aBrightLineStays) {
      // a feature of the image, not a speck: its pixels have neighbours like them, and the limit takes next to nothing
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.02)
      );
      for (auto py = 0; py < Size; ++py) {
        scene.image[static_cast<ASizeT>(py * Size + 20)] = zeroW(Float4(static_cast<Float>(4)));
      }
      denoise(scene);
      const auto [line, lineSpread] = columns(scene.image, 20, 21);
      const auto [beside, besideSpread] = columns(scene.image, 10, 15);
      // (the filter alone leaves 1.97 of it: it spreads into the pixels beside it)
      Assert::IsTrue(line > static_cast<Float>(1.85), L"the line", LINE_INFO());
      Assert::AreEqual(vectorization::Half<Float>(), beside, static_cast<Float>(0.02), L"beside it", LINE_INFO());
    }

    TEST_METHOD(aDitherOfThePixelContextsKeepsItsLight) {
      // a lamp's line in 3 of a preview's 8 pixel contexts: their pixels are the brighter and the fewer. Compared by
      // their luminance as it is (contexts 1), each of them took more of the others' light than they took of its own,
      // and the surface lost 7.4 % of its light
      auto scene = DitheredLine();
      const auto [mean, spread] = columns(scene.image, 0, Size);
      denoise(scene, PreviewContexts);
      const auto [denoisedMean, denoisedSpread] = columns(scene.image, 0, Size);
      Assert::AreEqual(mean, denoisedMean, static_cast<Float>(0.01) * mean, L"mean", LINE_INFO());
      Assert::IsTrue(denoisedSpread < static_cast<Float>(0.01) * spread, L"evened out", LINE_INFO());
    }

    TEST_METHOD(aBrightLineStaysWhereThePixelContextsDither) {
      // the first pass compares each pixel less its context's excess over all pixels around it, which a line one
      // pixel wide hardly changes: it keeps its light (the mean of the 3 x 3 pixels as the first pass's luminance
      // left 1.50 of aBrightLineStays's line, and spread it to 1.37 beside it)
      auto plain = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.02)
      );
      auto dithered = DitheredLine();
      const auto ditheredBeside = columns(dithered.image, 10, 15).first;
      for (auto py = 0; py < Size; ++py) {
        plain.image[static_cast<ASizeT>(py * Size + 20)] = zeroW(Float4(static_cast<Float>(4)));
        dithered.image[static_cast<ASizeT>(py * Size + 20)] = zeroW(Float4(static_cast<Float>(4)));
      }
      denoise(plain, PreviewContexts);
      denoise(dithered, PreviewContexts);
      Assert::IsTrue(columns(plain.image, 20, 21).first > static_cast<Float>(1.85), L"the line", LINE_INFO());
      Assert::AreEqual(
          vectorization::Half<Float>(), columns(plain.image, 10, 15).first, static_cast<Float>(0.02), L"beside it",
          LINE_INFO()
      );
      // (as without the dither's guide: 1.63 of it)
      Assert::IsTrue(
          columns(dithered.image, 20, 21).first > static_cast<Float>(1.5), L"the line on the dither", LINE_INFO()
      );
      Assert::AreEqual(
          ditheredBeside, columns(dithered.image, 10, 15).first, static_cast<Float>(0.03) * ditheredBeside,
          L"beside it on the dither", LINE_INFO()
      );
    }

    TEST_METHOD(spectraAreFilteredWithTheColoursWeights) {
      // a render's spectral bins, here the colour in the lower and twice it in the upper half of the lanes: filtered
      // with the colours' weights, and a limited speck scaled as its colour, they stay what they were of the colour
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(static_cast<Float>(0.8), static_cast<Float>(0.2)),
          static_cast<Float>(0.2)
      );
      const auto speck = static_cast<ASizeT>(20 * Size + 20);
      scene.image[speck] = zeroW(Float4(static_cast<Float>(20)));
      SpectralImage spectra{Size2(Size, Size)};
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        spectra[i] = Float8(scene.image[i], scene.image[i] * Two<Float4>());
      }
      ATrousDenoiser(scene.guides, scene.albedos).denoise(scene.image, nullptr, One<ASizeT>(), &spectra);
      Assert::IsTrue(x(scene.image[speck]) < static_cast<Float>(0.6), L"the speck limited", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        const auto colour = zeroW(scene.image[i]);
        const auto tolerance = static_cast<Float>(1e-6) * x(colour);
        Assert::AreEqual(x(colour), x(lowerHalf(spectra[i])), tolerance, L"lower half: the colour", LINE_INFO());
        Assert::AreEqual(z(colour), z(lowerHalf(spectra[i])), tolerance, L"lower half: the colour", LINE_INFO());
        Assert::AreEqual(
            Two<Float>() * y(colour), y(upperHalf(spectra[i])), Two<Float>() * tolerance, L"upper half: twice it",
            LINE_INFO()
        );
      }
    }

    // Whether every pixel's colour and spectrum is a number
    static bool allNumbers(const HDRImage &image, const SpectralImage *const spectra) {
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        const auto &colour = image[i];
        auto numbers = std::isfinite(x(colour)) && std::isfinite(y(colour)) && std::isfinite(z(colour));
        for (auto lane = Zero<ASizeT>(); spectra && lane < Float8::SIZE; ++lane) {
          numbers = numbers && std::isfinite((*spectra)[i][lane]);
        }
        if (!numbers) {
          return false;
        }
      }
      return true;
    }

    TEST_METHOD(aPixelThatIsNoNumberDoesntSpread) {
      // one sample's NaN or infinity made every weight that compared a pixel with it no number either: each pass
      // spread it to the pixels whose taps reach it, in the end a block of 125 x 125 of the image and the spectra
      for (const auto bad : {std::numeric_limits<Float>::quiet_NaN(), std::numeric_limits<Float>::infinity(),
                             -std::numeric_limits<Float>::infinity()}) {
        auto scene = TwoSurfaces(
            plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.2)
        );
        const auto [mean, spread] = columns(scene.image, 0, Size);
        SpectralImage spectra{Size2(Size, Size)};
        for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
          spectra[i] = Float8(scene.image[i], scene.image[i]);
        }
        const auto pixel = static_cast<ASizeT>(30 * Size + 30);
        scene.image[pixel] = zeroW(Float4(bad));
        spectra[pixel] = Float8(bad);
        ATrousDenoiser(scene.guides, scene.albedos).denoise(scene.image, nullptr, One<ASizeT>(), &spectra);
        Assert::IsTrue(allNumbers(scene.image, &spectra), L"every pixel a number", LINE_INFO());
        const auto [denoisedMean, denoisedSpread] = columns(scene.image, 0, Size);
        Assert::AreEqual(mean, denoisedMean, static_cast<Float>(0.01) * mean, L"the surface's light", LINE_INFO());
        Assert::IsTrue(denoisedSpread < static_cast<Float>(0.2) * spread, L"less noise", LINE_INFO());
      }
    }

    TEST_METHOD(aSpectrumThatIsNoNumberDoesntSpread) {
      // the colour a number, a bin of the spectrum not: the pixel counts as black in both
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.2)
      );
      SpectralImage spectra{Size2(Size, Size)};
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        spectra[i] = Float8(scene.image[i], scene.image[i]);
      }
      spectra[static_cast<ASizeT>(30 * Size + 30)][5] = std::numeric_limits<Float>::quiet_NaN();
      ATrousDenoiser(scene.guides, scene.albedos).denoise(scene.image, nullptr, One<ASizeT>(), &spectra);
      Assert::IsTrue(allNumbers(scene.image, &spectra), L"every pixel a number", LINE_INFO());
    }

    TEST_METHOD(aPixelThatIsNoNumberDoesntSpreadWithSubSampleMoments) {
      // a full render's pixels come with the moments of their sub-samples, which are no numbers there either
      auto scene = TwoSurfaces(
          plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.2)
      );
      const auto [mean, spread] = columns(scene.image, 0, Size);
      HDRImage moments{Size2(Size, Size)};
      constexpr auto SubSamples = static_cast<Float>(4);
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
        // four sub-samples around the pixel's luminance
        const auto l = ATrousDenoiser::compressedLuminance(scene.image[i]);
        moments[i] = Float4(SubSamples, SubSamples * l, SubSamples * l * l + static_cast<Float>(0.01), Zero<Float>());
      }
      const auto pixel = static_cast<ASizeT>(30 * Size + 30);
      const auto bad = std::numeric_limits<Float>::quiet_NaN();
      scene.image[pixel] = zeroW(Float4(bad));
      moments[pixel] = Float4(SubSamples, bad, bad, Zero<Float>());
      ATrousDenoiser(scene.guides, scene.albedos).denoise(scene.image, &moments);
      Assert::IsTrue(allNumbers(scene.image, nullptr), L"every pixel a number", LINE_INFO());
      const auto [denoisedMean, denoisedSpread] = columns(scene.image, 0, Size);
      Assert::AreEqual(mean, denoisedMean, static_cast<Float>(0.01) * mean, L"the surface's light", LINE_INFO());
    }

    TEST_METHOD(aBrightPixelOfANarrowImageIsLimitedWhateverLiesAtTheOtherEndOfTheRowBefore) {
      // 4 pixels wide: the pixel before a row's first one in the pixel array is the last of the row before, three
      // columns away. It counted as next to it, so that with one real bright neighbour the pixel had two and stayed
      constexpr auto Width = 4;
      constexpr auto Height = 16;
      HDRImage image{Size2(Width, Height)};
      HDRImage guides{Size2(Width, Height)};
      HDRImage albedos{Size2(Width, Height)};
      for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Width * Height); ++i) {
        image[i] = zeroW(Float4(vectorization::Half<Float>()));
        guides[i] = Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Two<Float>());
        albedos[i] = zeroW(Float4(vectorization::Half<Float>()));
      }
      const auto first = static_cast<ASizeT>(8 * Width);
      const auto bright = zeroW(Float4(static_cast<Float>(20)));
      image[first] = bright;
      // its neighbour a row on and a column on, and the last pixel of the row before
      image[first + Width + 1] = bright;
      image[first - 1] = bright;
      ATrousDenoiser(guides, albedos).denoise(image, nullptr);
      Assert::IsTrue(x(image[first]) < static_cast<Float>(6), L"limited", LINE_INFO());
    }

    // Denoisers that share a workspace give what denoisers of their own give, whatever the frame before left in it:
    // a frame with a limited pixel and spectra, one with pixel contexts and neither, the first again
    TEST_METHOD(aWorkspaceOfTheFramesBeforeGivesTheSameImages) {
      const auto frame = [](const bool speck, const std::shared_ptr<ATrousDenoiser::Workspace> &workspace) {
        TwoSurfaces scene(
            plane(static_cast<Float>(0.3)), plane(speck ? static_cast<Float>(0.3) : static_cast<Float>(0.7)),
            static_cast<Float>(0.2)
        );
        SpectralImage spectra{Size2(Size, Size)};
        if (speck) {
          scene.image[static_cast<ASizeT>(20 * Size + 20)] = zeroW(Float4(static_cast<Float>(20)));
          for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
            spectra[i] = Float8(scene.image[i], scene.image[i] * Two<Float4>());
          }
        }
        ATrousDenoiser(scene.guides, scene.albedos, workspace)
            .denoise(scene.image, nullptr, speck ? One<ASizeT>() : ASizeT{8}, speck ? &spectra : nullptr);
        auto values = std::vector<Float>();
        for (auto i = Zero<ASizeT>(); i < static_cast<ASizeT>(Size * Size); ++i) {
          values.push_back(x(scene.image[i]));
          values.push_back(spectra[i][5]);
        }
        return values;
      };
      const auto workspace = ATrousDenoiser::createWorkspace();
      Assert::IsTrue(frame(true, nullptr) == frame(true, workspace), L"the first frame", LINE_INFO());
      Assert::IsTrue(frame(false, nullptr) == frame(false, workspace), L"after a frame with more layers", LINE_INFO());
      Assert::IsTrue(frame(true, nullptr) == frame(true, workspace), L"after a frame with fewer", LINE_INFO());
    }

    TEST_METHOD(surfacesOfOtherNormalsDontBleed) {
      auto right = plane(static_cast<Float>(0.8));
      right.normal = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
      auto scene = TwoSurfaces(plane(static_cast<Float>(0.2)), right, static_cast<Float>(0.1));
      denoise(scene);
      // the columns next to the edge keep their side's brightness
      Assert::AreEqual(
          static_cast<Float>(0.2), columns(scene.image, Size / 2 - 2, Size / 2).first, static_cast<Float>(0.02),
          L"left", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.8), columns(scene.image, Size / 2, Size / 2 + 2).first, static_cast<Float>(0.02),
          L"right", LINE_INFO()
      );
    }

    TEST_METHOD(surfacesOfOtherDepthsDontBleed) {
      auto right = plane(static_cast<Float>(0.8));
      right.depth = static_cast<Float>(2.5);
      auto scene = TwoSurfaces(plane(static_cast<Float>(0.2)), right, static_cast<Float>(0.1));
      denoise(scene);
      Assert::AreEqual(
          static_cast<Float>(0.2), columns(scene.image, Size / 2 - 2, Size / 2).first, static_cast<Float>(0.02),
          L"left", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.8), columns(scene.image, Size / 2, Size / 2 + 2).first, static_cast<Float>(0.02),
          L"right", LINE_INFO()
      );
    }

    TEST_METHOD(surfacesOfOtherAlbedosDontBleed) {
      auto scene = TwoSurfaces(
          plane(static_cast<Float>(0.2), static_cast<Float>(0.2)),
          plane(static_cast<Float>(0.8), static_cast<Float>(0.8)), static_cast<Float>(0.1)
      );
      denoise(scene);
      Assert::AreEqual(
          static_cast<Float>(0.2), columns(scene.image, Size / 2 - 2, Size / 2).first, static_cast<Float>(0.02),
          L"left", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.8), columns(scene.image, Size / 2, Size / 2 + 2).first, static_cast<Float>(0.02),
          L"right", LINE_INFO()
      );
    }

    TEST_METHOD(surfacesBehindSomethingInFrontDontBleed) {
      // one plane (a back wall) in two colours as bright as each other, and a black strip in front of it between them
      // (a partition's front, as between the Lamps scene's niches): the passes' taps, up to 32 pixels apart, reached
      // over the strip and took the other side's colour, where the surface doesn't lead there (the red beside the
      // wider strip 0.70 of 0.9)
      const auto left =
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.4), static_cast<Float>(0.4), Zero<Float>());
      const auto right =
          Float4(static_cast<Float>(0.2), static_cast<Float>(0.6), static_cast<Float>(0.6), Zero<Float>());
      for (const auto width : {7, 1}) {
        auto scene = TwoSurfaces(
            plane(vectorization::Half<Float>()), plane(vectorization::Half<Float>()), static_cast<Float>(0.1)
        );
        const auto first = Size / 2 - width / 2;
        for (auto py = 0; py < Size; ++py) {
          for (auto px = 0; px < Size; ++px) {
            const auto index = static_cast<ASizeT>(py * Size + px);
            if (px >= first && px < first + width) {
              scene.image[index] = Zero<Float4>();
              scene.guides[index] =
                  blend<false, false, false, true>(scene.guides[index], Float4(static_cast<Float>(1.8)));
            } else {
              // the grey of 0.5 +- 0.1 times 2: a factor of 1 +- 0.2
              scene.image[index] = (px < first ? left : right) * (scene.image[index] * Two<Float4>());
            }
          }
        }
        denoise(scene);
        Assert::AreEqual(
            x(left), columns(scene.image, first - 3, first).first, static_cast<Float>(0.02), L"left", LINE_INFO()
        );
        Assert::AreEqual(
            x(right), columns(scene.image, first + width, first + width + 3).first, static_cast<Float>(0.02),
            L"right", LINE_INFO()
        );
      }
    }

    TEST_METHOD(pixelsWithoutSurfaceStayAndDontBleed) {
      auto background = plane(static_cast<Float>(0.9));
      background.depth = Zero<Float>();
      auto scene = TwoSurfaces(plane(static_cast<Float>(0.2)), background, static_cast<Float>(0.1));
      const auto before = scene.image[static_cast<ASizeT>(Size / 2)];
      denoise(scene);
      Assert::IsTrue(allTrue(scene.image[static_cast<ASizeT>(Size / 2)] == before), L"background", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.2), columns(scene.image, Size / 2 - 2, Size / 2).first, static_cast<Float>(0.02),
          L"surface", LINE_INFO()
      );
    }

    TEST_METHOD(guidesAreTheMeansOverAPixelsHits) {
      // two hits: normals a quarter turn apart, depths 2 and 4, albedos (0.2, 0.4, 0.6) and (0.4, 0.8, 1)
      auto guide = Float4(One<Float>(), One<Float>(), Zero<Float>(), static_cast<Float>(6));
      auto albedo = Float4(static_cast<Float>(0.6), static_cast<Float>(1.2), static_cast<Float>(1.6), Two<Float>());
      ATrousDenoiser::meanGuides(guide, albedo);
      const auto diagonal = std::sqrt(vectorization::Half<Float>());
      Assert::AreEqual(diagonal, x(guide), static_cast<Float>(1e-6), L"unit mean normal, x", LINE_INFO());
      Assert::AreEqual(diagonal, y(guide), static_cast<Float>(1e-6), L"unit mean normal, y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(guide), static_cast<Float>(1e-6), L"unit mean normal, z", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), w(guide), static_cast<Float>(1e-6), L"mean depth", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.3), x(albedo), static_cast<Float>(1e-6), L"mean albedo, r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.6), y(albedo), static_cast<Float>(1e-6), L"mean albedo, g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.8), z(albedo), static_cast<Float>(1e-6), L"mean albedo, b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(albedo), L"no hits left in the albedo", LINE_INFO());
    }

    TEST_METHOD(pixelWithoutHitsKeepsNoSurface) {
      auto guide = Zero<Float4>();
      auto albedo = Zero<Float4>();
      ATrousDenoiser::meanGuides(guide, albedo);
      Assert::IsTrue(allTrue(guide == Zero<Float4>()), L"depth 0, no NaN", LINE_INFO());
      Assert::IsTrue(allTrue(albedo == Zero<Float4>()), L"no albedo, no NaN", LINE_INFO());
    }

    TEST_METHOD(pixelWhoseNormalsCancelSeesNoSurface) {
      // two sub-samples that see opposite walls (in a mirror): their normals' sum is 0, which has no direction
      auto guide = Float4(Zero<Float>(), Zero<Float>(), One<Float>(), Two<Float>())
                   + Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), static_cast<Float>(4));
      auto albedo = oneW(vectorization::Half<Float4>()) + oneW(vectorization::Half<Float4>());
      ATrousDenoiser::meanGuides(guide, albedo);
      Assert::IsTrue(allTrue(guide == Zero<Float4>()), L"depth 0 instead of a NaN normal", LINE_INFO());
      Assert::IsTrue(allTrue(albedo == Zero<Float4>()), L"no albedo", LINE_INFO());
    }
  };
}
