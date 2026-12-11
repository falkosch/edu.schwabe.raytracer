#include "raytracing_tests.h"

#include <raytracing/shading/color/primaries.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/spectral/wavelengths.h>

namespace raytracer::test {
  namespace {
    // A bin's integrals of the CIE functions (x, y and z) in nm, by quarter-nm cells at their middles
    [[nodiscard]] Float4 binIntegrals(const ASizeT bin) {
      const auto cellWidth = static_cast<Float>(0.25);
      const auto start = spectral::LAMBDA_MIN + static_cast<Float>(bin) * spectral::DELTA_LAMBDA;
      auto sum = Zero<Float4>();
      for (auto cell = 0; cell < 200; ++cell) {
        const auto wavelength = start + (static_cast<Float>(cell) + Half<Float>()) * cellWidth;
        const auto cmf = spectral::cmfAt(spectral::wavelengthsAt(wavelength));
        sum += Float4(cmf.xBar[0], cmf.yBar[0], cmf.zBar[0], Zero<Float>());
      }
      return sum * Float4(cellWidth);
    }
  }

  TEST_CLASS(SpectralImageTest) {
  public:
    TEST_METHOD(coloursAreTheBinsAsTheSpectralLayoutConvertsThem) {
      // each bin constant over its 50 nm: XYZ the bins times their integrals of the CIE functions per the integral of
      // y-bar over the visible range, then sRGB-linear as the render's image
      SpectralImage spectra{Size2{2, 1}};
      spectra[0] = One<Float8>();
      // bin 3 (530 to 580 nm) alone
      spectra[1] = Float8(Float4(Zero<Float>(), Zero<Float>(), Zero<Float>(), Two<Float>()), Zero<Float4>());
      const auto colours = spectra.colours();
      Assert::AreEqual(static_cast<Size2::ValueType>(2), x(colours->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(1), y(colours->getResolution()), L"height", LINE_INFO());
      auto integrals = Zero<Float4>();
      for (auto bin = Zero<ASizeT>(); bin < 8; ++bin) {
        integrals += binIntegrals(bin);
      }
      const auto yBarIntegral = y(integrals);

      const auto flat = color::sRGBLinearToXYZ() * (*colours)[0];
      const auto tolerance = static_cast<Float>(1e-4);
      Assert::AreEqual(One<Float>(), y(flat), tolerance, L"a flat 1 has luminance 1", LINE_INFO());
      Assert::AreEqual(x(integrals) / yBarIntegral, x(flat), tolerance, L"its X", LINE_INFO());
      Assert::AreEqual(z(integrals) / yBarIntegral, z(flat), tolerance, L"its Z", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w((*colours)[0]), L"w 0", LINE_INFO());

      const auto green = color::sRGBLinearToXYZ() * (*colours)[1];
      const auto expected = binIntegrals(3) * Float4(Two<Float>() / yBarIntegral);
      Assert::AreEqual(x(expected), x(green), tolerance, L"the bin's X", LINE_INFO());
      Assert::AreEqual(y(expected), y(green), tolerance, L"the bin's Y", LINE_INFO());
      Assert::AreEqual(z(expected), z(green), tolerance, L"the bin's Z", LINE_INFO());
    }
  };
}
